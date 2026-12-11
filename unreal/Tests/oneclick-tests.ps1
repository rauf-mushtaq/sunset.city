# Tests of the one-click script's own steps, on a made-up City Sample folder (no Unreal, no Visual Studio, nothing downloaded):
# finding City Sample, switching ray tracing on in its settings, switching the plugin on in the .uproject, fetching and putting the
# plugin's files in place, finding the editor target, and the interiors' list of files. Run on Windows (CI: .github/workflows/windows-oneclick.yml):
#   powershell -NoProfile -ExecutionPolicy Bypass -File unreal\Tests\oneclick-tests.ps1
$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$env:SC_NO_MAIN = '1'
$env:SC_UNATTENDED = '1'
$env:SC_SOURCE_DIR = $RepoRoot
. (Join-Path $RepoRoot 'unreal\tools\SunsetCity.ps1')

$script:failed = 0
function Check([string]$What, [bool]$Ok, [string]$Detail = '') {
    if ($Ok) { Write-Host ('  ok   ' + $What) } else { Write-Host ('  FAIL ' + $What + '  -> ' + $Detail) -ForegroundColor Red; $script:failed++ }
}

$tmp = Join-Path ([IO.Path]::GetTempPath()) ('sc-oneclick-' + [Guid]::NewGuid().ToString('N'))
$cs = Join-Path $tmp 'Unreal Projects\CitySample'
New-Item -ItemType Directory -Force -Path (Join-Path $cs 'Content\Map'), (Join-Path $cs 'Config'), (Join-Path $cs 'Source') | Out-Null
Set-Content -LiteralPath (Join-Path $cs 'Content\Map\Small_City_LVL.umap') -Value 'x'
foreach ($tg in 'CitySampleCookedEditor', 'CitySample', 'CitySampleClient', 'CitySampleEditor', 'CitySampleServer') { Set-Content -LiteralPath (Join-Path $cs ('Source\' + $tg + '.Target.cs')) -Value '// target' }          # (all of City Sample's targets: CookedEditor sorts first)
$up = Join-Path $cs 'CitySample.uproject'
Set-Content -LiteralPath $up -Value '{ "FileVersion": 3, "EngineAssociation": "5.6", "Modules": [ { "Name": "CitySample", "Type": "Runtime" } ], "Plugins": [ { "Name": "ChaosVehiclesPlugin", "Enabled": true } ] }'
$ini = Join-Path $cs 'Config\DefaultEngine.ini'
Set-Content -LiteralPath $ini -Value @('[/Script/EngineSettings.GameMapsSettings]', 'GameDefaultMap=/Game/Map/Small_City_LVL', '', '[/Script/Engine.RendererSettings]', 'r.RayTracing=False', 'r.Shadow.Virtual.Enable=1', '; r.ReflectionMethod=0', '', '[/Script/Other]', 'Keep=1')
$other = Join-Path $tmp 'Unreal Projects\SomethingElse'
New-Item -ItemType Directory -Force -Path $other | Out-Null
Set-Content -LiteralPath (Join-Path $other 'SomethingElse.uproject') -Value '{}'

try {
    Write-Host 'finding City Sample'
    Check 'a project with City Sample''s small city is City Sample' (Test-CitySample $up)
    Check 'another project is not' (-not (Test-CitySample (Join-Path $other 'SomethingElse.uproject')))
    Check 'found from its folder' ((Find-CitySample @('', $cs)) -eq $up) (Find-CitySample @('', $cs))
    Check 'found from its .uproject' ((Find-CitySample @($up)) -eq $up)
    Check 'the editor target is CitySampleEditor (not CitySampleCookedEditor)' ((Get-EditorTarget $cs) -eq 'CitySampleEditor') (Get-EditorTarget $cs)

    Write-Host 'the project''s settings'
    $c1 = @(Set-ProjectRendering $cs)
    $text = [IO.File]::ReadAllLines($ini)
    Check 'ray tracing and the rest are switched on' ($c1 -contains 'r.RayTracing' -and $c1 -contains 'r.Lumen.HardwareRayTracing' -and $c1 -notcontains 'r.Shadow.Virtual.Enable') ($c1 -join ',')
    Check 'r.RayTracing is set once, to True' (@($text | Where-Object { $_ -match '^r\.RayTracing=' }).Count -eq 1 -and ($text -contains 'r.RayTracing=True')) ($text -join ' | ')
    Check 'the new keys are inside the renderer section, the other sections are kept' (([Array]::IndexOf($text, 'r.Lumen.HardwareRayTracing=True') -lt [Array]::IndexOf($text, '[/Script/Other]')) -and ($text -contains 'Keep=1') -and ($text -contains 'GameDefaultMap=/Game/Map/Small_City_LVL')) ($text -join ' | ')
    Check 'a commented-out key is left as it is' ($text -contains '; r.ReflectionMethod=0')
    $c2 = @(Set-ProjectRendering $cs)
    Check 'a second run changes nothing' ($c2.Count -eq 0) ($c2 -join ',')
    $fresh = Join-Path $tmp 'fresh.ini'
    Check 'a file without the section gets it' ((Set-IniValue $fresh 'S' 'a' '1') -and ([IO.File]::ReadAllText($fresh) -match '\[S\]\s+a=1'))

    Write-Host 'the .uproject'
    Check 'the plugin is added' (Add-PluginToProject $up)
    $j = Get-Content -Raw -LiteralPath $up | ConvertFrom-Json
    Check 'it is enabled, and the other plugin and the engine version are kept' ((@($j.Plugins | Where-Object { $_.Name -eq 'SunsetCityGame' -and $_.Enabled }).Count -eq 1) -and (@($j.Plugins | Where-Object { $_.Name -eq 'ChaosVehiclesPlugin' }).Count -eq 1) -and $j.EngineAssociation -eq '5.6')
    Check 'a copy of the original is kept' (Test-Path -LiteralPath ($up + '.before-sunset-city'))
    Check 'adding it again changes nothing' (-not (Add-PluginToProject $up))

    Write-Host 'the plugin''s files'
    $dl = Join-Path $tmp 'dl'
    $files = @(Get-PluginFiles $dl)
    $onDisk = @(Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'unreal\Plugins\SunsetCityGame') -Recurse -File | Where-Object { $_.Name -ne 'files.txt' } | ForEach-Object { $_.FullName.Substring((Join-Path $RepoRoot 'unreal\Plugins\SunsetCityGame').Length + 1) -replace '\\', '/' } | Sort-Object)
    Check 'files.txt lists every file of the plugin, and nothing else' ((@($files | Sort-Object) -join ',') -eq ($onDisk -join ',')) ('list: ' + ($files -join ',') + '   folder: ' + ($onDisk -join ','))
    $h1 = Get-FolderHash $dl $files
    Check 'their fingerprint is the same twice' ($h1 -eq (Get-FolderHash $dl $files))
    $pdir = Install-Plugin $dl $files $cs
    Check 'they are put in City Sample''s Plugins folder' ((Test-Path -LiteralPath (Join-Path $pdir 'SunsetCityGame.uplugin')) -and (Test-Path -LiteralPath (Join-Path $pdir 'Source\SunsetCityGame\Private\SunsetCityDirector.cpp')))
    New-Item -ItemType Directory -Force -Path (Join-Path $pdir 'Binaries\Win64') | Out-Null
    Set-Content -LiteralPath (Join-Path $pdir 'Source\SunsetCityGame\Private\Old.cpp') -Value '// gone'
    Set-Content -LiteralPath (Join-Path $pdir 'Binaries\Win64\kept.txt') -Value 'x'
    $pdir = Install-Plugin $dl $files $cs
    Check 'putting them in again removes old source files and keeps what was built' ((-not (Test-Path -LiteralPath (Join-Path $pdir 'Source\SunsetCityGame\Private\Old.cpp'))) -and (Test-Path -LiteralPath (Join-Path $pdir 'Binaries\Win64\kept.txt')))
    $u = Get-Content -Raw -LiteralPath (Join-Path $pdir 'SunsetCityGame.uplugin') | ConvertFrom-Json
    Check 'the plugin descriptor reads, with the game module' ($u.Modules[0].Name -eq 'SunsetCityGame')

    Write-Host 'the interiors'' list of files'
    $fake = Join-Path $tmp 'fakeplugin'
    New-Item -ItemType Directory -Force -Path (Join-Path $fake 'Interiors') | Out-Null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\interiors.json') -Value '{}'
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\sunset_interiors.py') -Value '# x'
    $real = @([IO.File]::ReadAllLines((Join-Path $RepoRoot 'unreal\Plugins\SunsetCityGame\Interiors\downloads.txt')) | Where-Object { $_ -and -not $_.StartsWith('#') })
    Check 'the plugin''s list has hundreds of files, every one from Poly Haven, with its size and checksum' ($real.Count -gt 200 -and @($real | Where-Object { $p = $_.Split("`t"); $p.Count -ne 4 -or -not $p[1].StartsWith('https://dl.polyhaven.org/') -or [int64]$p[2] -le 0 -or $p[3] -notmatch '^[0-9a-f]{32}$' -or $p[0] -match '\.\.' }).Count -eq 0) ([string]$real.Count)
    $st0 = @{}
    $home0 = Join-Path $tmp 'home0'
    New-Item -ItemType Directory -Force -Path $home0 | Out-Null
    $bad = $null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value ("# x`nmodels/a/a.gltf`thttps://example.com/a.gltf`t10`t" + ('0' * 32))
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'a file from anywhere but Poly Haven is refused, before anything is downloaded' ($bad -match 'not from Poly Haven' -and -not (Test-Path -LiteralPath (Join-Path $home0 'Interiors\cache\models'))) ([string]$bad)
    $bad = $null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value ("models/../../x.gltf`thttps://dl.polyhaven.org/a.gltf`t10`t" + ('0' * 32))
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'so is a name that leaves the folder' ($bad -match 'strange name') ([string]$bad)
    $st0['Interiors'] = 'x'
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value '# nothing'
    $bad = $null
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'an empty list is an error, not a silent nothing' ($bad -match 'empty') ([string]$bad)

    if ($env:OS -eq 'Windows_NT') {
        Write-Host 'all of it, with a made-up engine whose build only writes the plugin''s DLL (Windows only)'
        $eng = Join-Path $tmp 'UE_5.6'
        New-Item -ItemType Directory -Force -Path (Join-Path $eng 'Engine\Build\BatchFiles'), (Join-Path $eng 'Engine\Binaries\Win64') | Out-Null
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\Build.version') -Value '{ "MajorVersion": 5, "MinorVersion": 6, "PatchVersion": 1 }'
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Binaries\Win64\UnrealEditor.exe') -Value 'x'
        $marker = Join-Path $tmp 'builds.txt'
        $dllDir = Join-Path $cs 'Plugins\SunsetCityGame\Binaries\Win64'
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\BatchFiles\Build.bat') -Value @('@echo off', ('echo %* >> "' + $marker + '"'), ('mkdir "' + $dllDir + '" 2>nul'), ('echo x > "' + $dllDir + '\UnrealEditor-SunsetCityGame.dll"'), 'echo Building... done', 'exit /b 0')
        $script:FakeEngine = [pscustomobject]@{ Root = $eng; Version = [version]'5.6.1' }
        function Find-VCTools { return 'C:\made-up\BuildTools' }
        function Find-Engines { return @($script:FakeEngine) }
        $script:InteriorsRuns = 0
        function Install-Interiors { $script:InteriorsRuns++ }          # (the real one downloads 240 MB and runs the editor)
        $env:SC_HOME = Join-Path $tmp 'home'
        $Project = $cs
        $rc = Invoke-Main | Select-Object -Last 1
        $built = @(Get-Content -LiteralPath $marker -ErrorAction SilentlyContinue)
        Check 'it sets everything up and builds once' ($rc -eq 0 -and $built.Count -eq 1 -and $built[0] -match 'CitySampleEditor Win64 Development' -and $built[0] -match 'CitySample\.uproject') ('rc ' + $rc + ', builds: ' + ($built -join ' | '))
        $st = Get-Content -Raw -LiteralPath (Join-Path $env:SC_HOME 'state.json') | ConvertFrom-Json
        Check 'it remembers where City Sample is and what it built' ($st.Project -eq $up -and $st.Built)
        Check 'it sets up the interiors' ($script:InteriorsRuns -eq 1) ([string]$script:InteriorsRuns)
        $rc = Invoke-Main | Select-Object -Last 1
        Check 'the next time, nothing changed: no build' ($rc -eq 0 -and @(Get-Content -LiteralPath $marker).Count -eq 1)
        Remove-Item -LiteralPath (Join-Path $dllDir 'UnrealEditor-SunsetCityGame.dll')
        $rc = Invoke-Main | Select-Object -Last 1
        Check 'with the DLL gone, it builds again' ($rc -eq 0 -and @(Get-Content -LiteralPath $marker).Count -eq 2)
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\BatchFiles\Build.bat') -Value @('@echo off', 'echo error C2065: something went wrong', 'exit /b 6')
        $Rebuild = $true
        $desk = [Environment]::GetFolderPath('Desktop')
        $report = Join-Path $desk 'Sunset City - send this to Claude.txt'
        $hadReport = Test-Path -LiteralPath $report
        $rc = Invoke-Main | Select-Object -Last 1
        $txt = ''
        if (Test-Path -LiteralPath $report) { $txt = Get-Content -Raw -LiteralPath $report }
        Check 'a failed build stops with a report on the desktop that has the error in it' ($rc -eq 1 -and $txt -match 'stopped at: building' -and $txt -match 'C2065') ('rc ' + $rc)
        if (-not $hadReport) { Remove-Item -LiteralPath $report -ErrorAction SilentlyContinue }
    }
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
if ($script:failed -gt 0) { Write-Host ([string]$script:failed + ' FAILED') -ForegroundColor Red; exit 1 }
Write-Host 'all passed' -ForegroundColor Green
exit 0
