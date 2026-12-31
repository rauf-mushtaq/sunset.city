# Sunset City on a PC, for whoever is WORKING on it (never needed to play): fetch and build it, run the real game out of sight and photograph it,
# run a Python script in the editor, and say how it is going. Everything it writes goes in the "out" folder next to this file.
#
#   dev.ps1 info                                   what this PC has (graphics card, memory, disk, Unreal, build tools)
#   dev.ps1 pull   -Ref <branch or commit>         a new copy of this file from the repository
#   dev.ps1 update -Ref <branch or commit>         fetch, build and import, without starting the game (the usual SunsetCity.ps1 with -NoPlay)
#   dev.ps1 build                                  only the C++ build, of the plugin as it is in the project
#   dev.ps1 run    -Tour <file> [-Map <name>]      the game, off screen, doing what the file lists (SunsetCityTour.cpp); its pictures in out\shots
#                  [-Live]                         and then what out\live.txt says, each time that file changes, until it says quit (or 25 minutes without)
#                  [-Real]                         started the way the desktop icon starts it: full screen on this PC's own screen (give -Width and -Height)
#   dev.ps1 go     -Ref <commit> -Tour <file>      update, then run: one step from a change to its pictures (stops there if the build fails)
#   dev.ps1 python -Script <file>                  a Python script in the editor without a window
#   dev.ps1 batch  -List <file>                    several of these one after another, one to a line: "tour <file>", "live <file>", "python <file>", "pythongpu <file>",
#                                                  "build" (what follows  --  on a line is added to the game's or the editor's own command); a second tour's log is run-game2.log...;
#                                                  "update" (as above, of -Ref), "people [GB]" (the people workshop, started again until everybody in people.txt is made
#                                                  or no more than so many GB are free), "links" (those people into the game's project, as hard links: no room taken twice)
#   dev.ps1 get    -List <file>                    downloads (lines of: folder-or-file<TAB>https address[<TAB>md5]) into out\get, or -To <folder>
#   dev.ps1 status [-Lines n] [-Wait seconds]      what is running and the end of its log (-Wait: until it ends, or that long)
#   dev.ps1 stop                                   stops what this file started, nothing else
#   dev.ps1 editor [-Project <file>] [-Port n]     an editor out of sight that answers questions from this PC only (the engine's own Unreal MCP)
#   dev.ps1 ask    -List <file> [-Port n]          asks it: lines of  name<TAB>toolset<TAB>tool<TAB>{its arguments as JSON} ; answers in out\ask\<name>.json
#                  (toolset "-" for the server's own tools: list_toolsets, describe_toolsets, describe_tools)
#
# One job at a time, or one in each -Slot <name> (an editor kept open beside the game, say); each runs on its own (hidden) so that whoever asked
# can come back for the result. Plain ASCII, for Windows PowerShell 5.1.
param(
    [Parameter(Position = 0)][string]$Do = 'status',
    [string]$Ref = 'main',
    [string]$Tour = '',
    [string]$Map = 'Small_City_LVL',
    [string]$Script = '',
    [string]$List = '',
    [string]$To = '',
    [string]$More = '',
    [int]$Width = 1920,
    [int]$Height = 1080,
    [int]$Minutes = 60,
    [int]$Lines = 30,
    [int]$Wait = 0,
    [string]$Project = '',
    [int]$Port = 8017,
    [int]$Secs = 120,
    [string]$Slot = '',
    [switch]$Sound,
    [switch]$Live,
    [switch]$Real,
    [switch]$Gpu
)
$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Out = Join-Path $Here 'out'
$ScHome = Join-Path $env:SystemDrive 'SunsetCity'
$Raw = 'https://raw.githubusercontent.com/rauf-mushtaq/sunset.city/'
$JobFile = Join-Path $Out $(if ($Slot) { 'job-' + ($Slot -replace '[^A-Za-z0-9]', '') + '.json' } else { 'job.json' })
New-Item -ItemType Directory -Force -Path $Out | Out-Null

function Read-Json([string]$Path) { try { return (Get-Content -Raw -LiteralPath $Path -ErrorAction Stop | ConvertFrom-Json) } catch { return $null } }
$State = Read-Json (Join-Path $ScHome 'state.json')

function Get-Project {
    if ($State -and $State.Project -and (Test-Path -LiteralPath $State.Project)) { return [string]$State.Project }
    $p = @(Get-ChildItem -LiteralPath (Split-Path -Parent $Here) -Recurse -Depth 2 -Filter 'CitySample.uproject' -ErrorAction SilentlyContinue | Select-Object -First 1)
    if ($p.Count) { return $p[0].FullName }
    throw 'No City Sample project found.'
}

function Get-EngineRoot {
    # The engine the project was made for (its EngineAssociation), where Epic's launcher puts it.
    $want = [string](Read-Json (Get-Project)).EngineAssociation
    foreach ($r in @((Join-Path $env:ProgramFiles ('Epic Games\UE_' + $want)))) { if (Test-Path -LiteralPath (Join-Path $r 'Engine\Binaries\Win64\UnrealEditor.exe')) { return $r } }
    $m = 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\' + $want
    try { return [string](Get-ItemProperty -Path $m -ErrorAction Stop).InstalledDirectory } catch { }
    throw ('Unreal Engine ' + $want + ' was not found.')
}

function Get-Job {
    $j = Read-Json $JobFile
    if (-not $j) { return $null }
    $p = Get-Process -Id $j.id -ErrorAction SilentlyContinue
    $alive = $false
    if ($p) { try { $alive = ($p.StartTime.ToFileTimeUtc() -eq [int64]$j.began) } catch { } }
    $j | Add-Member -NotePropertyName running -NotePropertyValue $alive -Force
    return $j
}

# Starts a job: a small .cmd written out in full (so that anyone can read what ran), hidden, its output in out\<name>.log.
function Start-Job2([string]$Name, [string[]]$Body, [string]$Log = '') {
    $old = Get-Job
    if ($old -and $old.running) { throw ('"' + $old.name + '" is still running (dev.ps1 status, or dev.ps1 stop).') }
    # (each slot has files of its own: a job that is still running reads its .cmd line by line, and must not find another one's there)
    $mine = $Name + $(if ($Slot) { '-' + ($Slot -replace '[^A-Za-z0-9]', '') } else { '' })
    $cmd = Join-Path $Out ($mine + '.cmd')
    $own = Join-Path $Out ($mine + '.log')
    if (Test-Path -LiteralPath $own) { Move-Item -LiteralPath $own -Destination ($own + '.before') -Force }
    Set-Content -LiteralPath $cmd -Encoding ASCII -Value (@('@echo off') + $Body + @('echo [job ended with code %errorlevel% at %time%]'))
    $line = '/d /s /c ""' + $cmd + '" > "' + $own + '" 2>&1"'
    $p = Start-Process -FilePath $env:ComSpec -ArgumentList $line -WindowStyle Hidden -PassThru
    $began = [int64]0
    try { $began = $p.StartTime.ToFileTimeUtc() } catch { }
    if (-not $Log) { $Log = $own }
    Set-Content -LiteralPath $JobFile -Encoding ASCII -Value (@{ name = $Name; id = $p.Id; began = [string]$began; log = $Log; own = $own; at = (Get-Date -Format 'HH:mm:ss'); minutes = $Minutes } | ConvertTo-Json)
    'Started "' + $Name + '". Its log: ' + $Log
}

function Stop-Tree([int]$Id) {
    foreach ($c in @(Get-CimInstance Win32_Process -Filter ('ParentProcessId=' + $Id) -ErrorAction SilentlyContinue)) { Stop-Tree $c.ProcessId }
    Stop-Process -Id $Id -Force -ErrorAction SilentlyContinue
}

function Show-Status {
    $j = Get-Job
    if (-not $j) { 'Nothing has been started yet.'; return }
    $t0 = Get-Date
    while ($Wait -gt 0 -and $j.running -and ((Get-Date) - $t0).TotalSeconds -lt $Wait) { Start-Sleep -Seconds 2; $j = Get-Job }
    $began = [DateTime]::FromFileTimeUtc([int64]$j.began).ToLocalTime()
    $mins = [math]::Round(((Get-Date) - $began).TotalMinutes, 1)
    if ($j.running -and $mins -gt [double]$j.minutes) { Stop-Tree $j.id; 'It took longer than ' + $j.minutes + ' minutes, so it was stopped.' }
    '"' + $j.name + '" started ' + $j.at + ' (' + $mins + ' min ago): ' + $(if ($j.running) { 'RUNNING' } else { 'ended' })
    foreach ($l in @($j.log, $j.own) | Select-Object -Unique) {
        if (Test-Path -LiteralPath $l) { '--- ' + $l; Get-Content -LiteralPath $l -Tail $Lines -ErrorAction SilentlyContinue | ForEach-Object { if ($_.Length -gt 400) { $_.Substring(0, 400) + ' ...' } else { $_ } } }
    }
    try { '--- free on C: ' + [math]::Round((Get-PSDrive C).Free / 1GB, 1) + ' GB' } catch { }
}

function Get-MapPath([string]$Name) {
    if ($Name.StartsWith('/')) { return $Name }
    $content = Join-Path (Split-Path -Parent (Get-Project)) 'Content'
    $f = @(Get-ChildItem -LiteralPath $content -Recurse -Filter ($Name + '.umap') -ErrorAction SilentlyContinue | Select-Object -First 1)
    if (-not $f.Count) { throw ('no map called ' + $Name) }
    return '/Game' + $f[0].FullName.Substring($content.Length).Replace('\', '/').Replace('.umap', '')
}

function Get-UpdateLines {
    $ps1 = Join-Path $ScHome 'SunsetCity.ps1'
    return @(
        ('set "SC_REF=' + $Ref + '"'), 'set "SC_UNATTENDED=1"', ('set "SC_HOME=' + $ScHome + '"'),
        ('curl.exe -sSfL --retry 2 -o "' + $ps1 + '" "' + $Raw + $Ref + '/unreal/tools/SunsetCity.ps1" || exit /b 1'),
        ('powershell.exe -NoProfile -ExecutionPolicy Bypass -File "' + $ps1 + '" -NoPlay ' + $More))
}

function Get-RunLine([string]$Log) {
    $up = Get-Project
    $exe = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
    $shots = Join-Path $Out 'shots'
    New-Item -ItemType Directory -Force -Path $shots | Out-Null
    $how = ' -game -RenderOffscreen -ForceRes -ResX=' + $Width + ' -ResY=' + $Height + ' -dx12 -unattended -nosplash -NoLoadingScreen'
    if ($Real) { $how = ' -game -fullscreen -ResX=' + $Width + ' -ResY=' + $Height + ' -dx12' }
    $a = '"' + $up + '" ' + (Get-MapPath $Map) + $how + ' -abslog="' + $Log + '"'
    if ($Tour) { $a += ' -SunsetTour="' + (Resolve-Path -LiteralPath $Tour).Path + '" -SunsetShots="' + $shots + '"' }
    if ($Live) {
        $lf = Join-Path $Out 'live.txt'
        Set-Content -LiteralPath $lf -Encoding ASCII -Value '# lines for the game to do now (SunsetCityTour.cpp)'
        $a += ' -SunsetLive="' + $lf + '"'
        if (-not $Tour) { $a += ' -SunsetShots="' + $shots + '"' }
    }
    if (-not $Sound) { $a += ' -nosound' }
    return ('start "" /wait "' + $exe + '" ' + $a + ' ' + $More)
}

function Get-PythonLine([string]$File, [bool]$WithGpu, [string]$Log, [string]$Extra) {
    $exe = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $a = '"' + (Get-Project) + '" -run=pythonscript -script="' + (Resolve-Path -LiteralPath $File).Path.Replace('\', '/') + '" -unattended -nop4 -nosplash -abslog="' + $Log + '"'
    if (-not $WithGpu) { $a += ' -nullrhi' } else { $a += ' -AllowCommandletRendering' }
    return ('"' + $exe + '" ' + $a + ' ' + $Extra)
}

function Get-BuildLine([string]$Extra) {
    return ('call "' + (Join-Path (Get-EngineRoot) 'Engine\Build\BatchFiles\Build.bat') + '" CitySampleEditor Win64 Development -Project="' + (Get-Project) + '" -WaitMutex -NoHotReloadFromIDE ' + $Extra)
}

# One message to the editor's own assistant connection (Unreal MCP, on this PC only). Gives the web answer.
function Send-Mcp([hashtable]$Body, [string]$Session = '') {
    $h = @{ 'Accept' = 'application/json, text/event-stream' }
    if ($Session) { $h['Mcp-Session-Id'] = $Session; $h['Mcp-Protocol-Version'] = '2025-06-18' }
    $bytes = [Text.Encoding]::UTF8.GetBytes(($Body | ConvertTo-Json -Depth 20 -Compress))
    return Invoke-WebRequest -UseBasicParsing -Uri ('http://127.0.0.1:' + $Port + '/mcp') -Method Post -Headers $h -ContentType 'application/json' -Body $bytes -TimeoutSec $Secs
}

# The answer in a web answer: plain JSON, or the last "data:" line of an event stream.
function Read-Mcp($Web) {
    $t = $(if ($Web.Content -is [byte[]]) { [Text.Encoding]::UTF8.GetString($Web.Content) } else { [string]$Web.Content })
    try { $ms = New-Object IO.MemoryStream; $Web.RawContentStream.Position = 0; $Web.RawContentStream.CopyTo($ms); $t = [Text.Encoding]::UTF8.GetString($ms.ToArray()) } catch { }
    $d = @($t -split "`n" | Where-Object { $_ -match '^data:' } | ForEach-Object { $_.Substring(5).Trim() } | Where-Object { $_ -match '"(result|error)"' })
    if ($d.Count) { return $d[$d.Count - 1] }
    return $t
}

switch ($Do) {
    'editor' {
        $exe = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
        $up = $(if ($Project) { (Resolve-Path -LiteralPath $Project).Path } else { Get-Project })
        $log = Join-Path $Out ('run-editor' + $Slot + '.log')
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
        Start-Job2 ('editor' + $Slot) @(('start "" /wait "' + $exe + '" "' + $up + '" -RenderOffscreen -nosplash -nosound -nop4 -ModelContextProtocolStartServer -ModelContextProtocolPort=' + $Port + ' -abslog="' + $log + '" ' + $More)) $log
    }
    'ask' {
        $dir = Join-Path $Out 'ask'
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
        $first = Send-Mcp @{ jsonrpc = '2.0'; id = 1; method = 'initialize'; params = @{ protocolVersion = '2025-06-18'; capabilities = @{}; clientInfo = @{ name = 'sunset-dev'; version = '1' } } }
        $session = [string]$first.Headers['Mcp-Session-Id']
        try { Send-Mcp @{ jsonrpc = '2.0'; method = 'notifications/initialized' } $session | Out-Null } catch { }
        $n = 1
        foreach ($l in [IO.File]::ReadAllLines((Resolve-Path -LiteralPath $List).Path)) {
            if (-not $l -or $l.StartsWith('#')) { continue }
            $p = $l.Split("`t", 4)
            if ($p.Count -lt 3 -or $p[0] -notmatch '^[A-Za-z0-9_-]+$') { 'A strange line: ' + $l; continue }
            $n++
            $with = $(if ($p.Count -gt 3 -and $p[3].Trim()) { $p[3] | ConvertFrom-Json } else { @{} })
            $call = $(if ($p[1] -eq '-') { @{ name = $p[2]; arguments = $with } } else { @{ name = 'call_tool'; arguments = @{ toolset_name = $p[1]; tool_name = $p[2]; arguments = $with } } })
            $text = ''
            try {
                $raw = Read-Mcp (Send-Mcp @{ jsonrpc = '2.0'; id = $n; method = 'tools/call'; params = $call } $session)
                $text = $raw
                try { $j = $raw | ConvertFrom-Json; $c = @($j.result.content | Where-Object { $_.type -eq 'text' } | ForEach-Object { $_.text }); if ($c.Count) { $text = $c -join "`n" } } catch { }
            } catch { $text = 'FAILED: ' + $_.Exception.Message }
            [IO.File]::WriteAllText((Join-Path $dir ($p[0] + '.json')), $text, (New-Object Text.UTF8Encoding($false)))
            '--- ' + $p[0] + ' (' + $text.Length + ' characters)'
            $(if ($text.Length -gt $Lines * 100) { $text.Substring(0, $Lines * 100) + ' ...' } else { $text })
        }
    }
    'info' {
        try { & nvidia-smi --query-gpu=name,memory.total,memory.used,driver_version --format=csv } catch { 'no nvidia-smi' }
        try { (Get-CimInstance Win32_Processor | ForEach-Object { $_.Name + ', ' + $_.NumberOfCores + ' cores, ' + $_.NumberOfLogicalProcessors + ' threads' }) } catch { }
        try { $o = Get-CimInstance Win32_OperatingSystem; 'memory ' + [math]::Round($o.TotalVisibleMemorySize / 1MB, 1) + ' GB, free ' + [math]::Round($o.FreePhysicalMemory / 1MB, 1) + ' GB; ' + $o.Caption + ' ' + $o.Version } catch { }
        try { Get-CimInstance Win32_LogicalDisk | ForEach-Object { $_.DeviceID + ' free ' + [math]::Round($_.FreeSpace / 1GB, 1) + ' of ' + [math]::Round($_.Size / 1GB, 1) + ' GB' } } catch { }
        try { 'project ' + (Get-Project) + ', engine ' + (Get-EngineRoot) } catch { $_.Exception.Message }
        try { $w = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'; & $w -all -products '*' -format text -property installationVersion; & $w -all -products '*' -format text -property displayName; & $w -all -products '*' -format text -property installationPath } catch { 'no vswhere' }
        try { 'Epic items:'; Get-ChildItem (Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\Data\Manifests') -Filter *.item -ErrorAction Stop | ForEach-Object { $j = Read-Json $_.FullName; '  ' + $j.DisplayName + ' | ' + $j.AppName + ' | ' + $j.InstallLocation } } catch { }
        try { 'Vault:'; Get-ChildItem (Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\VaultCache') -ErrorAction Stop | ForEach-Object { '  ' + $_.Name } } catch { }
        try { 'In C:\UnrealProjects:'; Get-ChildItem 'C:\UnrealProjects' -ErrorAction Stop | ForEach-Object { '  ' + $_.Name } } catch { '  (gone)' }
    }
    'pull' {
        $f = $MyInvocation.MyCommand.Path
        Invoke-WebRequest -UseBasicParsing -Uri ($Raw + $Ref + '/unreal/tools/dev.ps1') -OutFile (Join-Path $Out 'dev.new')
        Move-Item -LiteralPath (Join-Path $Out 'dev.new') -Destination (Join-Path $Here 'dev.ps1') -Force
        'dev.ps1 is now the one from ' + $Ref
    }
    'update' { Start-Job2 'update' (Get-UpdateLines) }
    'go' {
        $log = Join-Path $Out 'run-game.log'
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
        $run = Get-RunLine $log
        Start-Job2 'go' (@(Get-UpdateLines) + @('if errorlevel 1 (echo [the update failed: not starting the game] & exit /b 1)', 'echo [starting the game at %time%]', $run))
    }
    'build' { Start-Job2 'build' @((Get-BuildLine $More)) }
    'batch' {
        $body = @()
        $games = 0; $scripts = 0
        foreach ($l in [IO.File]::ReadAllLines((Resolve-Path -LiteralPath $List).Path)) {
            if (-not $l.Trim() -or $l.StartsWith('#')) { continue }
            $q = $l -split ' -- ', 2
            $p = $q[0].Trim().Split(' ', 2)
            $More = $(if ($q.Count -gt 1) { $q[1].Trim() } else { '' })
            $File = $(if ($p.Count -gt 1) { $p[1].Trim().Trim('"') } else { '' })
            $body += ('echo [' + ($p[0] + ' ' + $File).Replace('&', '^&') + ' at %time%]')
            switch ($p[0]) {
                { $_ -in 'tour', 'live' } {
                    $games++
                    $log = Join-Path $Out ('run-game' + $(if ($games -gt 1) { [string]$games } else { '' }) + '.log')
                    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
                    $Tour = $File
                    $Live = ($p[0] -eq 'live')
                    $body += (Get-RunLine $log)
                }
                { $_ -in 'python', 'pythongpu' } {
                    $scripts++
                    $body += (Get-PythonLine $File ($p[0] -eq 'pythongpu') (Join-Path $Out ('python-editor' + $(if ($scripts -gt 1) { [string]$scripts } else { '' }) + '.log')) $More)
                }
                'build' { $body += (Get-BuildLine $More); $body += 'if errorlevel 1 (echo [the build failed: the rest is left out] & exit /b 1)' }
                'update' { $body += (Get-UpdateLines); $body += 'if errorlevel 1 (echo [the update failed: the rest is left out] & exit /b 1)' }
                'people' {
                    # (three people an editor: it does not let go of what it needed for them)
                    $log = Join-Path $Out 'run-editorpeople.log'
                    $told = Join-Path $Out 'people.txt'
                    $exe = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
                    $shop = Join-Path (Split-Path -Parent $Here) 'Packs\Packs.uproject'
                    $body += @(('del /q "' + $told + '" 2>nul'), 'set "SC_MOST=3"', 'set "SC_GOES_ON=1"', ('set "SC_ROOM=' + $(if ($File -match '^[0-9]+$') { $File } else { '18' }) + '"'),
                        'for /L %%i in (1,1,14) do (', ('del /q "' + $log + '" 2>nul'),
                        ('start "" /wait "' + $exe + '" "' + $shop + '" -RenderOffscreen -nosplash -nosound -nop4 -unattended -abslog="' + $log + '" -ExecutePythonScript="' + (Join-Path $Here 'make_people.py').Replace('\', '/') + '"'),
                        ('findstr /R /C:" END$" "' + $told + '" >nul && goto people_made'), ')', ':people_made')
                }
                'links' {
                    # (git.exe is in Git\cmd, or in Git\mingw64\bin when this was started from Git's own Bash)
                    $git = Split-Path -Parent (Get-Command git).Source
                    while ($git -and -not (Test-Path -LiteralPath (Join-Path $git 'usr\bin\cp.exe'))) { $git = Split-Path -Parent $git }
                    if (-not $git) { throw 'cp.exe of Git for Windows was not found' }
                    $cp = Join-Path $git 'usr\bin\cp.exe'
                    $from = Join-Path (Split-Path -Parent $Here) 'Packs\Content\MetaHumans'
                    $into = Join-Path (Split-Path -Parent (Get-Project)) 'Content\MetaHumans'
                    $body += @(('if not exist "' + $into + '" mkdir "' + $into + '"'), ('"' + $cp + '" -alf "' + $from.Replace('\', '/') + '/." "' + $into.Replace('\', '/') + '/"'), 'echo [people linked into the game, code %errorlevel%]')
                }
                default { throw ('a strange line in the list: ' + $l) }
            }
        }
        Start-Job2 'batch' $body
    }
    'run' {
        $log = Join-Path $Out 'run-game.log'
        Start-Job2 'run' @((Get-RunLine $log)) $log
    }
    'python' {
        $log = Join-Path $Out 'python-editor.log'
        Start-Job2 'python' @((Get-PythonLine $Script ([bool]$Gpu) $log $More)) $log
    }
    'get' {
        $dest = $(if ($To) { $To } else { Join-Path $Out 'get' })
        New-Item -ItemType Directory -Force -Path $dest | Out-Null
        $body = @()
        foreach ($l in [IO.File]::ReadAllLines((Resolve-Path -LiteralPath $List).Path)) {
            if (-not $l -or $l.StartsWith('#')) { continue }
            $p = $l.Split("`t")
            if ($p.Count -lt 2 -or -not $p[1].StartsWith('https://')) { throw ('a strange line in the list: ' + $l) }
            if ($p[0] -match '\.\.' -or $p[0] -match '^[\\/]' -or $p[0] -match ':') { throw ('a strange name in the list: ' + $p[0]) }
            $f = Join-Path $dest ($p[0] -replace '/', '\')
            $d = Split-Path -Parent $f
            $body += ('if not exist "' + $d + '" mkdir "' + $d + '"')
            $body += ('if not exist "' + $f + '" (curl.exe -sSfL --retry 3 -o "' + $f + '.part" "' + $p[1].Replace('%', '%%') + '" && move /y "' + $f + '.part" "' + $f + '" >nul && echo got ' + $p[0] + ' || echo FAILED ' + $p[0] + ')')
        }
        Start-Job2 'get' $body
    }
    'status' { Show-Status }
    'stop' {
        $j = Get-Job
        if ($j -and $j.running) { Stop-Tree $j.id; 'Stopped "' + $j.name + '".' } else { 'Nothing is running.' }
    }
    default { 'info, pull, update, build, run, go, batch, python, get, editor, ask, status or stop' }
}
