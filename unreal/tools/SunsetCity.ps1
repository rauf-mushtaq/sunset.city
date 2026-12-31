# Sunset City on Unreal Engine 5, for Windows: the one-click script. Double-click unreal\SunsetCity.bat (it downloads the newest copy of this
# file and runs it).
#
# The city is Epic's free City Sample (the Matrix Awakens city: Nanite buildings, ray-traced Lumen lighting, thousands of people and cars).
# Sunset City's game goes on top of it as a plugin (unreal\Plugins\SunsetCityGame): a wanted level, police cars that chase you, a pistol,
# hold-ups, a HUD and a ray-traced graphics preset for RTX 40 and 50 series cards.
#
# Every time it runs, it carries on from wherever it got to:
#   1. Visual Studio Build Tools 2022 (the C++ compiler Unreal needs; it installs by itself after one Windows "Yes").
#   2. Unreal Engine 5.5 or later (through the Epic Games Launcher: the window says what to click, and waits).
#   3. City Sample (from Fab, through the launcher: free, about 100 GB; the window says what to click, and waits until it is there).
#   4. The SunsetCityGame plugin, copied into City Sample's Plugins folder; ray tracing switched on in the project's settings.
#   5. Building City Sample's code with the plugin (only when something changed).
#   6. Gun models and animations from Epic's free Lyra Starter Game, if a Lyra project is there (copied into City Sample's Content; the
#      game falls back to simple shapes without them).
#   7. Your own moves (motion capture), and the interiors (Poly Haven's free models, made into City Sample assets by the editor).
#   8. A checkup: what the game has (Lyra's models, the rooms) and what the last game said about them, in <Sunset City's folder>\checkup.txt.
#   9. A "Sunset City" icon on the desktop, and the game: City Sample's small city, with the game on top.
# If a step fails, or the checkup finds something missing, what is needed to fix it goes into "Sunset City - send this to Claude.txt" on the
# desktop and onto the clipboard.
#
# Options: -Project <path to the .uproject> (a City Sample somewhere it is not found), -Big (the big city: needs 64 GB of memory),
# -Rebuild (build again even if nothing changed), -NoPlay (set up only).
# For testing: SC_HOME, SC_REF (a branch instead of main), SC_SOURCE_DIR (a copy of the repository instead of downloading),
# SC_UNATTENDED=1 (never wait, install nothing), SC_NO_MAIN=1 (only define the functions).
# Written for Windows PowerShell 5.1 (every Windows 10 and 11 has it) and kept to plain ASCII.
param(
    [string]$Project = '',
    [switch]$Big,
    [switch]$Rebuild,
    [switch]$NoPlay,
    [string]$Launcher = ''
)

$ErrorActionPreference = 'Continue'
$Repo = 'rauf-mushtaq/sunset.city'
$Ref = 'main'
if ($env:SC_REF) { $Ref = $env:SC_REF }
$Unattended = ($env:SC_UNATTENDED -eq '1')
$FabPage = 'https://www.fab.com/listings/4898e707-7855-404b-af0e-a505ee690e68'
$PluginName = 'SunsetCityGame'
$MinMinor = 5
$script:SetupNotes = New-Object Collections.Generic.List[string]          # (what a step that does not stop the rest could not do: for the checkup)

# ------------------------------------------------------------------ talking to the person at the PC

function Say([string]$Text, [string]$Color = 'Gray') { Write-Host $Text -ForegroundColor $Color }

function Title([string]$Text) {
    Write-Host ''
    Write-Host ('== ' + $Text) -ForegroundColor Cyan
}

function Wait-Key([string]$Prompt = 'Press any key to carry on.') {
    if ($Unattended) { return }
    Write-Host $Prompt -ForegroundColor Yellow
    try { [void][Console]::ReadKey($true) } catch { [void](Read-Host) }
}

$script:StatusShown = $false
function Show-Status([string]$Text) {
    if ($Unattended) { return }
    $w = 79
    try { $w = [Math]::Max(20, [Console]::WindowWidth - 1) } catch { }
    if ($Text.Length -gt $w) { $Text = $Text.Substring(0, $w) }
    Write-Host ("`r" + $Text.PadRight($w)) -NoNewline
    $script:StatusShown = $true
}

function End-Status {
    if ($script:StatusShown) { Write-Host ''; $script:StatusShown = $false }
}

# ------------------------------------------------------------------ files and downloads

function Get-DefaultHome {
    if ($env:SC_HOME) { New-Item -ItemType Directory -Force -Path $env:SC_HOME | Out-Null; return $env:SC_HOME }
    foreach ($d in @((Join-Path $env:SystemDrive 'SunsetCity'), (Join-Path $env:PUBLIC 'SunsetCity'), (Join-Path $env:LOCALAPPDATA 'SunsetCity'))) {
        try {
            New-Item -ItemType Directory -Force -Path $d -ErrorAction Stop | Out-Null
            $t = Join-Path $d '.write-test'
            Set-Content -LiteralPath $t -Value 'x' -ErrorAction Stop
            Remove-Item -LiteralPath $t -Force -ErrorAction SilentlyContinue
            return $d
        } catch { }
    }
    throw 'Could not make a folder for Sunset City (tried C:\SunsetCity, the public folder and the local app data folder).'
}

function Get-File([string]$Url, [string]$OutFile) {
    $part = $OutFile + '.part'
    if (Test-Path -LiteralPath $part) { Remove-Item -LiteralPath $part -Force }
    $dir = Split-Path -Parent $OutFile
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    $curl = Join-Path $env:SystemRoot 'System32\curl.exe'
    if (Test-Path -LiteralPath $curl) {
        & $curl -sSfL --retry 3 --retry-delay 3 --connect-timeout 30 -o $part $Url
        if ($LASTEXITCODE -ne 0) { throw ('could not download ' + $Url + ' (curl stopped with ' + $LASTEXITCODE + ')') }
    } else {
        $old = $ProgressPreference
        $ProgressPreference = 'SilentlyContinue'
        try { Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $part -ErrorAction Stop } finally { $ProgressPreference = $old }
    }
    Move-Item -LiteralPath $part -Destination $OutFile -Force
}

function Resolve-Ref([string]$Name) {
    # The newest commit on a branch, by its id: files fetched by commit id are never an old copy (GitHub keeps serving a branch's files
    # from its cache for a few minutes after a change). Falls back to the branch name.
    if ($env:SC_SOURCE_DIR -or $Name -match '^[0-9a-f]{40}$') { return $Name }
    try {
        $curl = Join-Path $env:SystemRoot 'System32\curl.exe'
        $sha = ''
        if (Test-Path -LiteralPath $curl) { $sha = (& $curl -sSfL --connect-timeout 15 -H 'Accept: application/vnd.github.sha' ('https://api.github.com/repos/' + $Repo + '/commits/' + $Name)) }
        else {
            $c = (Invoke-WebRequest -UseBasicParsing -Headers @{ Accept = 'application/vnd.github.sha' } -Uri ('https://api.github.com/repos/' + $Repo + '/commits/' + $Name) -ErrorAction Stop).Content
            $sha = $(if ($c -is [byte[]]) { [Text.Encoding]::ASCII.GetString($c) } else { $c })
        }
        $sha = ([string]$sha).Trim()
        if ($sha -match '^[0-9a-f]{40}$') { return $sha }
    } catch { }
    return $Name
}

function Get-StringHash([string]$Text) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $b = $sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($Text)) } finally { $sha.Dispose() }
    return (($b | ForEach-Object { $_.ToString('x2') }) -join '')
}

function Read-State([string]$ScHome) {
    $s = @{}
    $p = Join-Path $ScHome 'state.json'
    if (Test-Path -LiteralPath $p) {
        try {
            $o = Get-Content -Raw -LiteralPath $p -ErrorAction Stop | ConvertFrom-Json
            foreach ($prop in $o.PSObject.Properties) { $s[$prop.Name] = $prop.Value }
        } catch { Say '(The note of what was done last time could not be read: starting again from the top.)' Yellow }
    }
    return $s
}

function Save-State([string]$ScHome, $State) {
    Set-Content -LiteralPath (Join-Path $ScHome 'state.json') -Value ($State | ConvertTo-Json) -Encoding UTF8
}

# ------------------------------------------------------------------ the plugin's files

function Get-PluginFiles([string]$To) {
    # Fetches the plugin's files (listed in files.txt next to it) into $To, fresh. Returns the list.
    $src = 'unreal/Plugins/' + $PluginName
    $listFile = Join-Path $To 'files.txt'
    New-Item -ItemType Directory -Force -Path $To | Out-Null
    if ($env:SC_SOURCE_DIR) {
        Copy-Item -LiteralPath (Join-Path $env:SC_SOURCE_DIR ($src + '/files.txt')) -Destination $listFile -Force
    } else {
        Get-File ('https://raw.githubusercontent.com/' + $Repo + '/' + $Ref + '/' + $src + '/files.txt') $listFile
    }
    $files = @(Get-Content -LiteralPath $listFile | ForEach-Object { $_.Trim() } | Where-Object { $_ -and -not $_.StartsWith('#') })
    if ($files.Count -lt 3) { throw 'The list of the plugin''s files is empty or cut short.' }
    foreach ($f in $files) {
        if ($f -match '\.\.' -or $f -match '^[\\/]' -or $f -match ':') { throw ('A strange name in the plugin''s list of files: ' + $f) }
        $out = Join-Path $To ($f -replace '/', '\')
        if ($env:SC_SOURCE_DIR) {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $out) | Out-Null
            Copy-Item -LiteralPath (Join-Path $env:SC_SOURCE_DIR ($src + '/' + $f)) -Destination $out -Force
        } else {
            Get-File ('https://raw.githubusercontent.com/' + $Repo + '/' + $Ref + '/' + $src + '/' + $f) $out
        }
    }
    return $files
}

function Get-FolderHash([string]$Root, [string[]]$Files) {
    $lines = New-Object Collections.Generic.List[string]
    foreach ($f in ($Files | Sort-Object)) {
        $p = Join-Path $Root ($f -replace '/', '\')
        $lines.Add($f + '=' + (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash)
    }
    return Get-StringHash ($lines -join "`n")
}

function Install-Plugin([string]$From, [string[]]$Files, [string]$ProjectDir) {
    # Puts the plugin in the project's Plugins folder: its source, moves and descriptor are replaced (a file taken out of the plugin goes from
    # there too), what Unreal built from them is kept.
    $to = Join-Path $ProjectDir ('Plugins\' + $PluginName)
    foreach ($sub in @('Source', 'Moves')) {
        $old = Join-Path $to $sub
        if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
    }
    New-Item -ItemType Directory -Force -Path $to | Out-Null
    foreach ($f in $Files) {
        $out = Join-Path $to ($f -replace '/', '\')
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $out) | Out-Null
        Copy-Item -LiteralPath (Join-Path $From ($f -replace '/', '\')) -Destination $out -Force
    }
    return $to
}

# ------------------------------------------------------------------ the project's settings

function Set-IniValue([string]$Path, [string]$Section, [string]$Key, [string]$Value) {
    # Sets Key=Value in [Section] of an ini file (adding the section or the key if needed). Returns $true if the file changed.
    $lines = New-Object Collections.Generic.List[string]
    if (Test-Path -LiteralPath $Path) { foreach ($l in [IO.File]::ReadAllLines($Path)) { $lines.Add($l) } }
    $head = '[' + $Section + ']'
    $start = -1
    for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i].Trim() -eq $head) { $start = $i; break } }
    if ($start -lt 0) {
        if ($lines.Count -gt 0 -and $lines[$lines.Count - 1].Trim() -ne '') { $lines.Add('') }
        $lines.Add($head)
        $lines.Add($Key + '=' + $Value)
    } else {
        $end = $lines.Count
        for ($i = $start + 1; $i -lt $lines.Count; $i++) { if ($lines[$i].Trim().StartsWith('[')) { $end = $i; break } }
        $found = $false
        for ($i = $start + 1; $i -lt $end; $i++) {
            $t = $lines[$i].Trim()
            if ($t.StartsWith(';')) { continue }
            $eq = $t.IndexOf('=')
            if ($eq -gt 0 -and $t.Substring(0, $eq).Trim() -eq $Key) {
                if ($t.Substring($eq + 1).Trim() -eq $Value) { return $false }
                $lines[$i] = $Key + '=' + $Value
                $found = $true
            }
        }
        if (-not $found) {
            $at = $end
            while ($at -gt $start + 1 -and $lines[$at - 1].Trim() -eq '') { $at-- }
            $lines.Insert($at, $Key + '=' + $Value)
        }
    }
    [IO.File]::WriteAllLines($Path, $lines.ToArray())
    return $true
}

function Set-ProjectRendering([string]$ProjectDir) {
    # Hardware ray tracing (Lumen with hit lighting), virtual shadow maps, MegaLights and the GPU skin cache ray tracing needs.
    # City Sample already uses most of these; anything that changes here makes the engine compile its shaders again on the next start.
    $ini = Join-Path $ProjectDir 'Config\DefaultEngine.ini'
    $r = '/Script/Engine.RendererSettings'
    $changed = @()
    $want = [ordered]@{
        'r.RayTracing' = 'True'
        'r.SkinCache.CompileShaders' = 'True'
        'r.Lumen.HardwareRayTracing' = 'True'
        'r.Lumen.HardwareRayTracing.LightingMode' = '2'
        'r.DynamicGlobalIlluminationMethod' = '1'
        'r.ReflectionMethod' = '1'
        'r.Shadow.Virtual.Enable' = '1'
        'r.MegaLights.EnableForProject' = 'True'
        'r.AntiAliasingMethod' = '4'
    }
    foreach ($k in $want.Keys) { if (Set-IniValue $ini $r $k $want[$k]) { $changed += $k } }
    # Without this Windows takes the game for an old program: with its scaling at 150% it gives it a 1707x960 screen and stretches that over
    # 2560x1440, and the whole picture is soft.
    if (Set-IniValue $ini '/Script/Engine.UserInterfaceSettings' 'bAllowHighDPIInGameMode' 'True') { $changed += 'bAllowHighDPIInGameMode' }
    return $changed
}

function Get-ScreenSize {
    # The screen's real size in pixels, as the graphics card drives it (what Windows tells a program that does not know of its scaling is smaller).
    # $null if it cannot be told.
    try {
        $best = $null
        foreach ($v in @(Get-CimInstance Win32_VideoController -ErrorAction Stop)) {
            $w = [int]$v.CurrentHorizontalResolution; $h = [int]$v.CurrentVerticalResolution
            if ($w -ge 1024 -and $h -ge 700 -and (-not $best -or $w * $h -gt $best[0] * $best[1])) { $best = @($w, $h) }
        }
        if ($best) { return ,$best }
    } catch { }
    return $null
}

function Add-PluginToProject([string]$UProject, [string]$Name = '') {
    # Names the plugin in the .uproject as enabled (it would load anyway from the Plugins folder; this makes it certain). Returns $true if changed.
    # (With -Name, another plugin: the engine's Python scripting, for importing your own moves.)
    $PluginName = $(if ($Name) { $Name } else { $PluginName })
    $j = Get-Content -Raw -LiteralPath $UProject | ConvertFrom-Json
    $list = @()
    if ($j.PSObject.Properties.Name -contains 'Plugins' -and $j.Plugins) { $list = @($j.Plugins) }
    foreach ($p in $list) { if ($p.Name -eq $PluginName) { if ($p.Enabled) { return $false }; $p.Enabled = $true; $list = $null; break } }
    if ($null -ne $list) {
        $list += [pscustomobject]@{ Name = $PluginName; Enabled = $true }
        if ($j.PSObject.Properties.Name -contains 'Plugins') { $j.Plugins = $list } else { $j | Add-Member -NotePropertyName Plugins -NotePropertyValue $list }
    }
    $copy = $UProject + '.before-sunset-city'
    if (-not (Test-Path -LiteralPath $copy)) { Copy-Item -LiteralPath $UProject -Destination $copy }
    Set-Content -LiteralPath $UProject -Value ($j | ConvertTo-Json -Depth 32) -Encoding UTF8
    return $true
}

function Get-EditorTarget([string]$ProjectDir) {
    # City Sample's editor target (CitySampleEditor, unless the project was renamed when it was made)
    # City Sample also has CitySampleCookedEditor (an editor that runs cooked data, which is not what is wanted and does not build the same way):
    # the one named after the .uproject comes first, then any other plain editor target (not cooked, client or server), shortest name first.
    $t = @(Get-ChildItem -LiteralPath (Join-Path $ProjectDir 'Source') -Filter '*Editor.Target.cs' -File -ErrorAction SilentlyContinue | ForEach-Object { $_.Name -replace '\.Target\.cs$', '' })
    if ($t.Count -eq 0) { return $null }
    foreach ($u in @(Get-ChildItem -LiteralPath $ProjectDir -Filter '*.uproject' -File -ErrorAction SilentlyContinue)) {
        $want = [IO.Path]::GetFileNameWithoutExtension($u.Name) + 'Editor'
        if ($t -contains $want) { return $want }
    }
    $plain = @($t | Where-Object { $_ -notmatch '(Cooked|Client|Server)Editor$' } | Sort-Object Length, { $_ })
    if ($plain.Count -gt 0) { return $plain[0] }
    return (@($t | Sort-Object Length, { $_ }))[0]
}

# ------------------------------------------------------------------ Visual Studio and Unreal Engine

function Find-VCTools {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return $null }
    $paths = & $vswhere -products '*' -version '[17.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    foreach ($p in @($paths)) {
        if (-not $p) { continue }
        if (@(Get-ChildItem -Path (Join-Path $p 'VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe') -ErrorAction SilentlyContinue).Count -gt 0) { return $p }
    }
    return $null
}

function Start-Elevated([string]$Exe, [string]$Arguments) {
    try { $p = Start-Process -FilePath $Exe -ArgumentList $Arguments -Verb RunAs -PassThru -ErrorAction Stop }
    catch { throw ('Windows did not let it start (was "No" pressed when it asked?): ' + $_.Exception.Message) }
    $null = $p.Handle
    $p.WaitForExit()
    return $p.ExitCode
}

function Install-BuildTools([string]$ScHome) {
    Title 'Installing Visual Studio Build Tools 2022 (the C++ compiler Unreal needs, about 8 GB)'
    if ($Unattended) { throw 'Visual Studio Build Tools 2022 with the C++ compiler is not installed (and this run is not allowed to install it).' }
    Say 'Windows will ask "Do you want to allow this app to make changes to your device?": press Yes.'
    Say 'A Visual Studio Installer window shows how far it has got. It closes by itself; this window carries on after it.'
    $exe = Join-Path $ScHome 'download\vs_buildtools.exe'
    Get-File 'https://aka.ms/vs/17/release/vs_buildtools.exe' $exe
    $a = '--passive --wait --norestart --nocache --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.22621 --add Microsoft.Net.Component.4.8.SDK --includeRecommended'
    $code = Start-Elevated $exe $a
    if ($code -eq 3010) { Say 'Windows would like a restart at some point; that can wait.' Yellow; return }
    if ($code -ne 0) { throw ('Visual Studio Build Tools did not install (the installer stopped with code ' + $code + '). Its logs are the dd_*.log files in ' + $env:TEMP + '.') }
}

function Get-DocumentFolders {
    $d = @([Environment]::GetFolderPath('MyDocuments'))
    if ($env:USERPROFILE) { $d += @((Join-Path $env:USERPROFILE 'Documents'), (Join-Path $env:USERPROFILE 'OneDrive\Documents')) }
    return @($d | Where-Object { $_ })
}

function Get-EngineVersion([string]$Root) {
    try {
        $v = Get-Content -Raw -LiteralPath (Join-Path $Root 'Engine\Build\Build.version') -ErrorAction Stop | ConvertFrom-Json
        return [version]('{0}.{1}.{2}' -f $v.MajorVersion, $v.MinorVersion, $v.PatchVersion)
    } catch { }
    # (no Build.version that can be read: the folder's name, as the launcher names it, like UE_5.9)
    if ((Split-Path -Leaf $Root) -match '^UE_(\d+)\.(\d+)(?:\.(\d+))?$') {
        $patch = 0
        if ($Matches[3]) { $patch = [int]$Matches[3] }
        return [version]('{0}.{1}.{2}' -f $Matches[1], $Matches[2], $patch)
    }
    return $null
}

function Get-EngineBuildTool([string]$Root) {
    # What builds with an engine: Build.bat (in every Unreal 5 so far), else what Build.bat hands on to (RunUBT.bat), else UnrealBuildTool
    # itself; they all take the same words. '' if there is none.
    foreach ($rel in @('Engine\Build\BatchFiles\Build.bat', 'Engine\Build\BatchFiles\RunUBT.bat', 'Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe')) {
        $p = Join-Path $Root $rel
        if (Test-Path -LiteralPath $p -PathType Leaf) { return $p }
    }
    return ''
}

function Resolve-EngineRoot([string]$Path) {
    # An engine's own folder (like C:\Program Files\Epic Games\UE_5.9) from a path that is that folder, the Engine folder in it, or its
    # UnrealEditor.exe; '' if the path is none of them.
    if (-not $Path -or -not (Test-Path -LiteralPath $Path)) { return '' }
    $p = $Path.TrimEnd('\', '/')
    if (Test-Path -LiteralPath $p -PathType Leaf) {
        if ((Split-Path -Leaf $p) -notmatch '^UnrealEditor(-Cmd)?\.exe$') { return '' }
        for ($i = 0; $i -lt 4 -and $p; $i++) { $p = Split-Path -Parent $p }          # (Win64, Binaries, Engine, the engine's folder)
    }
    foreach ($c in @($p, (Split-Path -Parent $p))) {
        if ($c -and (Test-Path -LiteralPath (Join-Path $c 'Engine\Binaries\Win64\UnrealEditor.exe'))) { return $c.TrimEnd('\', '/') }
    }
    return ''
}

function Get-EngineFolders([string[]]$Near) {
    # The UE_* folders where engines are put: the Epic Games folder in Program Files (on every drive), an Epic Games folder at the top of a
    # drive, the top of a drive itself, and next to the engines already known of ($Near). So an engine the launcher's own list does not have
    # (or the registry) is found all the same.
    $places = New-Object Collections.Generic.List[string]
    foreach ($pf in @($env:ProgramFiles, $env:ProgramW6432, ${env:ProgramFiles(x86)})) { if ($pf) { $places.Add((Join-Path $pf 'Epic Games')) } }
    foreach ($drv in @(Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
        if (-not $drv.Root -or -not (Test-Path -LiteralPath $drv.Root)) { continue }
        $places.Add($drv.Root)
        foreach ($rel in @('Program Files\Epic Games', 'Epic Games', 'EpicGames', 'Unreal Engine')) { $places.Add((Join-Path $drv.Root $rel)) }
    }
    foreach ($n in @($Near)) {
        if (-not $n) { continue }
        $up = Split-Path -Parent ([string]$n).TrimEnd('\', '/')
        if ($up) { $places.Add($up) }
    }
    $seen = New-Object 'Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $out = New-Object Collections.Generic.List[string]
    foreach ($pl in $places) {
        if (-not $seen.Add($pl.TrimEnd('\', '/')) -or -not (Test-Path -LiteralPath $pl -PathType Container)) { continue }
        foreach ($d in @(Get-ChildItem -LiteralPath $pl -Directory -Filter 'UE_*' -ErrorAction SilentlyContinue)) { $out.Add($d.FullName) }
    }
    return $out.ToArray()
}

function Find-Engines([string[]]$Extra) {
    # Every finished Unreal Engine 5.5 or later on this PC, the newest first: the ones named ($Extra: one chosen by dragging it onto Sunset
    # City), UE_ROOT, the Epic Games Launcher's list, the registry, and the UE_* folders where engines are put (Get-EngineFolders).
    $roots = New-Object Collections.Generic.List[string]
    foreach ($x in @($Extra)) { if ($x) { $roots.Add([string]$x) } }
    if ($env:UE_ROOT) { $roots.Add($env:UE_ROOT) }
    $dat = ''
    if ($env:ProgramData) { $dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat' }
    if ($dat -and (Test-Path -LiteralPath $dat)) {
        try {
            # (every app the launcher has put somewhere: the ones that are not an engine are left out below, whatever the launcher calls them)
            foreach ($i in @((Get-Content -Raw -LiteralPath $dat -ErrorAction Stop | ConvertFrom-Json).InstallationList)) {
                if ($i.InstallLocation) { $roots.Add([string]$i.InstallLocation) }
            }
        } catch { }
    }
    foreach ($key in @('HKLM:\SOFTWARE\EpicGames\Unreal Engine', 'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine')) {
        if (-not (Test-Path $key -ErrorAction SilentlyContinue)) { continue }
        foreach ($k in @(Get-ChildItem $key -ErrorAction SilentlyContinue)) {
            $d = (Get-ItemProperty -LiteralPath $k.PSPath -ErrorAction SilentlyContinue).InstalledDirectory
            if ($d) { $roots.Add([string]$d) }
        }
    }
    $builds = 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds'
    if (Test-Path $builds -ErrorAction SilentlyContinue) {
        $b = Get-ItemProperty -LiteralPath $builds -ErrorAction SilentlyContinue
        if ($b) { foreach ($prop in $b.PSObject.Properties) { if ($prop.Name -notlike 'PS*' -and $prop.Value -is [string]) { $roots.Add([string]$prop.Value) } } }
    }
    foreach ($f in @(Get-EngineFolders $roots.ToArray())) { $roots.Add($f) }
    $found = @()
    $seen = @{}
    foreach ($r in $roots) {
        $r = $r.TrimEnd('\', '/')
        if (-not $r -or $seen.ContainsKey($r.ToLowerInvariant())) { continue }
        $seen[$r.ToLowerInvariant()] = $true
        if (-not (Test-Path -LiteralPath (Join-Path $r 'Engine\Binaries\Win64\UnrealEditor.exe'))) { continue }
        if (-not (Get-EngineBuildTool $r)) { continue }
        $v = Get-EngineVersion $r
        if (-not $v -or $v.Major -ne 5 -or $v.Minor -lt $MinMinor) { continue }
        $found += [pscustomobject]@{ Root = $r; Version = $v }
    }
    return @($found | Sort-Object -Property Version -Descending)
}

function Find-EpicLauncher {
    foreach ($p in @(
            (Join-Path ${env:ProgramFiles(x86)} 'Epic Games\Launcher\Portal\Binaries\Win64\EpicGamesLauncher.exe'),
            (Join-Path ${env:ProgramFiles(x86)} 'Epic Games\Launcher\Portal\Binaries\Win32\EpicGamesLauncher.exe'),
            (Join-Path $env:ProgramFiles 'Epic Games\Launcher\Portal\Binaries\Win64\EpicGamesLauncher.exe'))) {
        if (Test-Path -LiteralPath $p) { return $p }
    }
    return $null
}

function Open-EpicLauncher([string]$ScHome) {
    $launcher = Find-EpicLauncher
    if (-not $launcher) {
        Say 'Installing the Epic Games Launcher (Unreal Engine and City Sample come through it). Press Yes when Windows asks.'
        try {
            $msi = Join-Path $ScHome 'download\EpicInstaller.msi'
            Get-File 'https://launcher-public-service-prod06.ol.epicgames.com/launcher/api/installer/download/EpicGamesLauncherInstaller.msi' $msi
            $code = Start-Elevated 'msiexec.exe' ('/i "' + $msi + '" /passive /norestart')
            if ($code -ne 0 -and $code -ne 3010) { throw ('the installer stopped with code ' + $code) }
        } catch {
            Say ('It could not be installed by itself (' + $_.Exception.Message + ').') Yellow
            Say 'Opening the Epic Games download page instead: download the launcher there and run it. This window carries on when it is in.' Yellow
            Start-Process 'https://store.epicgames.com/download'
        }
        while (-not (Find-EpicLauncher)) { Show-Status '  Waiting for the Epic Games Launcher to be installed ...'; Start-Sleep -Seconds 10 }
        End-Status
        $launcher = Find-EpicLauncher
    }
    Start-Process -FilePath $launcher
}

function Get-Engine([string]$ScHome, [string]$Want, [string]$Chosen = '') {
    # The engine the player chose ($Chosen: its folder, dragged onto Sunset City), else the one City Sample was made for ($Want, like '5.9',
    # from its .uproject), else the newest; if there is none, waits for one. Every engine found is kept in $script:EnginesFound.
    $e = @(Find-Engines @($Chosen))
    $script:EnginesFound = $e
    if ($Chosen) {
        $m = @($e | Where-Object { $_.Root -eq $Chosen.TrimEnd('\', '/') })
        if ($m.Count -gt 0) { return $m[0] }
    }
    if ($Want) {
        $m = @($e | Where-Object { ('{0}.{1}' -f $_.Version.Major, $_.Version.Minor) -eq $Want })
        if ($m.Count -gt 0) { return $m[0] }
    }
    if ($e.Count -gt 0) { return $e[0] }
    Title 'Unreal Engine is needed'
    if ($Unattended) { throw 'Unreal Engine 5.5 or later is not installed (and this run is not allowed to wait for it).' }
    Open-EpicLauncher $ScHome
    Write-Host ''
    Say 'In the Epic Games Launcher that is opening:' White
    Say '  1. Sign in (or make a free Epic Games account).' White
    Say '  2. Click "Unreal Engine" on the left, then "Library" at the top.' White
    Say '  3. Click the + next to "ENGINE VERSIONS", choose the newest 5.x version and click "Install" (about 60 GB).' White
    Say 'This window carries on by itself as soon as it is installed. (Closing it is fine too: double-click Sunset City again later.)' Green
    $t0 = Get-Date
    while ($true) {
        Start-Sleep -Seconds 20
        $e = @(Find-Engines)
        if ($e.Count -gt 0) { End-Status; Say ('Unreal Engine ' + $e[0].Version + ' is installed.') Green; return $e[0] }
        Show-Status ('  Waiting for Unreal Engine to be installed ... ' + [int]((Get-Date) - $t0).TotalMinutes + ' min')
    }
}

# ------------------------------------------------------------------ City Sample

# One of City Sample's city maps (Small_City_LVL or Big_City_LVL) in a project, as the engine names it (/Game/Map/Small_City_LVL), or $null.
# Usually it is in Content\Map, but a version of City Sample may keep it in another folder, so the rest of Content is searched too (a few levels).
function Find-CityMap([string]$Dir, [string]$Name) {
    $content = Join-Path $Dir 'Content'
    if (Test-Path -LiteralPath (Join-Path $content ('Map\' + $Name + '.umap'))) { return ('/Game/Map/' + $Name) }
    if (-not (Test-Path -LiteralPath $content -PathType Container)) { return $null }
    $f = @(Get-ChildItem -LiteralPath $content -Filter ($Name + '.umap') -File -Recurse -Depth 4 -ErrorAction SilentlyContinue | Select-Object -First 1)
    if ($f.Count -eq 0) { return $null }
    $rel = $f[0].FullName.Substring($content.Length).TrimStart('\', '/') -replace '\\', '/'
    return ('/Game/' + ($rel -replace '\.umap$', ''))
}

function Test-CitySample([string]$UProject) {
    if (-not $UProject -or -not (Test-Path -LiteralPath $UProject -PathType Leaf)) { return $false }
    $dir = Split-Path -Parent $UProject
    return [bool]((Find-CityMap $dir 'Small_City_LVL') -or (Find-CityMap $dir 'Big_City_LVL'))
}

# A .uproject from a path that is the file itself or the folder it is in ('' if there is none).
function Resolve-UProject([string]$Path) {
    if (-not $Path) { return '' }
    if (Test-Path -LiteralPath $Path -PathType Container) { return [string](@(Get-ChildItem -LiteralPath $Path -Filter '*.uproject' -File -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName) | Select-Object -First 1) }
    return $Path
}

# City Sample projects, the newest first: made for the newest Unreal (a project that names no version counts as the oldest), then the .uproject
# changed last. So a new City Sample is used rather than an older one that is still on the PC.
function Sort-CitySamples([string[]]$List) {
    $byVersion = { $v = Get-ProjectEngine $_; if ($v) { [version]$v } else { [version]'0.0' } }
    $byTime = { (Get-Item -LiteralPath $_).LastWriteTimeUtc }
    return @(@($List | Where-Object { $_ }) | Sort-Object -Property @{ Expression = $byVersion; Descending = $true }, @{ Expression = $byTime; Descending = $true })
}

function Find-CitySample([string[]]$Extra, [string]$Remembered = '') {
    # A City Sample project: a .uproject with City Sample's city map in its Content (Find-CityMap). One the player named (-Project, SC_PROJECT, or
    # named before: $Extra) is used as it is. Otherwise every one in the usual places (Documents\Unreal Projects, the top two folder levels of each
    # drive) and the one used last time ($Remembered) are compared, and the newest is used (Sort-CitySamples); the others are kept in
    # $script:OtherCitySamples, for the window to say they are there.
    $script:OtherCitySamples = @()
    foreach ($p in @($Extra)) {
        $u = Resolve-UProject $p
        if ($u -and (Test-CitySample $u)) { return $u }
    }
    $seen = New-Object 'Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $found = New-Object Collections.Generic.List[string]
    $r = Resolve-UProject $Remembered
    if ($r -and (Test-CitySample $r) -and $seen.Add($r)) { $found.Add($r) }
    $dirs = New-Object Collections.Generic.List[string]
    foreach ($d in (Get-DocumentFolders)) {
        if ($d) { $dirs.Add((Join-Path $d 'Unreal Projects')) }
    }
    $skip = '^(Windows|Program Files|Program Files \(x86\)|ProgramData|\$Recycle\.Bin|System Volume Information|Recovery|PerfLogs)$'
    foreach ($drv in @(Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
        $root = $drv.Root
        if (-not $root -or -not (Test-Path -LiteralPath $root)) { continue }
        $dirs.Add($root)
        foreach ($c in @(Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -notmatch $skip })) { $dirs.Add($c.FullName) }
    }
    foreach ($d in $dirs) {
        if (-not (Test-Path -LiteralPath $d)) { continue }
        foreach ($sub in @(@(Get-Item -LiteralPath $d) + @(Get-ChildItem -LiteralPath $d -Directory -ErrorAction SilentlyContinue))) {
            foreach ($u in @(Get-ChildItem -LiteralPath $sub.FullName -Filter '*.uproject' -File -ErrorAction SilentlyContinue)) {
                if (-not $seen.Contains($u.FullName) -and (Test-CitySample $u.FullName) -and $seen.Add($u.FullName)) { $found.Add($u.FullName) }
            }
        }
    }
    if ($found.Count -eq 0) { return $null }
    $all = @(Sort-CitySamples $found.ToArray())
    $script:OtherCitySamples = @($all | Select-Object -Skip 1)
    return $all[0]
}

function Get-CitySample([string]$ScHome, [string[]]$Extra, [string]$Remembered = '') {
    $p = Find-CitySample $Extra $Remembered
    if ($p) { return $p }
    Title 'City Sample is needed (Epic''s free city: about 100 GB)'
    if ($Unattended) { throw 'City Sample was not found (and this run is not allowed to wait for it).' }
    Open-EpicLauncher $ScHome
    Start-Process $FabPage
    Write-Host ''
    Say 'City Sample is free on Fab. A web page for it is opening, and the Epic Games Launcher:' White
    Say '  1. On the web page, sign in with your Epic Games account and click "Add to My Library" (it costs nothing).' White
    Say '  2. In the launcher: "Unreal Engine" on the left, then "Library" at the top, then "Fab Library" further down.' White
    Say '  3. Find City Sample there and click "Create Project". Keep the folder it suggests (Documents\Unreal Projects), choose the' White
    Say '     newest engine version you have, and click "Create". It downloads about 100 GB: that can take hours.' White
    Say 'This window watches for it and carries on by itself when it is there.' Green
    Say 'If you already have City Sample somewhere else: close this window and drag its .uproject file onto SunsetCity.bat.'
    $t0 = Get-Date
    while ($true) {
        Start-Sleep -Seconds 30
        $p = Find-CitySample $Extra $Remembered
        if ($p) {
            # (the launcher writes the .uproject before the last of the files: wait until the folder stops growing)
            End-Status
            Say ('Found City Sample at ' + (Split-Path -Parent $p) + '. Waiting for its download to finish ...')
            $dir = Split-Path -Parent $p
            $last = -1L
            while ($true) {
                $size = (Get-ChildItem -LiteralPath $dir -Recurse -File -ErrorAction SilentlyContinue | Measure-Object -Property Length -Sum).Sum
                if ($size -eq $last) { break }
                $last = $size
                Show-Status ('  ' + [Math]::Round($size / 1GB, 1) + ' GB so far ...')
                Start-Sleep -Seconds 120
            }
            End-Status
            return $p
        }
        Show-Status ('  Waiting for City Sample ... ' + [int]((Get-Date) - $t0).TotalMinutes + ' min')
    }
}

# ------------------------------------------------------------------ gun models and animations from Lyra

# What the game wants from Lyra, by the asset's file name (a few spellings each, the first found is used): the key is what the game asks for.
$LyraWants = [ordered]@{
    'GunPistol'     = @('SK_Pistol', 'SKM_Pistol', '*Pistol*')
    'GunRifle'      = @('SK_Rifle', 'SKM_Rifle', '*Rifle*')
    'GunShotgun'    = @('SK_Shotgun', 'SKM_Shotgun', '*Shotgun*')
    'FirePistol'    = @('AM_MM_Pistol_Fire', 'AM_*Pistol*Fire*')
    'FireRifle'     = @('AM_MM_Rifle_Fire', 'AM_*Rifle*Fire*')
    'FireShotgun'   = @('AM_MM_Shotgun_Fire', 'AM_*Shotgun*Fire*')
    'ReloadPistol'  = @('AM_MM_Pistol_Reload', 'AM_*Pistol*Reload*')
    'ReloadRifle'   = @('AM_MM_Rifle_Reload', 'AM_*Rifle*Reload*')
    'ReloadShotgun' = @('AM_MM_Shotgun_Reload', 'AM_*Shotgun*Reload*')
    'EquipPistol'   = @('AM_MM_Pistol_Equip', 'AM_*Pistol*Equip*')
    'EquipRifle'    = @('AM_MM_Rifle_Equip', 'AM_*Rifle*Equip*')
    'Melee'         = @('AM_MM_Pistol_Melee', 'AM_MM_Rifle_Melee', 'AM_*Melee*')
    'Throw'         = @('AM_MM_Grenade_Throw', 'AM_*Grenade*', 'AM_*Throw*')
    'HoldPistol'    = @('MM_Pistol_Idle_Hipfire', 'MM_Pistol_Idle*')
    'HoldRifle'     = @('MM_Rifle_Idle_Hipfire', 'MM_Rifle_Idle*')
    'AimPistol'     = @('MM_Pistol_Idle_ADS', 'MM_Pistol_ADS*', 'MM_*Pistol*ADS*')
    'AimRifle'      = @('MM_Rifle_Idle_ADS', 'MM_Rifle_ADS*', 'MM_*Rifle*ADS*')
    'BodyManny'     = @('SKM_Manny', 'SKM_Manny_Simple', 'SKM_Quinn', 'SKM_Quinn_Simple')
    'IdleUnarmed'   = @('MM_Unarmed_Idle_Ready', 'MM_Unarmed_Idle*', 'MM_Idle_Ready', 'MM_Idle')
}
foreach ($w in @('Pistol', 'Rifle')) {
    foreach ($d in @(@('Fwd', 'Fwd'), @('Bwd', 'Bwd'), @('Left', 'Left'), @('Right', 'Right'))) {
        $LyraWants[$d[0] + $w] = @(('MM_' + $w + '_Jog_' + $d[1]), ('MM_' + $w + '_Walk_' + $d[1]), ('MM_*' + $w + '*Jog*' + $d[1]), ('*' + $w + '*Jog*' + $d[1]))
    }
}

# What kind of asset each key must be: the guns and the body are skeletal meshes, the AM_ ones montages, the rest animation sequences.
# (A name alone can pick the wrong file: '*Pistol*' also matches Lyra's pistol blueprints and item definitions.)
function Get-LyraKind([string]$Key) {
    if ($Key -like 'Gun*' -or $Key -like 'Body*') { return 'mesh' }
    if (@($LyraWants[$Key] | Where-Object { $_ -like 'AM_*' }).Count -gt 0) { return 'montage' }
    return 'sequence'
}

function Get-AssetKindScore([string]$File, [string]$Kind) {
    # 2: certainly that kind; 1: probably; 0: not (or cannot tell). Read from the package's name table, where each name is written whole
    # between a zero byte (the end of its length) and its own zero byte: the class of the asset is there, and the classes of what it uses.
    try {
        $fs = [IO.File]::OpenRead($File)
        try {
            $buf = New-Object byte[] ([Math]::Min([int64]262144, $fs.Length))
            $n = $fs.Read($buf, 0, $buf.Length)
        } finally { $fs.Dispose() }
        $t = [Text.Encoding]::GetEncoding(28591).GetString($buf, 0, $n)
    } catch { return 0 }
    $has = { param($name) $t.Contains([string][char]0 + $name + [string][char]0) }
    if (& $has 'BlueprintGeneratedClass') { return 0 }
    switch ($Kind) {
        'mesh' {
            if (-not (& $has 'SkeletalMesh')) { return 0 }
            if ((& $has 'AnimSequence') -or (& $has 'AnimMontage')) { return 0 }
            if (& $has 'SkeletalMeshLODInfo') { return 2 }
            return 1
        }
        'montage' {
            if (-not (& $has 'AnimMontage')) { return 0 }
            if (& $has 'SlotAnimationTrack') { return 2 }
            return 1
        }
        default {
            if (-not (& $has 'AnimSequence')) { return 0 }
            foreach ($no in @('AnimMontage', 'BlendSpace', 'BlendSpace1D', 'AimOffsetBlendSpace', 'AnimBlueprint', 'AnimBlueprintGeneratedClass', 'PoseAsset')) { if (& $has $no) { return 0 } }
            return 2
        }
    }
}

function Test-Lyra([string]$UProject) {
    # Lyra Starter Game, by its name or (made under another name) by its folders: the heroes' mannequin and the weapons.
    if (-not $UProject -or -not (Test-Path -LiteralPath $UProject -PathType Leaf)) { return $false }
    $c = Join-Path (Split-Path -Parent $UProject) 'Content'
    if (-not (Test-Path -LiteralPath (Join-Path $c 'Characters') -PathType Container)) { return $false }
    if ((Split-Path -Leaf $UProject) -like 'Lyra*.uproject') { return $true }
    return (Test-Path -LiteralPath (Join-Path $c 'Characters\Heroes\Mannequin') -PathType Container) -and (Test-Path -LiteralPath (Join-Path $c 'Weapons') -PathType Container)
}

# The .uproject files Unreal knows of: the projects opened and the folders projects were made in, kept in the editor's EditorSettings.ini
# (one for each engine version, in the local app data folder).
function Get-KnownProjects {
    $out = New-Object Collections.Generic.List[string]
    if (-not $env:LOCALAPPDATA) { return @() }
    $root = Join-Path $env:LOCALAPPDATA 'UnrealEngine'
    if (-not (Test-Path -LiteralPath $root -PathType Container)) { return @() }
    foreach ($ini in @(Get-ChildItem -LiteralPath $root -Recurse -Depth 5 -Filter 'EditorSettings.ini' -File -ErrorAction SilentlyContinue)) {
        foreach ($line in @(Get-Content -LiteralPath $ini.FullName -ErrorAction SilentlyContinue)) {
            foreach ($m in [regex]::Matches($line, '[A-Za-z]:[\\/][^"=,()]*?\.uproject')) { $out.Add(($m.Value -replace '/', '\')) }
            if ($line -match '^\+?CreatedProjectPaths=(.+)$') {
                $d = $Matches[1].Trim().Trim('"')
                if ($d -and (Test-Path -LiteralPath $d -PathType Container)) {
                    foreach ($u in @(Get-ChildItem -LiteralPath $d -Filter '*.uproject' -File -Recurse -Depth 1 -ErrorAction SilentlyContinue)) { $out.Add($u.FullName) }
                }
            }
        }
    }
    return @($out | Sort-Object -Unique)
}

# Every .uproject in the first few folder levels of each drive (not in Windows, the program folders, or inside other projects): the last
# way to find a project made somewhere unusual. Stops after 25,000 folders.
function Find-UProjectsDeep([string[]]$Roots = @(), [int]$MaxDepth = 5) {
    if ($Roots.Count -eq 0) { $Roots = @(Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue | Where-Object { $_.Root -and (Test-Path -LiteralPath $_.Root) } | ForEach-Object { $_.Root }) }
    $skip = '^(Windows|Program Files|Program Files \(x86\)|ProgramData|\$Recycle\.Bin|System Volume Information|AppData|Content|Intermediate|Saved|Binaries|DerivedDataCache|Plugins|Source|Config|node_modules|\..*)$'
    $found = New-Object Collections.Generic.List[string]
    $queue = New-Object Collections.Generic.Queue[object]
    foreach ($r in $Roots) { $queue.Enqueue(@($r, 0)) }
    $n = 0
    while ($queue.Count -gt 0 -and $n -lt 25000) {
        $item = $queue.Dequeue()
        $n++
        if ($n % 500 -eq 0) { Show-Status ('  looking for Lyra: ' + $n + ' folders ...') }
        try { foreach ($f in [IO.Directory]::GetFiles($item[0], '*.uproject')) { $found.Add($f) } } catch { continue }
        if ($item[1] -ge $MaxDepth) { continue }
        try { foreach ($d in [IO.Directory]::GetDirectories($item[0])) { if ((Split-Path -Leaf $d) -notmatch $skip) { $queue.Enqueue(@($d, ($item[1] + 1))) } } } catch { }
    }
    End-Status
    return $found.ToArray()
}

# Epic's launcher keeps what it downloaded for "Create Project" (its vault: ProgramData\Epic\EpicGamesLauncher\VaultCache, or where its settings
# put it), a whole project in each folder's "data": a sample is still there after the project made from it is gone. The newest version first.
function Get-VaultProjects([string]$Like) {
    if (-not $env:ProgramData) { return @() }
    $roots = New-Object Collections.Generic.List[string]
    $roots.Add((Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\VaultCache'))
    if ($env:LOCALAPPDATA) {
        $ini = Join-Path $env:LOCALAPPDATA 'EpicGamesLauncher\Saved\Config\Windows\GameUserSettings.ini'
        foreach ($line in @(Get-Content -LiteralPath $ini -ErrorAction SilentlyContinue)) { if ($line -match '^VaultCacheDirectories=(.+)$') { $roots.Add($Matches[1].Trim().Trim('"')) } }
    }
    $out = New-Object Collections.Generic.List[string]
    foreach ($r in ($roots | Select-Object -Unique)) {
        foreach ($d in @(Get-ChildItem -LiteralPath $r -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -like $Like } | Sort-Object Name -Descending)) {
            foreach ($u in @(Get-ChildItem -LiteralPath (Join-Path $d.FullName 'data') -Filter '*.uproject' -File -ErrorAction SilentlyContinue)) { $out.Add($u.FullName) }
        }
    }
    return $out.ToArray()
}

function Find-Lyra([string]$Near, [string[]]$Known = @(), [switch]$Deep) {
    # A Lyra Starter Game project: one named (dragged onto Sunset City, or found before), next to City Sample's folder, in Documents\Unreal
    # Projects, in the top two folder levels of each drive, one Unreal knows of, and (with -Deep) anywhere in the first few levels of a drive.
    foreach ($k in $Known) { if ($k -and (Test-Lyra $k)) { return $k } }
    $dirs = New-Object Collections.Generic.List[string]
    if ($Near) { $dirs.Add((Split-Path -Parent (Split-Path -Parent $Near))); $dirs.Add((Split-Path -Parent $Near)) }
    foreach ($d in (Get-DocumentFolders)) {
        if ($d) { $dirs.Add((Join-Path $d 'Unreal Projects')) }
    }
    foreach ($drv in @(Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
        if ($drv.Root -and (Test-Path -LiteralPath $drv.Root)) {
            foreach ($c in @(Get-ChildItem -LiteralPath $drv.Root -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -match 'Unreal|Projects|Epic|Games' })) { $dirs.Add($c.FullName) }
        }
    }
    foreach ($d in $dirs) {
        if (-not (Test-Path -LiteralPath $d)) { continue }
        foreach ($sub in @(@(Get-Item -LiteralPath $d) + @(Get-ChildItem -LiteralPath $d -Directory -ErrorAction SilentlyContinue))) {
            foreach ($u in @(Get-ChildItem -LiteralPath $sub.FullName -Filter '*.uproject' -File -ErrorAction SilentlyContinue | Sort-Object { -not ($_.Name -like 'Lyra*') })) {
                if (Test-Lyra $u.FullName) { return $u.FullName }
            }
        }
    }
    foreach ($u in (Get-KnownProjects)) { if (Test-Lyra $u) { return $u } }
    foreach ($u in (Get-VaultProjects 'Lyra*')) { if (Test-Lyra $u) { return $u } }
    if ($Deep) { foreach ($u in (Find-UProjectsDeep)) { if (Test-Lyra $u) { return $u } } }
    return $null
}

function Get-AssetRefs([string]$File) {
    # The other assets a .uasset uses: their package names (/Game/...) are written in plain text in the file's name table.
    $text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($File))
    return @([regex]::Matches($text, '/Game/[A-Za-z0-9_\-/]+') | ForEach-Object { $_.Value.TrimEnd('/') } | Sort-Object -Unique)
}

function Copy-LyraAssets([string]$LyraContent, [string]$CityContent) {
    # Finds what $LyraWants names in Lyra's Content, copies it and everything it uses (same folders, so the references still hold) into City
    # Sample's Content, never over a file that is already there. Returns the found assets: key -> /Game/Path/Name.Name
    $found = [ordered]@{}
    $all = @(Get-ChildItem -LiteralPath $LyraContent -Recurse -File -Include '*.uasset' -ErrorAction SilentlyContinue)
    $firsts = [ordered]@{}
    $scored = $false
    foreach ($k in $LyraWants.Keys) {
        # the first spelling's shortest name that is certainly the right kind of asset, else one that probably is
        $kind = Get-LyraKind $k
        $best = $null; $maybe = $null
        foreach ($pat in $LyraWants[$k]) {
            foreach ($f in @($all | Where-Object { $_.BaseName -like $pat } | Sort-Object { $_.BaseName.Length } | Select-Object -First 25)) {
                if (-not $firsts.Contains($k)) { $firsts[$k] = $f }
                $score = Get-AssetKindScore $f.FullName $kind
                if ($score -ge 2) { $best = $f; break }
                if ($score -ge 1 -and -not $maybe) { $maybe = $f }
            }
            if ($best) { break }
        }
        $hit = $best
        if (-not $hit) { $hit = $maybe }
        if ($hit) { $scored = $true; $found[$k] = $hit }
    }
    if (-not $scored) { foreach ($k in $firsts.Keys) { $found[$k] = $firsts[$k] } }          # (no kind could be read in any file: the first name found, as before)
    foreach ($k in @($found.Keys)) {
        $f = $found[$k]
        $rel = $f.FullName.Substring($LyraContent.Length).TrimStart('\', '/') -replace '\\', '/' -replace '\.uasset$', ''
        $found[$k] = '/Game/' + $rel + '.' + $f.BaseName
    }
    $queue = New-Object Collections.Generic.Queue[string]
    $seen = New-Object 'Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($v in $found.Values) { $queue.Enqueue(($v -replace '\.[^./]+$', '')) }
    $copied = 0
    while ($queue.Count -gt 0 -and $seen.Count -lt 6000) {
        $pkg = $queue.Dequeue()
        if (-not $seen.Add($pkg)) { continue }
        $rel = $pkg.Substring(6) -replace '/', '\'
        $src = Join-Path $LyraContent ($rel + '.uasset')
        if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { continue }
        foreach ($ext in @('.uasset', '.uexp', '.ubulk', '.uptnl')) {
            $s = Join-Path $LyraContent ($rel + $ext)
            $d = Join-Path $CityContent ($rel + $ext)
            if ((Test-Path -LiteralPath $s -PathType Leaf) -and -not (Test-Path -LiteralPath $d)) {
                New-Item -ItemType Directory -Force -Path (Split-Path -Parent $d) | Out-Null
                Copy-Item -LiteralPath $s -Destination $d -Force
                $copied++
            }
        }
        foreach ($ref in (Get-AssetRefs $src)) { if (-not $seen.Contains($ref)) { $queue.Enqueue($ref) } }
        if ($seen.Count % 50 -eq 0) { Show-Status ('  ' + $seen.Count + ' assets looked at, ' + $copied + ' files copied ...') }
    }
    End-Status
    Say ('Copied ' + $copied + ' files from Lyra (' + $seen.Count + ' assets).')
    return $found
}

function Get-ProjectEngine([string]$UProject) {
    # The Unreal version a project was made for ("5.6"), from its .uproject; '' if it does not say one (a source-built engine's id, or nothing).
    $e = ''
    try { $e = [string](Get-Content -Raw -LiteralPath $UProject -ErrorAction Stop | ConvertFrom-Json).EngineAssociation } catch { return '' }
    if ($e -match '^\d+\.\d+') { return $Matches[0] }
    return ''
}

function Install-LyraAssets([string]$CityUProject, $State, [string]$ScHome) {
    # Never stops the rest: without Lyra the game uses simple shapes for the guns and no arm animations.
    $cityDir = Split-Path -Parent $CityUProject
    $manifest = Join-Path $cityDir 'Saved\SunsetCityLyra.txt'
    $lyra = Find-Lyra $CityUProject @([string]$script:LyraHint, [string]$State['LyraProject']) -Deep:(-not (Test-Path -LiteralPath $manifest))
    $script:LyraProject = $lyra
    if ($lyra -and $State['LyraProject'] -ne $lyra) { $State['LyraProject'] = $lyra; Save-State $ScHome $State }
    if (-not $lyra) {
        if (-not (Test-Path -LiteralPath $manifest)) {
            $script:SetupNotes.Add('Lyra Starter Game was not found (looked next to City Sample, in Documents\Unreal Projects, in the projects Unreal knows of, and in the first five folder levels of each drive).')
            Say 'For real gun models and arm animations, the game uses Epic''s free Lyra Starter Game (about 10 GB):' Yellow
            Say '  In the Epic Games Launcher: Unreal Engine, Library, find "Lyra Starter Game" (in Fab Library), click "Create Project",' Yellow
            $ver = Get-ProjectEngine $CityUProject
            Say ('  choose the same folder City Sample is in (' + (Split-Path -Parent $cityDir) + ')' + $(if ($ver) { ' and version ' + $ver }) + '. Then double-click Sunset City again.') Yellow
            Say '  (No need to open it: this window copies what it needs.) Until then the guns are simple shapes.' Yellow
            Say '  If you have it somewhere this window does not find, drag its .uproject file onto the Sunset City icon.' Yellow
        }
        return
    }
    # (an older Unreal cannot load files saved by a newer one: Lyra made for 5.7 is no use to City Sample on 5.6)
    $lyraVer = Get-ProjectEngine $lyra
    $cityVer = Get-ProjectEngine $CityUProject
    if ($lyraVer -and $cityVer -and ([version]$lyraVer -gt [version]$cityVer)) {
        $script:SetupNotes.Add('Lyra Starter Game (' + $lyra + ') was made for Unreal ' + $lyraVer + ', newer than City Sample''s ' + $cityVer + ', which cannot load its files: nothing was copied from it.')
        Say ('Lyra Starter Game here was made for Unreal ' + $lyraVer + ', but City Sample is on ' + $cityVer + ', which cannot load its files.') Yellow
        Say ('  In the Epic Games Launcher, Fab Library, "Lyra Starter Game", click Create Project again and pick version ' + $cityVer + '. Then double-click Sunset City again.') Yellow
        return
    }
    $fp = Get-StringHash ($lyra + '|' + (($LyraWants.Keys) -join ',') + '|4')
    if ($State['Lyra'] -eq $fp -and (Test-Path -LiteralPath $manifest)) { Say 'Gun models and animations from Lyra: already there.' Green; return }
    Title ('Copying gun models and animations from Lyra (' + (Split-Path -Parent $lyra) + ')')
    $found = Copy-LyraAssets (Join-Path (Split-Path -Parent $lyra) 'Content') (Join-Path $cityDir 'Content')
    $lines = New-Object Collections.Generic.List[string]
    $lines.Add('# What Sunset City found in Lyra (written by the one-click script; the game reads it).')
    foreach ($k in $found.Keys) { $lines.Add($k + '=' + $found[$k]) }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $manifest) | Out-Null
    Set-Content -LiteralPath $manifest -Value $lines -Encoding ASCII
    $missing = @($LyraWants.Keys | Where-Object { -not $found.Contains($_) })
    if ($missing.Count -gt 0) { Say ('(Not found in Lyra: ' + ($missing -join ', ') + '.)') Yellow; $script:SetupNotes.Add('Not found in Lyra (' + $lyra + '): ' + ($missing -join ', ')) }
    Say ('Gun models and animations: ' + $found.Count + ' of ' + $LyraWants.Count + ' found.') Green
    $State['Lyra'] = $fp
    Save-State $ScHome $State
}

# ------------------------------------------------------------------ your own moves (motion capture)

# FBX files in <Sunset City's folder>\MyMoves (C:\SunsetCity\MyMoves), from a motion-capture app, exported for the "UE5 Mannequin" skeleton:
# each is imported into City Sample (Content\SunsetCity\MyMoves) by the editor, without opening it, and listed in Saved\SunsetCityMoves.txt
# by its file name. The game uses a move in place of Lyra's when the name says what it is (Punch, Kick, PistolFire, Reload, ...: see the
# README in that folder). Only when the folder's files change.
$MovesReadme = @'
Your own moves for Sunset City
==============================
Put FBX files from a motion-capture app here (Move.ai, Rokoko Video, DeepMotion, ...), exported for the
"UE5 Mannequin" (UE5 Manny) skeleton, then double-click Sunset City: it imports them into the game.

Name each file after what it is. The game uses these names:
  Punch  Kick  Stab  Throw  Equip
  PistolFire  RifleFire  ShotgunFire       (or Fire: all three)
  PistolReload  RifleReload  ShotgunReload  (or Reload: all three)
  PistolIdle  RifleIdle                     (standing, gun ready)
  PistolAim  RifleAim                       (aiming down the sights)
  PistolWalk  PistolBack  PistolLeft  PistolRight   (moving with a pistol: forward, backwards, sideways)
  RifleWalk  RifleBack  RifleLeft  RifleRight
  Hit  Death  HandsUp  CarEnter  CarExit  Idle      (kept for what comes next)
Other names are imported too, for later.

Tips: trim the T-pose at the start; export walks "in place" (the app has a setting for it);
one move per file; a few seconds each.
'@

function Install-MyMoves([string]$UProject, [string]$Engine, $State, [string]$ScHome) {
    $dir = Join-Path $ScHome 'MyMoves'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $readme = Join-Path $dir 'README.txt'
    if (-not (Test-Path -LiteralPath $readme)) { Set-Content -LiteralPath $readme -Value $MovesReadme -Encoding ASCII }
    $files = @(Get-ChildItem -LiteralPath $dir -Filter '*.fbx' -File -ErrorAction SilentlyContinue | Sort-Object Name)
    $cityDir = Split-Path -Parent $UProject
    $list = Join-Path $cityDir 'Saved\SunsetCityMoves.txt'
    if ($files.Count -eq 0) {
        Say ('Your own moves: none yet. Put FBX files from a motion-capture app in ' + $dir + ' (see README.txt there).')
        if (Test-Path -LiteralPath $list) { Remove-Item -LiteralPath $list -Force }
        return
    }
    # the skeleton to put them on: Lyra's mannequin, if Lyra's animations were copied in (else each file brings its own)
    $skel = ''
    $content = Join-Path $cityDir 'Content'
    $sk = @(Get-ChildItem -LiteralPath (Join-Path $content 'Characters') -Filter 'SK_Mannequin.uasset' -File -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1)
    if ($sk.Count -gt 0) { $skel = '/Game/' + ($sk[0].FullName.Substring($content.Length).TrimStart('\', '/') -replace '\\', '/' -replace '\.uasset$', '') + '.SK_Mannequin' }
    $fp = Get-StringHash ((($files | ForEach-Object { $_.Name + ':' + $_.Length + ':' + $_.LastWriteTimeUtc.Ticks }) -join '|') + '|' + $skel + '|1')
    if ($State['Moves'] -eq $fp -and (Test-Path -LiteralPath $list)) { Say ('Your own moves: ' + $files.Count + ', already imported.') Green; return }

    Title ('Importing your own moves (' + $files.Count + ' files: a few minutes, the editor works without a window)')
    $py = Join-Path $ScHome 'import_moves.py'
    $script = @'
import os, unreal
SRC = r"__SRC__"
OUT = r"__OUT__"
SKEL = "__SKEL__"
DEST = "/Game/SunsetCity/MyMoves"
skel = unreal.load_asset(SKEL) if SKEL else None

def task(path, name, with_mesh):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("automated_import_should_detect_type", False)
    if with_mesh:
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    else:
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        ui.set_editor_property("skeleton", skel)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path)
    t.set_editor_property("destination_path", DEST + ("/" + name if with_mesh else ""))
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    t.set_editor_property("options", ui)
    return t

def anims(t):
    found = []
    for p in (t.get_editor_property("imported_object_paths") or []):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.AnimSequence):
            found.append(a.get_path_name())
    return found

tools = unreal.AssetToolsHelpers.get_asset_tools()
lines = ["# Your own moves, imported by Sunset City's one-click script (the game reads this)."]
for f in sorted(os.listdir(SRC)):
    if not f.lower().endswith(".fbx"):
        continue
    name = "".join(c for c in os.path.splitext(f)[0] if c.isalnum() or c == "_") or "Move"
    path = os.path.join(SRC, f)
    got = []
    if skel:
        t = task(path, name, False)
        tools.import_asset_tasks([t])
        got = anims(t)
    if not got:
        t = task(path, name, True)
        tools.import_asset_tasks([t])
        got = anims(t)
    if got:
        lines.append(name + "=" + got[0])
        unreal.log("Sunset City: imported " + f + " as " + got[0])
    else:
        unreal.log_warning("Sunset City: " + f + " had no animation that could be imported")
with open(OUT, "w") as o:
    o.write("\n".join(lines) + "\n")
'@
    $script = $script.Replace('__SRC__', $dir).Replace('__OUT__', $list).Replace('__SKEL__', $skel)
    Set-Content -LiteralPath $py -Value $script -Encoding ASCII
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $list) | Out-Null
    if (Test-Path -LiteralPath $list) { Remove-Item -LiteralPath $list -Force }
    $cmd = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $log = Join-Path $ScHome 'moves.log'
    $args2 = '"' + $UProject + '" -run=pythonscript -script="' + $py + '" -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput'
    $p = Start-Process -FilePath $cmd -ArgumentList $args2 -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError ($log + '.err')
    $null = $p.Handle
    $t0 = Get-Date
    while (-not $p.WaitForExit(3000)) { Show-Status ('  [' + [int]((Get-Date) - $t0).TotalMinutes + ' min] importing ...') }
    End-Status
    if (-not (Test-Path -LiteralPath $list)) { throw ('the editor finished (code ' + $p.ExitCode + ') without listing what it imported.') }
    $got = @(Get-Content -LiteralPath $list | Where-Object { $_ -and -not $_.StartsWith('#') })
    $names = @($got | ForEach-Object { ($_ -split '=', 2)[0] })
    Say ('Your own moves: ' + $got.Count + ' of ' + $files.Count + ' imported (' + ($names -join ', ') + ').') Green
    if ($got.Count -lt $files.Count) { Say ('(The rest had no animation that could be read: see ' + $log + '.)') Yellow }
    $State['Moves'] = $fp
    Save-State $ScHome $State
}

# ------------------------------------------------------------------ the interiors (Poly Haven's free models and textures)

# The rooms you can walk into (corner shops, apartments, boxing gyms, garages) are made of Poly Haven's models and textures, which are free
# for anything (CC0: no account, nothing to accept). The plugin's Interiors\downloads.txt lists the files (about 350 MB); they are kept in
# <Sunset City's folder>\Interiors\cache, each checked against its size and checksum. The editor then turns them into City Sample assets
# without opening a window (Interiors\sunset_interiors.py) and lists them in Saved\SunsetCityInteriors.txt, which the game reads. Only when
# the list, the rooms or the script change.
function Get-Md5([string]$Path) {
    try { return (Get-FileHash -LiteralPath $Path -Algorithm MD5).Hash.ToLower() } catch { return '' }
}

function Get-InteriorsFingerprint([string]$UProject, [string]$Engine, [string]$PluginDir) {
    $src = Join-Path $PluginDir 'Interiors'
    $fp = Get-StringHash ((@('downloads.txt', 'interiors.json', 'sunset_interiors.py') | ForEach-Object { (Get-FileHash -LiteralPath (Join-Path $src $_) -Algorithm SHA256).Hash }) -join '|')
    return (Get-StringHash ($fp + '|' + $Engine + '|' + $UProject + '|4'))
}

# The lines of the editor's log that say what went wrong (Python's error and where it was, the editor's errors).
function Get-ImportErrors([string]$Log, [int]$Max = 12) {
    if (-not (Test-Path -LiteralPath $Log)) { return @() }
    $all = @(Get-Content -LiteralPath $Log -ErrorAction SilentlyContinue)
    $tb = -1
    for ($i = $all.Count - 1; $i -ge 0; $i--) { if ($all[$i] -match 'Traceback \(most recent call last\)') { $tb = $i; break } }
    if ($tb -ge 0) { return @($all[$tb..([Math]::Min($all.Count - 1, $tb + 30))] | Where-Object { $_ -match '\S' } | Select-Object -Last $Max) }
    return @($all | Where-Object { $_ -match '(?i)\berror\b|fatal|exception|assertion failed' } | Select-Object -Last $Max)
}

# Runs one function of sunset_interiors.py in City Sample's editor, without a window (-Render: with a renderer). Its log is where Unreal's own
# goes. Returns how it ended, for a message.
function Invoke-InteriorsPython([string]$UProject, [string]$Engine, [string]$ScHome, [string]$Dir, [string]$File, [string]$Call, [string]$Log, [string]$Doing, [int]$Most, [switch]$Render) {
    $py = Join-Path $ScHome $File
    Set-Content -LiteralPath $py -Encoding ASCII -Value @('import sys', ('sys.path.insert(0, r"' + $Dir + '")'), 'import sunset_interiors', ('sunset_interiors.' + $Call))
    $cmd = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    if (-not (Test-Path -LiteralPath $cmd -PathType Leaf)) { throw ('the engine has no ' + $cmd + '.') }
    $a = '"' + $UProject + '" -run=pythonscript -script="' + $py + '" -unattended -nop4 -nosplash ' + $(if ($Render) { '-AllowCommandletRendering' } else { '-nullrhi' }) + ' -stdout -FullStdOutLogOutput'
    $p = Start-Process -FilePath $cmd -ArgumentList $a -NoNewWindow -PassThru -RedirectStandardOutput $Log -RedirectStandardError ($Log + '.err')
    $null = $p.Handle
    $t0 = Get-Date
    while (-not $p.WaitForExit(3000)) {
        $last = ''
        try { $last = @(Get-Content -LiteralPath $Log -Tail 40 -ErrorAction SilentlyContinue | Where-Object { $_ -match 'Sunset City interiors: importing' } | Select-Object -Last 1) -join '' } catch { }
        if ($last -match 'importing (\d+ of \d+)') { $last = ': ' + $Matches[1] } else { $last = '' }
        Show-Status ('  [' + [int]((Get-Date) - $t0).TotalMinutes + ' min] ' + $Doing + $last + ' ...')
        if (((Get-Date) - $t0).TotalMinutes -gt $Most) { try { $p.Kill() } catch { }; End-Status; return ('stopped after ' + $Most + ' minutes') }
    }
    End-Status
    return ('code ' + $p.ExitCode)
}

function Install-Interiors([string]$UProject, [string]$Engine, [string]$PluginDir, $State, [string]$ScHome) {
    $src = Join-Path $PluginDir 'Interiors'
    $list = Join-Path $src 'downloads.txt'
    $rooms = Join-Path $src 'interiors.json'
    $script = Join-Path $src 'sunset_interiors.py'
    foreach ($f in @($list, $rooms, $script)) { if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { throw ('the plugin has no ' + $f + '.') } }
    $cityDir = Split-Path -Parent $UProject
    $report = Join-Path $cityDir 'Saved\SunsetCityInteriors.txt'
    $fp = Get-InteriorsFingerprint $UProject $Engine $PluginDir
    if ($State['Interiors'] -eq $fp -and (Test-Path -LiteralPath $report)) { Say 'The interiors: already there.' Green; return }
    # (the editor's part failed last time with these same files: it takes up to half an hour and would fail the same way, so it waits for a fix)
    if ($State['InteriorsFailed'] -eq $fp -and -not $Rebuild) {
        Say ('The interiors: not tried again (the editor could not make them last time; details in ' + (Join-Path $ScHome 'interiors.log') + '). They are tried again when a fix comes.') Yellow
        $script:SetupNotes.Add('The interiors were not tried again: the editor could not make them last time, with the same files.')
        return
    }

    # 1. the files
    $todo = New-Object Collections.Generic.List[object]
    $total = [int64]0
    foreach ($line in [IO.File]::ReadAllLines($list)) {
        if (-not $line -or $line.StartsWith('#')) { continue }
        $p = $line.Split("`t")
        if ($p.Count -lt 4) { continue }
        if ($p[0] -match '\.\.' -or $p[0] -match '^[\\/]' -or $p[0] -match ':') { throw ('a strange name in the list of interiors files: ' + $p[0]) }
        # (Poly Haven's free models, and the game's own: a branch of its own repository, at one fixed point of it)
        if (-not ($p[1].StartsWith('https://dl.polyhaven.org/') -or $p[1] -match '^https://raw\.githubusercontent\.com/rauf-mushtaq/sunset\.city/[0-9a-f]{40}/')) { throw ('a file in the list of interiors files is not from Poly Haven or the game''s own: ' + $p[1]) }
        $todo.Add(@($p[0], $p[1], [int64]$p[2], $p[3].Trim().ToLower()))
        $total += [int64]$p[2]
    }
    if ($todo.Count -eq 0) { throw 'the list of interiors files is empty.' }
    $cache = Join-Path $ScHome 'Interiors\cache'
    New-Item -ItemType Directory -Force -Path $cache | Out-Null
    Title ('The interiors: models and textures, Poly Haven''s and the game''s own (' + $todo.Count + ' files, ' + [int]($total / 1MB) + ' MB; free to use, whose they are is in unreal/CREDITS.md)')
    $got = [int64]0
    $fetched = 0
    $n = 0
    foreach ($e in $todo) {
        $n++
        $out = Join-Path $cache ($e[0] -replace '/', '\')
        $ok = (Test-Path -LiteralPath $out -PathType Leaf) -and ((Get-Item -LiteralPath $out).Length -eq $e[2])
        if ($ok -and $e[3]) { $h = Get-Md5 $out; $ok = (-not $h) -or ($h -eq $e[3]) }
        if (-not $ok) {
            Show-Status ('  ' + $n + ' of ' + $todo.Count + ' (' + [int]($got / 1MB) + ' of ' + [int]($total / 1MB) + ' MB): ' + (Split-Path -Leaf $out))
            $tries = 0
            while ($true) {
                try {
                    Get-File $e[1] $out
                    $len = (Get-Item -LiteralPath $out).Length
                    if ($len -ne $e[2]) { throw ('it came to ' + $len + ' bytes, not ' + $e[2] + '.') }
                    $h = Get-Md5 $out
                    if ($e[3] -and $h -and $h -ne $e[3]) { throw 'it does not match its checksum.' }
                    break
                } catch {
                    $tries++
                    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Force }
                    # (asked to slow down: GitHub hands out only so many files a minute, so wait for the next one)
                    $slow = $_.Exception.Message -match '429|too many requests'
                    if ($tries -ge $(if ($slow) { 8 } else { 3 })) { throw ('could not download ' + $e[1] + ': ' + $_.Exception.Message) }
                    if ($slow) { Show-Status ('  ' + $n + ' of ' + $todo.Count + ': GitHub asks us to wait a moment ...'); Start-Sleep -Seconds (20 * $tries) } else { Start-Sleep -Seconds (3 * $tries) }
                }
            }
            $fetched++
        }
        $got += $e[2]
    }
    End-Status
    Say ('Models and textures: ' + $todo.Count + ' files (' + $fetched + ' downloaded now).') Green

    # 2. into City Sample, by the editor without a window
    Title 'The interiors: the editor makes them into City Sample assets (3 to 15 minutes the first time, no window)'
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $report) | Out-Null
    if (Test-Path -LiteralPath $report) { Remove-Item -LiteralPath $report -Force }
    $State.Remove('Paints')
    # (what an earlier version made goes first: from disk that is a moment, in the editor many minutes. The folder holds nothing else.)
    $old = Join-Path (Split-Path -Parent $UProject) 'Content\SunsetCity\Interiors'
    if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
    $log = Join-Path $ScHome 'interiors.log'
    $code = Invoke-InteriorsPython $UProject $Engine $ScHome $src 'import_interiors.py' ('run_in_unreal(r"' + $cache + '", r"' + $rooms + '", r"' + $report + '")') $log 'importing' 120
    if (-not (Test-Path -LiteralPath $report)) {
        $State['InteriorsFailed'] = $fp
        Save-State $ScHome $State
        $why = @(Get-ImportErrors $log 4)
        throw ('the editor finished (' + $code + ') without listing what it made.' + $(if ($why.Count -gt 0) { ' It said: ' + (($why | ForEach-Object { $_.Trim() }) -join ' / ') } else { '' }))
    }
    $lines = @(Get-Content -LiteralPath $report)
    $made = @($lines | Where-Object { $_ -match '^#made ' } | Select-Object -First 1)
    $warn = @($lines | Where-Object { $_.StartsWith('#warning') })
    Say ('The interiors: ' + $(if ($made.Count -gt 0) { $made[0].Substring(6) } else { '?' }) + ' meshes made.') Green
    if ($warn.Count -gt 0) {
        Say ('(' + $warn.Count + ' notes, in ' + $report + ':') Yellow
        foreach ($w in ($warn | Select-Object -First 5)) { Say ('  ' + $w.Substring(9)) Yellow }
        Say ')' Yellow
    }
    $State['Interiors'] = $fp
    $State.Remove('InteriorsFailed')
    Save-State $ScHome $State
}

function Install-Paints([string]$UProject, [string]$Engine, [string]$PluginDir, $State, [string]$ScHome) {
    # What the walls, the floors and the things look like, and what else the editor makes itself (the view through an open door, the seas): a run
    # of their own, with a renderer. Unreal 5.9 makes no materials without one, and brings the models in many times slower with one. Without
    # them plain colours stand in.
    $report = Join-Path (Split-Path -Parent $UProject) 'Saved\SunsetCityInteriors.txt'
    if (-not (Test-Path -LiteralPath $report) -or -not $State['Interiors']) { return }
    $fp = Get-StringHash ((Get-InteriorsFingerprint $UProject $Engine $PluginDir) + '|paints|2')
    if ($State['Paints'] -eq $fp) { Say 'The paints: already there.' Green; return }
    if ($State['PaintsFailed'] -eq $fp -and -not $Rebuild) { Say 'The paints: not tried again (the editor could not make them last time).' Yellow; return }
    Title 'The paints: what every wall, floor and thing looks like, water, open doors (5 to 20 minutes the first time, no window)'
    $src = Join-Path $PluginDir 'Interiors'
    $log = Join-Path $ScHome 'paints.log'
    $code = Invoke-InteriorsPython $UProject $Engine $ScHome $src 'paint_interiors.py' ('paint_in_unreal(r"' + (Join-Path $ScHome 'Interiors\cache') + '", r"' + (Join-Path $src 'interiors.json') + '", r"' + $report + '")') $log 'painting' 90 -Render
    $lines = @(Get-Content -LiteralPath $report)
    $n = @($lines | Where-Object { $_ -match '^#painted ' } | Select-Object -First 1)
    if ($n.Count -eq 0) {
        $State['PaintsFailed'] = $fp
        Save-State $ScHome $State
        throw ('the editor finished (' + $code + ') without saying what it painted. ' + ((@(Get-ImportErrors $log 4) | ForEach-Object { $_.Trim() }) -join ' / '))
    }
    Say ('The paints: ' + $n[0].Substring(9) + ' made.') Green
    foreach ($w in @($lines | Where-Object { $_.StartsWith('#warning') -and $_ -match 'stands in for it' } | Select-Object -First 5)) { Say ('  ' + $w.Substring(9)) Yellow }
    $State['Paints'] = $fp
    $State.Remove('PaintsFailed')
    Save-State $ScHome $State
}

# ------------------------------------------------------------------ building and starting

function Invoke-Build([string]$Engine, [string]$Target, [string]$UProject, [string]$Log) {
    # Builds City Sample's editor with the plugin; shows the newest line while it runs. Returns the exit code.
    $bat = Get-EngineBuildTool $Engine
    if (-not $bat) { throw ('There is nothing to build with in ' + $Engine + ' (no Engine\Build\BatchFiles\Build.bat): is that engine fully installed? The launcher''s "Verify" on it puts back what is missing.') }
    if (Test-Path -LiteralPath $Log) { Remove-Item -LiteralPath $Log -Force }
    $line = '/d /s /c ""' + $bat + '" ' + $Target + ' Win64 Development -Project="' + $UProject + '" -WaitMutex -NoHotReloadFromIDE > "' + $Log + '" 2>&1"'
    # (started by .NET itself rather than Start-Process: when a build ends within a moment, Start-Process can hand back a process with no exit
    # code, and a build that worked would look like one that stopped with "code ")
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $env:ComSpec
    $psi.Arguments = $line
    $psi.UseShellExecute = $false
    $p = [System.Diagnostics.Process]::Start($psi)
    $t0 = Get-Date
    while (-not $p.WaitForExit(3000)) {
        $last = ''
        try { $last = (Get-Content -LiteralPath $Log -Tail 1 -ErrorAction Stop) } catch { }
        Show-Status ('  [' + [int]((Get-Date) - $t0).TotalMinutes + ' min] ' + ([string]$last).Trim())
    }
    End-Status
    return $p.ExitCode
}

function Test-BuildOutOfMemory([string]$Log) {
    # The compiler ran out of memory: too many compiling at once for Windows' paging file (C3859 "Failed to create virtual memory for PCH",
    # Windows error 1455 "The paging file is too small", C1076 / C1060 out of heap space).
    if (-not $Log -or -not (Test-Path -LiteralPath $Log)) { return $false }
    try { return [bool](Select-String -LiteralPath $Log -Pattern 'C3859|C1076|C1060|paging file is too small|out of heap space' -Quiet) } catch { return $false }
}

function Set-GentleBuild([string]$ProjectDir) {
    # City Sample's own UnrealBuildTool settings (Saved\UnrealBuildTool\BuildConfiguration.xml, read for City Sample's builds only): two compiles
    # at a time, with UnrealBuildTool's own executor (MaxParallelActions applies to that one) instead of the Build Accelerator. Not if there is
    # such a file already that this did not write. True if it is in place.
    $folder = Join-Path $ProjectDir 'Saved\UnrealBuildTool'
    $file = Join-Path $folder 'BuildConfiguration.xml'
    $mark = 'Written by Sunset City'
    if (Test-Path -LiteralPath $file) {
        $had = [string](Get-Content -Raw -LiteralPath $file -ErrorAction SilentlyContinue)
        if ($had -notmatch $mark) { return $false }
    }
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    Set-Content -LiteralPath $file -Encoding ASCII -Value @(
        '<?xml version="1.0" encoding="utf-8" ?>',
        ('<!-- ' + $mark + ' after the compiler ran out of memory: two compiles at a time. Delete this file to go back to the usual. -->'),
        '<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">',
        '  <BuildConfiguration>',
        '    <MaxParallelActions>2</MaxParallelActions>',
        '    <bAllowUBALocalExecutor>false</bAllowUBALocalExecutor>',
        '  </BuildConfiguration>',
        '</Configuration>')
    return $true
}

function Get-ReportPath { return (Join-Path ([Environment]::GetFolderPath('Desktop')) 'Sunset City - send this to Claude.txt') }

function Write-Report([string]$Step, [string]$Message, [string]$Log, $Info) {
    $out = Get-ReportPath
    $t = New-Object Text.StringBuilder
    [void]$t.AppendLine('Sunset City (Unreal, City Sample) stopped at: ' + $Step)
    [void]$t.AppendLine('What went wrong: ' + $Message)
    [void]$t.AppendLine('When: ' + (Get-Date -Format 'yyyy-MM-dd HH:mm') + '   Windows: ' + [Environment]::OSVersion.VersionString)
    foreach ($k in $Info.Keys) { [void]$t.AppendLine($k + ': ' + $Info[$k]) }
    if ($Log -and (Test-Path -LiteralPath $Log)) {
        $all = @(Get-Content -LiteralPath $Log -ErrorAction SilentlyContinue)
        $errs = @($all | Where-Object { $_ -match '(?i)\berror\b|fatal|unresolved|cannot open' } | Select-Object -First 60)
        [void]$t.AppendLine('')
        [void]$t.AppendLine('--- errors in the log (' + $Log + ')')
        foreach ($l in $errs) { [void]$t.AppendLine($l) }
        [void]$t.AppendLine('--- the end of the log')
        foreach ($l in @($all | Select-Object -Last 40)) { [void]$t.AppendLine($l) }
    }
    Set-Content -LiteralPath $out -Value $t.ToString() -Encoding UTF8
    try { Set-Clipboard -Value $t.ToString() } catch { }
    return $out
}

# ------------------------------------------------------------------ the checkup

# The newest log of the game itself (City Sample's Saved\Logs, the ones started with -game: the editor's own runs write there too).
function Find-GameLog([string]$ProjectDir) {
    $logs = @(Get-ChildItem -LiteralPath (Join-Path $ProjectDir 'Saved\Logs') -Filter '*.log' -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTimeUtc -Descending)
    foreach ($l in ($logs | Select-Object -First 12)) {
        $head = @(Get-Content -LiteralPath $l.FullName -TotalCount 80 -ErrorAction SilentlyContinue)
        if (@($head | Where-Object { $_ -match 'Command ?Line:' -and $_ -match '(?i)(^|\s)-game(\s|$)' }).Count -gt 0) { return $l.FullName }
    }
    return $null
}

# What the game has (Lyra's gun models and animations, the rooms) and what the last game said about them. Always written to <Sunset City's
# folder>\checkup.txt; when something is missing, also to the desktop (and the clipboard) to send. Returns what is missing.
function Write-Checkup([string]$UProject, [string]$ScHome, [string]$OutFile = '') {
    $cityDir = Split-Path -Parent $UProject
    $content = Join-Path $cityDir 'Content'
    $missing = New-Object Collections.Generic.List[string]
    $t = New-Object Text.StringBuilder
    $add = { param($line) [void]$t.AppendLine($line) }
    & $add ('Sunset City checkup, ' + (Get-Date -Format 'yyyy-MM-dd HH:mm') + '   Windows: ' + [Environment]::OSVersion.VersionString)
    & $add ('City Sample: ' + $UProject)
    $verFile = Join-Path $cityDir 'Saved\SunsetCityVersion.txt'
    $built = $(if (Test-Path -LiteralPath $verFile) { ([string](Get-Content -LiteralPath $verFile -TotalCount 1)).Trim() } else { '' })
    & $add ('Built: version ' + $(if ($built) { $built } else { 'unknown' }))

    # Lyra
    & $add ''
    & $add '--- Gun models and animations (from Lyra Starter Game)'
    & $add ('Lyra project: ' + $(if ($script:LyraProject) { $script:LyraProject } else { 'not found' }))
    $manifest = Join-Path $cityDir 'Saved\SunsetCityLyra.txt'
    if (Test-Path -LiteralPath $manifest) {
        $entries = @(Get-Content -LiteralPath $manifest | Where-Object { $_ -and -not $_.StartsWith('#') -and $_.Contains('=') })
        $gone = New-Object Collections.Generic.List[string]
        foreach ($e in $entries) {
            $k = $e.Substring(0, $e.IndexOf('='))
            $v = $e.Substring($e.IndexOf('=') + 1).Trim()
            $pkg = $v -replace '\.[^./]+$', ''
            $file = $(if ($pkg.StartsWith('/Game/')) { Join-Path $content (($pkg.Substring(6) -replace '/', '\') + '.uasset') } else { '' })
            $ok = $file -and (Test-Path -LiteralPath $file -PathType Leaf)
            & $add ('  ' + $k + ' = ' + $v + $(if ($ok) { '' } else { '   (NOT in City Sample''s Content)' }))
            if (-not $ok) { $gone.Add($k) }
        }
        & $add ('Saved\SunsetCityLyra.txt: ' + $entries.Count + ' of ' + $LyraWants.Count + ' found in Lyra')
        if ($entries.Count -eq 0) { $missing.Add('Lyra was found, but none of the gun models and animations the game wants were in it.') }
        elseif ($gone.Count -gt 0) { $missing.Add('' + $gone.Count + ' of the gun models and animations from Lyra are not in City Sample''s Content: ' + ($gone -join ', ') + '.') }
    } else {
        & $add 'Saved\SunsetCityLyra.txt: not there'
        $missing.Add('No gun models or animations: Lyra Starter Game was not found, so nothing was copied from it.')
    }

    # the interiors
    & $add ''
    & $add '--- The interiors (rooms to go into)'
    $report = Join-Path $cityDir 'Saved\SunsetCityInteriors.txt'
    $ilog = Join-Path $ScHome 'interiors.log'
    if (Test-Path -LiteralPath $report) {
        $lines = @(Get-Content -LiteralPath $report)
        $made = @($lines | Where-Object { $_ -match '^#made ' } | Select-Object -First 1)
        $axes = @($lines | Where-Object { $_ -match '^#axes ' } | Select-Object -First 1)
        $warn = @($lines | Where-Object { $_.StartsWith('#warning') })
        & $add ('Saved\SunsetCityInteriors.txt: ' + $(if ($made.Count) { $made[0].Substring(1) } else { 'no #made line' }) + $(if ($axes.Count) { ', ' + $axes[0].Substring(1) } else { '' }) + ', ' + $warn.Count + ' notes')
        foreach ($w in ($warn | Select-Object -First 25)) { & $add ('  ' + $w.Substring(9)) }
        if ($made.Count -and $made[0] -match '^#made (\d+) of (\d+)' -and [int]$Matches[1] -lt [int]$Matches[2]) { $missing.Add('The interiors: only ' + $Matches[1] + ' of ' + $Matches[2] + ' models came in.') }
    } else {
        & $add 'Saved\SunsetCityInteriors.txt: not there'
        $missing.Add('No rooms to go into: the interiors were not made.')
    }
    if (Test-Path -LiteralPath $ilog) {
        $il = @(Get-Content -LiteralPath $ilog -ErrorAction SilentlyContinue)
        & $add ('interiors.log (' + $il.Count + ' lines), what it says about them:')
        foreach ($l in @($il | Where-Object { $_ -match 'Sunset City interiors|LogPython' } | Select-Object -Last 40)) { & $add ('  ' + $l) }
        foreach ($l in @(Get-ImportErrors $ilog 20)) { & $add ('  > ' + $l) }
        & $add '  ... the end of it:'
        foreach ($l in @($il | Select-Object -Last 15)) { & $add ('  ' + $l) }
    }
    if (Test-Path -LiteralPath ($ilog + '.err')) {
        $err = @(Get-Content -LiteralPath ($ilog + '.err') -ErrorAction SilentlyContinue | Where-Object { $_ -match '\S' } | Select-Object -First 20)
        if ($err.Count) { & $add 'interiors.log.err:'; foreach ($l in $err) { & $add ('  ' + $l) } }
    }
    # what the city's parts round each door are called, and what the game took each building to be (the game writes it as you go up to doors)
    $blds = Join-Path $cityDir 'Saved\SunsetCityBuildings.txt'
    if (Test-Path -LiteralPath $blds) {
        $bl = @(Get-Content -LiteralPath $blds -ErrorAction SilentlyContinue | Where-Object { $_ -match '\S' -and -not $_.StartsWith('#') })
        & $add ('Saved\SunsetCityBuildings.txt: ' + $bl.Count + ' doors looked at; the first 30 (where: what the game took it to be (the words that said so): the names round it):')
        foreach ($l in ($bl | Select-Object -First 30)) { & $add ('  ' + $(if ($l.Length -gt 600) { $l.Substring(0, 600) + ' ...' } else { $l })) }
    }

    # the last game
    & $add ''
    $gl = Find-GameLog $cityDir
    if ($gl) {
        & $add ('--- The last game (' + $gl + ', ' + (Get-Item -LiteralPath $gl).LastWriteTime.ToString('yyyy-MM-dd HH:mm') + ')')
        foreach ($h in @(Select-String -LiteralPath $gl -Pattern 'Command ?Line:|LoadMap:|SunsetCityGame' -ErrorAction SilentlyContinue | Select-Object -First 20)) { & $add ('  ' + $h.Line) }
        $hits = @(Select-String -LiteralPath $gl -Pattern 'Sunset City' -SimpleMatch -ErrorAction SilentlyContinue | Select-Object -First 120)
        foreach ($h in $hits) { & $add ('  ' + $h.Line) }
        if ($hits.Count -ge 120) {
            # the rooms are built well into the game: their lines, if the first 120 did not reach them
            $after = $hits[-1].LineNumber
            $rooms = @(Select-String -LiteralPath $gl -Pattern 'Sunset City interiors: ' -SimpleMatch -ErrorAction SilentlyContinue | Where-Object { $_.LineNumber -gt $after } | Select-Object -First 80)
            if ($rooms.Count -gt 0) { & $add '  (and the rooms built later:)' }
            foreach ($h in $rooms) { & $add ('  ' + $h.Line) }
            $hits += $rooms
        }
        if ($hits.Count -eq 0) {
            $missing.Add('The last game did not run Sunset City''s part at all (its log has no "Sunset City" lines): the plugin was not loaded, or the game was not started on City Sample''s city. Its log''s first lines are below.')
            foreach ($l in @(Get-Content -LiteralPath $gl -TotalCount 40 -ErrorAction SilentlyContinue)) { & $add ('  | ' + $l) }
        } else {
            $ran = @($hits | Where-Object { $_.Line -match 'Sunset City: version (\S.*)$' } | Select-Object -First 1)
            if ($built -and $ran.Count -gt 0) {
                $was = ($ran[0].Line -replace '^.*Sunset City: version ', '').Trim()
                if ($was -ne $built) { & $add ('  (that game was version ' + $was + '; the one built now is ' + $built + ')') }
            } elseif ($ran.Count -eq 0) { & $add ('  (that game was from before versions were shown: older than ' + $(if ($built) { $built } else { 'this one' }) + ')') }
        }
        $fails = @(Select-String -LiteralPath $gl -Pattern 'Failed to (load|find) .*(/Game/(Characters|Weapons|Animations|Animation|SunsetCity|Audio|Effects)|SunsetCity)' -ErrorAction SilentlyContinue | Select-Object -First 25)
        foreach ($h in $fails) { & $add ('  ' + $h.Line) }
        $bad = @($hits | Where-Object { $_.Line -match 'could not be loaded|wrong kind|not there|left out|no room out of sight|is not one of City Sample|plain walls instead|painted plain instead|gave up waiting|drawable NO' })
        if ($bad.Count -gt 0) { $missing.Add('The last game could not load or use everything it wanted (' + $bad.Count + ' lines about it below, under "The last game").') }
    } else {
        & $add '--- The last game: no log of it (not played yet since the logs were cleared)'
    }

    if ($script:SetupNotes.Count -gt 0) {
        & $add ''
        & $add '--- Notes from setting up'
        foreach ($n in $script:SetupNotes) { & $add ('  ' + $n) }
    }

    $text = $t.ToString()
    if ($missing.Count -gt 0) {
        $text = 'Sunset City: what is missing' + [Environment]::NewLine + (($missing | ForEach-Object { '  - ' + $_ }) -join [Environment]::NewLine) + [Environment]::NewLine + [Environment]::NewLine + $text
    }
    Set-Content -LiteralPath (Join-Path $ScHome 'checkup.txt') -Value $text -Encoding UTF8
    if ($missing.Count -gt 0) {
        if (-not $OutFile) { $OutFile = Get-ReportPath }
        Set-Content -LiteralPath $OutFile -Value $text -Encoding UTF8
        try { Set-Clipboard -Value $text } catch { }
        Title 'Checkup: something is missing'
        foreach ($m in $missing) { Say ('  - ' + $m) Yellow }
        Say ('The details are in "' + $OutFile + '" (and on the clipboard): paste it into the chat with Claude to have it fixed.') Yellow
    } else {
        Say 'Checkup: the gun models, the animations and the rooms are all there.' Green
    }
    return $missing.ToArray()
}

function New-Shortcut([string]$Name, [string]$Target, [string]$Arguments, [string]$Icon) {
    try {
        $sh = New-Object -ComObject WScript.Shell
        $lnk = $sh.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Desktop')) ($Name + '.lnk')))
        $lnk.TargetPath = $Target
        $lnk.Arguments = $Arguments
        $lnk.WorkingDirectory = Split-Path -Parent $Target
        if ($Icon) { $lnk.IconLocation = $Icon }
        $lnk.Save()
    } catch { Say ('(The desktop icon could not be made: ' + $_.Exception.Message + ')') Yellow }
}

# ------------------------------------------------------------------ all of it

function Invoke-Main {
    $ScHome = Get-DefaultHome
    $State = Read-State $ScHome
    # (a report on the desktop is always from this run: the last one is moved into Sunset City's folder, so an old one is never sent again)
    $old = Get-ReportPath
    if (Test-Path -LiteralPath $old) { try { Move-Item -LiteralPath $old -Destination (Join-Path $ScHome 'last report.txt') -Force -ErrorAction Stop } catch { } }
    $step = 'starting'
    $log = ''
    $info = [ordered]@{}
    try {
        Title 'Sunset City on Unreal Engine 5 (City Sample)'
        $script:Ref = Resolve-Ref $Ref

        $step = 'Visual Studio Build Tools'
        $vs = Find-VCTools
        if (-not $vs) { Install-BuildTools $ScHome; $vs = Find-VCTools }
        if (-not $vs) { throw 'The C++ compiler is still not there after installing Visual Studio Build Tools.' }
        $info['Visual Studio'] = $vs

        $step = 'City Sample'
        # (an engine's folder, or its UnrealEditor.exe, dragged onto Sunset City: that engine is used from then on)
        $er = Resolve-EngineRoot $Project
        if ($er) { $State['Engine'] = $er; Save-State $ScHome $State; Say ('Unreal Engine chosen: ' + $er) Green; $Project = '' }
        # (Lyra's .uproject dragged onto Sunset City: that is where Lyra is, not City Sample)
        if ($Project -and (Test-Path -LiteralPath $Project -PathType Leaf) -and (Test-Lyra $Project)) { $script:LyraHint = $Project; Say ('Lyra Starter Game: ' + $Project) Green; $Project = '' }
        # (one the player names, by dragging its .uproject onto Sunset City, is used from then on; otherwise the newest City Sample on the PC)
        $named = ''
        foreach ($n in @($Project, $env:SC_PROJECT)) { $u = Resolve-UProject $n; if (-not $named -and $u -and (Test-CitySample $u)) { $named = $u } }
        if ($named) { $State['Chosen'] = $named }
        $extra = @($named)
        if (-not $named -and $State.ContainsKey('Chosen')) { $extra = @([string]$State['Chosen']) }
        $up = Get-CitySample $ScHome $extra ([string]$State['Project'])
        $dir = Split-Path -Parent $up
        $info['City Sample'] = $up
        $State['Project'] = $up
        Save-State $ScHome $State
        Say ('City Sample: ' + $dir) Green
        foreach ($o in @($script:OtherCitySamples)) {
            $ov = Get-ProjectEngine $o
            if (-not $ov) { $ov = '?' }
            $info['Another City Sample (not used)'] = $o + ' (Unreal ' + $ov + ')'
            Say ('(There is another City Sample, for Unreal ' + $ov + ', in ' + (Split-Path -Parent $o) + ': not used, this one is newer. To use that one instead, drag its .uproject file onto Sunset City.)')
        }

        $step = 'Unreal Engine'
        $want = ''
        try { $want = [string](Get-Content -Raw -LiteralPath $up | ConvertFrom-Json).EngineAssociation } catch { }
        $chosenEngine = ''
        if ($State.ContainsKey('Engine')) { $chosenEngine = [string]$State['Engine'] }
        $eng = Get-Engine $ScHome $want $chosenEngine
        $info['Engine'] = $eng.Root + ' (' + $eng.Version + ')'
        $info['City Sample made for'] = $want
        $info['Engines found'] = (@($script:EnginesFound | ForEach-Object { [string]$_.Version + ' in ' + $_.Root }) -join '; ')
        $isChosen = $chosenEngine -and $eng.Root -eq $chosenEngine.TrimEnd('\', '/')
        if ($isChosen) { Say ('Unreal Engine ' + $eng.Version + ': ' + $eng.Root + ' (the one you chose)') Green }
        else { Say ('Unreal Engine ' + $eng.Version + ': ' + $eng.Root) Green }
        $others = @($script:EnginesFound | Where-Object { $_.Root -ne $eng.Root } | ForEach-Object { [string]$_.Version + ' in ' + $_.Root })
        if ($others.Count -gt 0) { Say ('(Also on this PC, not used: Unreal ' + ($others -join '; ') + '.)') }
        if ($want -and $want -match '^\d+\.\d+$' -and ('{0}.{1}' -f $eng.Version.Major, $eng.Version.Minor) -ne $want) {
            if ($isChosen) {
                Say ('(City Sample was made for Unreal ' + $want + '. To go back to that, drag its folder, like C:\Program Files\Epic Games\UE_' + $want + ', onto Sunset City.)') Yellow
            } else {
                Say ('(City Sample was made for Unreal ' + $want + ', which was not found: using ' + $eng.Version + '. If ' + $want + ' is installed somewhere else, drag its folder (the one called UE_' + $want + ') onto Sunset City (SunsetCity.bat) and it is used from then on; if it is not installed, install ' + $want + ' in the launcher.)') Yellow
            }
        }

        $step = 'the plugin'
        $dl = Join-Path $ScHome 'plugin'
        if (Test-Path -LiteralPath $dl) { Remove-Item -LiteralPath $dl -Recurse -Force }
        $files = Get-PluginFiles $dl
        $hash = Get-FolderHash $dl $files
        $pdir = Install-Plugin $dl $files $dir
        $info['Plugin'] = $pdir
        if (Add-PluginToProject $up) { Say 'The plugin is switched on in the project.' }
        if (Add-PluginToProject $up 'PythonScriptPlugin') { Say 'The engine''s Python scripting is switched on in the project (for importing your own moves).' }
        $changed = @(Set-ProjectRendering $dir)
        if ($changed.Count -gt 0) {
            # (the screen's own size is no renderer setting: nothing is compiled again for it)
            $again = @($changed | Where-Object { $_ -like 'r.*' })
            Say ('Settings switched on in the project: ' + ($changed -join ', ') + '.') Green
            if ($again.Count -gt 0) { Say 'Because of that, the first start compiles the engine''s shaders again: it can take an hour or more with the window looking stuck.' Yellow }
        }

        $step = 'building'
        $target = Get-EditorTarget $dir
        if (-not $target) { throw ('City Sample''s Source folder has no editor target (*Editor.Target.cs) in ' + $dir) }
        $dll = Join-Path $pdir ('Binaries\Win64\UnrealEditor-' + $PluginName + '.dll')
        $fp = Get-StringHash ($hash + '|' + $eng.Root + '|' + $eng.Version + '|' + $up + '|py')
        if ($Rebuild -or $State['Built'] -ne $fp -or -not (Test-Path -LiteralPath $dll)) {
            Title ('Building ' + $target + ' with the plugin (the first time takes 10 to 40 minutes)')
            $log = Join-Path $ScHome 'build.log'
            $code = Invoke-Build $eng.Root $target $up $log
            if ($code -ne 0 -and (Test-BuildOutOfMemory $log)) {
                # (not a mistake in the code: Windows ran out of memory with many compiling at once. Again, two at a time; what built is kept.)
                Copy-Item -LiteralPath $log -Destination (Join-Path $ScHome 'build-out-of-memory.log') -Force
                if (Set-GentleBuild $dir) { Say 'Windows ran out of memory with many files compiling at once (its paging file is too small). Building the rest again, two at a time...' Yellow }
                else { Say 'Windows ran out of memory with many files compiling at once (its paging file is too small). Building the rest again...' Yellow }
                $code = Invoke-Build $eng.Root $target $up $log
                if ($code -ne 0 -and (Test-BuildOutOfMemory $log)) {
                    throw ('Windows ran out of memory for the compiler, even building two files at a time (Windows error 1455: the paging file is too small). Close other programs (browsers, games, launchers), make sure drive C: has 20 GB or more free, and let Windows size the paging file itself: Start, type "advanced system settings", Performance Settings, Advanced, Virtual memory, Change, tick "Automatically manage paging file size for all drives", OK, and restart the PC. Then double-click Sunset City again.')
                }
            }
            if ($code -ne 0) { throw ('The build stopped with code ' + $code + '.') }
            if (-not (Test-Path -LiteralPath $dll)) { throw ('The build finished but the plugin was not built (no ' + $dll + ').') }
            $State['Built'] = $fp
            $State['BuiltVersion'] = ([string]$script:Ref).Substring(0, [Math]::Min(7, ([string]$script:Ref).Length)) + ' of ' + (Get-Date).ToString('d MMM yyyy HH:mm', [Globalization.CultureInfo]::InvariantCulture)
            Save-State $ScHome $State
            Say 'Built.' Green
        } else { Say 'Already built from these files.' Green }
        # (the game shows this, and the checkup compares it with what the last game said: so an old build is easy to see)
        if ($State['BuiltVersion']) {
            New-Item -ItemType Directory -Force -Path (Join-Path $dir 'Saved') | Out-Null
            Set-Content -LiteralPath (Join-Path $dir 'Saved\SunsetCityVersion.txt') -Value ([string]$State['BuiltVersion']) -Encoding ASCII
            Say ('Sunset City version ' + $State['BuiltVersion'] + '.') Green
        }

        $step = 'gun models from Lyra'
        try { Install-LyraAssets $up $State $ScHome } catch { End-Status; $script:SetupNotes.Add('Lyra: ' + $_.Exception.Message); Say ('(Gun models and animations from Lyra could not be copied: ' + $_.Exception.Message + ' The game carries on with simple shapes.)') Yellow }

        $step = 'your own moves'
        try { Install-MyMoves $up $eng.Root $State $ScHome } catch { End-Status; $script:SetupNotes.Add('Your own moves: ' + $_.Exception.Message); Say ('(Your own moves could not be imported: ' + $_.Exception.Message + ' Details in ' + (Join-Path $ScHome 'moves.log') + '. The game carries on without them.)') Yellow }

        $step = 'the interiors'
        try { Install-Interiors $up $eng.Root $pdir $State $ScHome } catch { End-Status; $script:SetupNotes.Add('The interiors: ' + $_.Exception.Message); Say ('(The interiors could not be set up: ' + $_.Exception.Message + ' Details in ' + (Join-Path $ScHome 'interiors.log') + '. The game carries on without them: E at a shop front opens the shop.)') Yellow }
        $step = 'the paints'
        try { Install-Paints $up $eng.Root $pdir $State $ScHome } catch { End-Status; $script:SetupNotes.Add('The paints: ' + $_.Exception.Message); Say ('(The water and the view through open doors could not be made: ' + $_.Exception.Message + ' Plain ones stand in for them.)') Yellow }

        $step = 'the checkup'
        try { $null = Write-Checkup $up $ScHome } catch { End-Status; Say ('(The checkup could not be written: ' + $_.Exception.Message + ')') Yellow }

        $step = 'the desktop icon'
        $bat = Join-Path $ScHome 'SunsetCity.bat'
        if ($Launcher -and (Test-Path -LiteralPath $Launcher)) { $bat = $Launcher }
        $editor = Join-Path $eng.Root 'Engine\Binaries\Win64\UnrealEditor.exe'
        if (Test-Path -LiteralPath $bat) { New-Shortcut 'Sunset City' $bat '' ($editor + ',0') }

        if ($NoPlay -or $Unattended) { Say 'Set up. (Not starting the game.)' Green; return 0 }
        $step = 'starting the game'
        $pdir = Split-Path -Parent $up
        $map = Find-CityMap $pdir 'Small_City_LVL'
        if ($Big -or -not $map) { $big2 = Find-CityMap $pdir 'Big_City_LVL'; if ($big2) { $map = $big2 } }
        Title 'Starting Sunset City'
        Say 'The first time, the engine prepares City Sample''s shaders and data before the city appears: that can take a long time.'
        Say 'Keys: WASD and the mouse, C gets in and out of cars, 1-5 weapons, left mouse shoots, right mouse aims, G grenade, T hostage, E at a building goes in (or holds it up, with a gun), H the keys, M settings.'
        # The first few starts the engine prepares City Sample's shaders (it can be an hour) and a full-screen game window stays black all that
        # time, which looks like a crash: so until the city has been seen, it opens in a window with the engine's log beside it, showing progress.
        $mode = ' -fullscreen'
        $size = Get-ScreenSize
        if ($size) { $mode += ' -ResX=' + $size[0] + ' -ResY=' + $size[1] }
        # (the game writes SunsetCitySeen.txt once the city has been seen; Seen is the project it was seen in, so a new City Sample starts in a window too)
        if (Test-Path -LiteralPath (Join-Path (Split-Path -Parent $up) 'Saved\SunsetCitySeen.txt')) { $State['Seen'] = $up; Save-State $ScHome $State }
        if ($State['Seen'] -ne $up) {
            $mode = ' -windowed -ResX=1600 -ResY=900 -log'
            Say 'This time it opens in a window, with the engine''s log next to it: the log shows the shaders being prepared ("Compiling shaders", a count going down).' Yellow
            Say 'The window can stay black or grey for a long time while that happens. That is normal: leave it until the city appears.' Yellow
            Say 'When the city has appeared once, double-click Sunset City again: from then on it starts full screen.' Yellow
        }
        Start-Process -FilePath $editor -ArgumentList ('"' + $up + '" ' + $map + ' -game' + $mode + ' -dx12')
        return 0
    } catch {
        End-Status
        $msg = $_.Exception.Message
        Write-Host ''
        Say ('Sunset City stopped at: ' + $step) Red
        Say $msg Red
        $f = Write-Report $step $msg $log $info
        Say ('What is needed to fix it is in "' + $f + '" on the desktop (and on the clipboard): paste it into the chat with Claude.') Yellow
        Say 'Once it is fixed, double-click Sunset City again: it carries on from here.'
        return 1
    }
}

if ($env:SC_NO_MAIN -ne '1') { exit ([int](Invoke-Main | Select-Object -Last 1)) }
