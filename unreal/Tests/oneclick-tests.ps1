# Tests of the one-click script's own steps, on a made-up City Sample folder (no Unreal, no Visual Studio, nothing downloaded):
# finding City Sample, switching ray tracing on in its settings, switching the plugin on in the .uproject, fetching and putting the
# plugin's files in place, finding the editor target, the interiors' list of files, picking Lyra's assets by their kind, and the checkup.
# Run on Windows (CI: .github/workflows/windows-oneclick.yml):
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

# A made-up .uasset: the package tag, then a name table (each name: its length, the name, a zero, its two hashes).
function New-FakeAsset([string]$Path, [string[]]$Names) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Path) | Out-Null
    $ms = New-Object IO.MemoryStream
    $bw = New-Object IO.BinaryWriter($ms)
    $bw.Write([uint32]2653586369)
    $bw.Write((New-Object byte[] 60))
    foreach ($n in $Names) { $b = [Text.Encoding]::ASCII.GetBytes($n); $bw.Write([int32]($b.Length + 1)); $bw.Write($b); $bw.Write([byte]0); $bw.Write([uint32]305419896) }
    $bw.Flush()
    [IO.File]::WriteAllBytes($Path, $ms.ToArray())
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
    $cs2 = Join-Path $tmp 'Unreal Projects\CitySampleNew'
    New-Item -ItemType Directory -Force -Path (Join-Path $cs2 'Content\Map') | Out-Null
    Set-Content -LiteralPath (Join-Path $cs2 'Content\Map\Small_City_LVL.umap') -Value 'x'
    $up2 = Join-Path $cs2 'CitySample.uproject'
    Set-Content -LiteralPath $up2 -Value '{ "FileVersion": 3, "EngineAssociation": "5.9" }'
    $order = @(Sort-CitySamples @($up, $up2))
    Check 'of two City Samples, the one for the newer Unreal comes first' ($order.Count -eq 2 -and $order[0] -eq $up2) ($order -join ' | ')
    $order = @(Sort-CitySamples @($up2, $up))
    Check 'whichever order they are found in' ($order.Count -eq 2 -and $order[0] -eq $up2) ($order -join ' | ')
    Check 'one the player named is used, even with a newer one there' ((Find-CitySample @($up) $up2) -eq $up) (Find-CitySample @($up) $up2)
    Check 'the one used last time is still found when it is in no usual place' ((Find-CitySample @('') $up2) -eq $up2) (Find-CitySample @('') $up2)
    Remove-Item -LiteralPath $cs2 -Recurse -Force
    Check 'the editor target is CitySampleEditor (not CitySampleCookedEditor)' ((Get-EditorTarget $cs) -eq 'CitySampleEditor') (Get-EditorTarget $cs)

    Write-Host 'finding Unreal Engine'
    $epic = Join-Path $tmp 'Epic Games'
    function New-FakeEngine([string]$Name, [string]$Version, [string]$Tool) {
        $r = Join-Path $epic $Name
        New-Item -ItemType Directory -Force -Path (Join-Path $r 'Engine\Binaries\Win64'), (Join-Path $r 'Engine\Build\BatchFiles') | Out-Null
        Set-Content -LiteralPath (Join-Path $r 'Engine\Binaries\Win64\UnrealEditor.exe') -Value 'x'
        if ($Version) { $p = $Version.Split('.'); Set-Content -LiteralPath (Join-Path $r 'Engine\Build\Build.version') -Value ('{ "MajorVersion": ' + $p[0] + ', "MinorVersion": ' + $p[1] + ', "PatchVersion": ' + $p[2] + ' }') }
        if ($Tool) { Set-Content -LiteralPath (Join-Path $r ('Engine\Build\BatchFiles\' + $Tool)) -Value '@echo off' }
        return $r
    }
    $e56 = New-FakeEngine 'UE_5.6' '5.6.1' 'Build.bat'
    $e59 = New-FakeEngine 'UE_5.9' '5.9.0' 'Build.bat'
    $e58 = New-FakeEngine 'UE_5.8' '' 'RunUBT.bat'          # (no Build.version, and only RunUBT.bat)
    $half = New-FakeEngine 'UE_5.7' '5.7.0' ''          # (half installed: nothing to build with)
    $all = @(Find-Engines @($e56))
    $names = @($all | ForEach-Object { Split-Path -Leaf $_.Root })
    Check 'an engine next to one that is known of is found too (one the launcher''s list does not have)' ($names -contains 'UE_5.9') ($names -join ', ')
    Check 'the newest first; one without Build.version goes by its folder''s name; one with nothing to build with is left out' (($names -join ',') -eq 'UE_5.9,UE_5.8,UE_5.6') ($names -join ', ')
    Check 'its version is read' ([string]$all[0].Version -eq '5.9.0' -and [string]$all[1].Version -eq '5.8.0') (($all | ForEach-Object { [string]$_.Version }) -join ', ')
    Check 'the build goes through Build.bat, else RunUBT.bat' ((Get-EngineBuildTool $e59) -like '*Build.bat' -and (Get-EngineBuildTool $e58) -like '*RunUBT.bat' -and -not (Get-EngineBuildTool $half))
    $realFind = ${function:Find-Engines}
    $script:AllEngines = $all
    ${function:Find-Engines} = { param([string[]]$Extra) return @($script:AllEngines) }          # (only the made-up ones: not any on this machine)
    Check 'the one City Sample was made for is used (5.9)' ((Get-Engine $tmp '5.9').Root -eq $e59) ((Get-Engine $tmp '5.9').Root)
    Check 'the one City Sample was made for is used, even when it is not the newest (5.6)' ((Get-Engine $tmp '5.6').Root -eq $e56) ((Get-Engine $tmp '5.6').Root)
    Check 'one the player chose is used whatever City Sample was made for' ((Get-Engine $tmp '5.9' ($e56 + '\')).Root -eq $e56) ((Get-Engine $tmp '5.9' $e56).Root)
    Check 'one chosen that is not there any more: back to the one City Sample was made for' ((Get-Engine $tmp '5.9' (Join-Path $epic 'UE_5.4')).Root -eq $e59)
    Check 'a version not on the PC: the newest' ((Get-Engine $tmp '5.10').Root -eq $e59)
    ${function:Find-Engines} = $realFind
    Check 'an engine is known from its folder, its Engine folder, or its UnrealEditor.exe' ((Resolve-EngineRoot $e59) -eq $e59 -and (Resolve-EngineRoot (Join-Path $e59 'Engine')) -eq $e59 -and (Resolve-EngineRoot (Join-Path $e59 'Engine\Binaries\Win64\UnrealEditor.exe')) -eq $e59) (Resolve-EngineRoot (Join-Path $e59 'Engine\Binaries\Win64\UnrealEditor.exe'))
    Check 'City Sample''s folder or its .uproject is not an engine' (-not (Resolve-EngineRoot $cs) -and -not (Resolve-EngineRoot $up) -and -not (Resolve-EngineRoot ''))
    Remove-Item -LiteralPath $epic -Recurse -Force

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
    Set-Content -LiteralPath (Join-Path $pdir 'Moves\Old_Move.txt') -Value '# gone'
    $pdir = Install-Plugin $dl $files $cs
    Check 'putting them in again removes old source files and keeps what was built' ((-not (Test-Path -LiteralPath (Join-Path $pdir 'Source\SunsetCityGame\Private\Old.cpp'))) -and (Test-Path -LiteralPath (Join-Path $pdir 'Binaries\Win64\kept.txt')))
    Check 'the moves made from videos go in, and a move taken out of the plugin goes' ((Test-Path -LiteralPath (Join-Path $pdir 'Moves\PistolAim.txt')) -and -not (Test-Path -LiteralPath (Join-Path $pdir 'Moves\Old_Move.txt')))
    $u = Get-Content -Raw -LiteralPath (Join-Path $pdir 'SunsetCityGame.uplugin') | ConvertFrom-Json
    Check 'the plugin descriptor reads, with the game module' ($u.Modules[0].Name -eq 'SunsetCityGame')

    Write-Host 'the interiors'' list of files'
    $fake = Join-Path $tmp 'fakeplugin'
    New-Item -ItemType Directory -Force -Path (Join-Path $fake 'Interiors') | Out-Null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\interiors.json') -Value '{}'
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\sunset_interiors.py') -Value '# x'
    $real = @([IO.File]::ReadAllLines((Join-Path $RepoRoot 'unreal\Plugins\SunsetCityGame\Interiors\downloads.txt')) | Where-Object { $_ -and -not $_.StartsWith('#') })
    $ours = '^https://(dl\.polyhaven\.org/|raw\.githubusercontent\.com/rauf-mushtaq/sunset\.city/[0-9a-f]{40}/)'
    Check 'the plugin''s list has hundreds of files, every one from Poly Haven or the game''s own, with its size and checksum' ($real.Count -gt 200 -and @($real | Where-Object { $p = $_.Split("`t"); $p.Count -ne 4 -or $p[1] -notmatch $ours -or [int64]$p[2] -le 0 -or $p[3] -notmatch '^[0-9a-f]{32}$' -or $p[0] -match '\.\.' }).Count -eq 0) ([string]$real.Count)
    $st0 = @{}
    $home0 = Join-Path $tmp 'home0'
    New-Item -ItemType Directory -Force -Path $home0 | Out-Null
    $bad = $null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value ("# x`nmodels/a/a.gltf`thttps://example.com/a.gltf`t10`t" + ('0' * 32))
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'a file from anywhere else is refused, before anything is downloaded' ($bad -match 'not from Poly Haven' -and -not (Test-Path -LiteralPath (Join-Path $home0 'Interiors\cache\models'))) ([string]$bad)
    foreach ($other in @('https://raw.githubusercontent.com/someone/else/' + ('a' * 40) + '/a.glb'), @('https://raw.githubusercontent.com/rauf-mushtaq/sunset.city/main/a.glb')) {
        $bad = $null
        Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value ("models/a/a.glb`t" + $other + "`t10`t" + ('0' * 32))
        try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
        Check ('so is one from ' + ($other -replace '^https://raw\.githubusercontent\.com/', '') + ' (not the game''s own, or not one fixed point of it)') ($bad -match 'not from Poly Haven') ([string]$bad)
    }
    $bad = $null
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value ("models/../../x.gltf`thttps://dl.polyhaven.org/a.gltf`t10`t" + ('0' * 32))
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'so is a name that leaves the folder' ($bad -match 'strange name') ([string]$bad)
    $st0['Interiors'] = 'x'
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value '# nothing'
    $bad = $null
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st0 $home0 } catch { $bad = $_.Exception.Message }
    Check 'an empty list is an error, not a silent nothing' ($bad -match 'empty') ([string]$bad)

    Write-Host 'Lyra''s assets, picked by their kind'
    $ly = Join-Path $tmp 'Unreal Projects\MyShooter'
    $lc = Join-Path $ly 'Content'
    New-Item -ItemType Directory -Force -Path (Join-Path $lc 'Characters\Heroes\Mannequin'), (Join-Path $lc 'Weapons') | Out-Null
    Set-Content -LiteralPath (Join-Path $ly 'MyShooter.uproject') -Value '{}'
    Check 'a Lyra project made under another name is still Lyra (by its folders)' (Test-Lyra (Join-Path $ly 'MyShooter.uproject'))
    Check 'City Sample is not' (-not (Test-Lyra $up))
    Check 'it is found next to City Sample''s folder' ((Find-Lyra $up) -eq (Join-Path $ly 'MyShooter.uproject')) ([string](Find-Lyra $up))
    $far = Join-Path $tmp 'Somewhere\Else\Deep\LyraStarterGame'
    New-Item -ItemType Directory -Force -Path (Join-Path $far 'Content\Characters') | Out-Null
    Set-Content -LiteralPath (Join-Path $far 'LyraStarterGame.uproject') -Value '{}'
    Check 'one dragged onto Sunset City (or found before) comes first' ((Find-Lyra $up @('', (Join-Path $far 'LyraStarterGame.uproject'))) -eq (Join-Path $far 'LyraStarterGame.uproject'))
    $deep = @(Find-UProjectsDeep @((Join-Path $tmp 'Somewhere')) 5)
    Check 'the deep search finds a project a few folders down' ($deep -contains (Join-Path $far 'LyraStarterGame.uproject')) ($deep -join ', ')
    $verDir = Join-Path $tmp 'Versions'
    New-Item -ItemType Directory -Force -Path $verDir | Out-Null
    Set-Content -LiteralPath (Join-Path $verDir 'New.uproject') -Value '{ "EngineAssociation": "5.7" }'
    Set-Content -LiteralPath (Join-Path $verDir 'Source.uproject') -Value '{ "EngineAssociation": "{4E1F3B5A-0000-0000-0000-000000000000}" }'
    Check 'the Unreal version a project was made for is read from it; a source build''s id, or none, is blank' (((Get-ProjectEngine (Join-Path $verDir 'New.uproject')) -eq '5.7') -and ((Get-ProjectEngine (Join-Path $verDir 'Source.uproject')) -eq '') -and ((Get-ProjectEngine (Join-Path $ly 'MyShooter.uproject')) -eq '') -and ((Get-ProjectEngine $up) -eq '5.6'))
    $oldLad = $env:LOCALAPPDATA
    try {
        $env:LOCALAPPDATA = Join-Path $tmp 'lad'
        $es = Join-Path $env:LOCALAPPDATA 'UnrealEngine\5.6\Saved\Config\WindowsEditor'
        New-Item -ItemType Directory -Force -Path $es | Out-Null
        Set-Content -LiteralPath (Join-Path $es 'EditorSettings.ini') -Value @('[/Script/UnrealEd.EditorSettings]', 'RecentlyOpenedProjectFiles=(ProjectName="D:/My Games/Lyra Game/LyraStarterGame.uproject",LastOpenTime=2026.12.11-10.00.00)')
        $known = @(Get-KnownProjects)
        Check 'a project Unreal has opened is known (from its EditorSettings.ini)' ($known.Count -eq 1 -and $known[0] -eq 'D:\My Games\Lyra Game\LyraStarterGame.uproject') ($known -join ', ')
    } finally { $env:LOCALAPPDATA = $oldLad }
    New-FakeAsset (Join-Path $lc 'Weapons\Pistol\B_Pistol.uasset') @('/Script/Engine', 'Blueprint', 'BlueprintGeneratedClass', 'SkeletalMesh', '/Game/Weapons/Pistol/Pistol_Mesh')
    New-FakeAsset (Join-Path $lc 'Weapons\Pistol\T_Pistol.uasset') @('/Script/Engine', 'Texture2D')
    New-FakeAsset (Join-Path $lc 'Weapons\Pistol\Pistol_Mesh.uasset') @('/Script/Engine', 'SkeletalMesh', 'SkeletalMeshLODInfo', 'PhysicsAsset', 'Skeleton', '/Game/Weapons/Pistol/M_Pistol_Body')
    New-FakeAsset (Join-Path $lc 'Weapons\Pistol\M_Pistol_Body.uasset') @('/Script/Engine', 'Material', '/Game/Weapons/Pistol/T_Pistol')
    New-FakeAsset (Join-Path $lc 'Animations\AM_MM_Pistol_Fire.uasset') @('/Script/Engine', 'AnimMontage', 'SlotAnimationTrack', 'AnimSequence', '/Game/Animations/MM_Pistol_Fire')
    New-FakeAsset (Join-Path $lc 'Animations\MM_Pistol_Fire.uasset') @('/Script/Engine', 'AnimSequence', 'Skeleton')
    New-FakeAsset (Join-Path $lc 'Animations\MM_Pistol_Idle_BS.uasset') @('/Script/Engine', 'BlendSpace', 'AnimSequence')
    New-FakeAsset (Join-Path $lc 'Animations\MM_Pistol_Idle_Hipfire_Long.uasset') @('/Script/Engine', 'AnimSequence', 'Skeleton')
    Check 'a blueprint is not a mesh, a mesh is' ((Get-AssetKindScore (Join-Path $lc 'Weapons\Pistol\B_Pistol.uasset') 'mesh') -eq 0 -and (Get-AssetKindScore (Join-Path $lc 'Weapons\Pistol\Pistol_Mesh.uasset') 'mesh') -eq 2)
    Check 'a montage is a montage, a blend space is not an animation' ((Get-AssetKindScore (Join-Path $lc 'Animations\AM_MM_Pistol_Fire.uasset') 'montage') -eq 2 -and (Get-AssetKindScore (Join-Path $lc 'Animations\MM_Pistol_Idle_BS.uasset') 'sequence') -eq 0)
    $cc = Join-Path $tmp 'citycontent'
    $found = Copy-LyraAssets $lc $cc
    Check 'the pistol is its mesh, not the shorter-named blueprint' ($found['GunPistol'] -eq '/Game/Weapons/Pistol/Pistol_Mesh.Pistol_Mesh') ([string]$found['GunPistol'])
    Check 'the fire montage is found, and the idle is the animation, not the blend space' ($found['FirePistol'] -eq '/Game/Animations/AM_MM_Pistol_Fire.AM_MM_Pistol_Fire' -and $found['HoldPistol'] -eq '/Game/Animations/MM_Pistol_Idle_Hipfire_Long.MM_Pistol_Idle_Hipfire_Long') ([string]$found['FirePistol'] + ' ' + [string]$found['HoldPistol'])
    Check 'what they use is copied too (the material and its texture, the montage''s animation)' ((Test-Path -LiteralPath (Join-Path $cc 'Weapons\Pistol\M_Pistol_Body.uasset')) -and (Test-Path -LiteralPath (Join-Path $cc 'Weapons\Pistol\T_Pistol.uasset')) -and (Test-Path -LiteralPath (Join-Path $cc 'Animations\MM_Pistol_Fire.uasset')))
    Check 'and the blueprint is not' (-not (Test-Path -LiteralPath (Join-Path $cc 'Weapons\Pistol\B_Pistol.uasset')))

    Write-Host 'the interiors are not tried again after the editor failed with the same files'
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\downloads.txt') -Value "models/a/a.gltf`thttps://dl.polyhaven.org/a.gltf`t10`t781e5e245d69b566979b86e28d23f2c7"
    $st1 = @{ InteriorsFailed = (Get-InteriorsFingerprint $up (Join-Path $tmp 'noengine') $fake) }
    $home1 = Join-Path $tmp 'home1'
    New-Item -ItemType Directory -Force -Path $home1 | Out-Null
    $bad = $null
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st1 $home1 } catch { $bad = $_.Exception.Message }
    Check 'nothing is downloaded and nothing is run' ($null -eq $bad -and -not (Test-Path -LiteralPath (Join-Path $home1 'Interiors\cache'))) ([string]$bad)
    Set-Content -LiteralPath (Join-Path $fake 'Interiors\sunset_interiors.py') -Value '# fixed'
    New-Item -ItemType Directory -Force -Path (Join-Path $home1 'Interiors\cache\models\a') | Out-Null
    [IO.File]::WriteAllText((Join-Path $home1 'Interiors\cache\models\a\a.gltf'), '0123456789')          # (already downloaded: nothing is fetched)
    try { Install-Interiors $up (Join-Path $tmp 'noengine') $fake $st1 $home1 } catch { $bad = $_.Exception.Message }
    Check 'once the files change (a fix), it is tried again (up to the editor, which is not here)' ($bad -match 'the engine has no') ([string]$bad)

    Write-Host 'the checkup'
    $saved = Join-Path $cs 'Saved'
    New-Item -ItemType Directory -Force -Path (Join-Path $saved 'Logs'), (Join-Path $cs 'Content\Weapons\Pistol') | Out-Null
    Set-Content -LiteralPath (Join-Path $cs 'Content\Weapons\Pistol\Pistol_Mesh.uasset') -Value 'x'
    Set-Content -LiteralPath (Join-Path $saved 'SunsetCityLyra.txt') -Value @('# list', 'GunPistol=/Game/Weapons/Pistol/Pistol_Mesh.Pistol_Mesh', 'FirePistol=/Game/Animations/AM_Gone.AM_Gone')
    Set-Content -LiteralPath (Join-Path $home1 'interiors.log') -Value @('LogPython: Sunset City interiors: axes x', 'LogPython: Error: Traceback (most recent call last):', 'LogPython: Error:   File "sunset_interiors.py", line 845, in run_in_unreal', 'LogPython: Error: AttributeError: something is not there')
    $game = Join-Path $saved 'Logs\CitySample.log'
    Set-Content -LiteralPath $game -Value @('Log file open', 'LogInit: Command Line:  Small_City_LVL -game -windowed -dx12', 'LogTemp: Sunset City: Lyra GunPistol = /Game/Weapons/Pistol/Pistol_Mesh.Pistol_Mesh (could not be loaded)', 'LogTemp: Sunset City: no D:/x/Saved/SunsetCityInteriors.txt, so no interiors')
    $cmdlet = Join-Path $saved 'Logs\CitySample-backup-1.log'
    Set-Content -LiteralPath $cmdlet -Value @('Log file open', 'LogInit: Command Line: -run=pythonscript -script=x.py', 'LogTemp: Sunset City interiors: should not be read')
    (Get-Item -LiteralPath $game).LastWriteTimeUtc = (Get-Date).ToUniversalTime().AddMinutes(-10)
    Check 'the last game''s log is the one started with -game, not the editor''s newer one' ((Find-GameLog $cs) -eq $game) ([string](Find-GameLog $cs))
    $out = Join-Path $tmp 'send.txt'
    $miss = @(Write-Checkup $up $home1 $out)
    $txt = $(if (Test-Path -LiteralPath $out) { Get-Content -Raw -LiteralPath $out } else { '' })
    Check 'it finds what is missing: a Lyra file, the rooms, what the game could not load' ($miss.Count -eq 3 -and ($miss -join ' ') -match 'AM_|FirePistol' -and ($miss -join ' ') -match 'rooms' -and ($miss -join ' ') -match '1 lines about it') ($miss -join ' | ')
    Check 'and writes it out to send, with Python''s error and the game''s lines' ($txt -match 'FirePistol = .*NOT in City Sample' -and $txt -match 'AttributeError' -and $txt -match 'could not be loaded' -and $txt -notmatch 'should not be read') $txt
    Check 'it keeps a copy in Sunset City''s folder' (Test-Path -LiteralPath (Join-Path $home1 'checkup.txt'))
    New-Item -ItemType Directory -Force -Path (Join-Path $cs 'Content\Animations') | Out-Null
    Set-Content -LiteralPath (Join-Path $cs 'Content\Animations\AM_Gone.uasset') -Value 'x'
    Set-Content -LiteralPath (Join-Path $saved 'SunsetCityInteriors.txt') -Value @('# made', '#axes x', 'SCM_a_X=/Game/a', '#made 1 of 1')
    Set-Content -LiteralPath $game -Value @('LogInit: Command Line:  Small_City_LVL -game', 'LogTemp: Sunset City: version abc1234 of 11 Dec 2026 10:00', 'LogTemp: Sunset City: Lyra: 2 listed, 2 loaded')
    Set-Content -LiteralPath (Join-Path $saved 'SunsetCityVersion.txt') -Value 'abc1234 of 11 Dec 2026 10:00'
    Remove-Item -LiteralPath $out
    $miss = @(Write-Checkup $up $home1 $out)
    Check 'with everything there, nothing is missing and nothing is put out to send' ($miss.Count -eq 0 -and -not (Test-Path -LiteralPath $out)) ($miss -join ' | ')
    Set-Content -LiteralPath $game -Value @('LogInit: Command Line:  Small_City_LVL -game', 'LogPluginManager: Error: Unable to load plugin SunsetCityGame')
    $miss = @(Write-Checkup $up $home1 $out)
    $txt = $(if (Test-Path -LiteralPath $out) { Get-Content -Raw -LiteralPath $out } else { '' })
    Check 'a game that did not run Sunset City''s part at all is the first thing it says, with the plugin''s lines' ($miss.Count -eq 1 -and $miss[0] -match 'did not run' -and $txt -match 'Unable to load plugin SunsetCityGame' -and $txt -match 'Built: version abc1234') ($miss -join ' | ')
    Remove-Item -LiteralPath $saved -Recurse -Force


    Write-Host 'a build that ran out of memory'
    $ml = Join-Path $tmp 'oom.log'
    Set-Content -LiteralPath $ml -Value @('[8/20] Compile [x64] SunsetCityPadHid.cpp', 'c1xx: error C3859: Failed to create virtual memory for PCH', 'c1xx: note: the system returned code 1455: The paging file is too small for this operation to complete.', 'c1xx: fatal error C1076: compiler limit: internal heap limit reached')
    $el = Join-Path $tmp 'err.log'
    Set-Content -LiteralPath $el -Value @('SunsetCityPadHid.cpp(286,44): error C2065: ''TRUE'': undeclared identifier')
    Check 'running out of memory is told apart from a mistake in the code' ((Test-BuildOutOfMemory $ml) -and -not (Test-BuildOutOfMemory $el) -and -not (Test-BuildOutOfMemory (Join-Path $tmp 'no such.log')))
    $gp = Join-Path $tmp 'Gentle'
    $gentle = Set-GentleBuild $gp
    $gf = Join-Path $gp 'Saved\UnrealBuildTool\BuildConfiguration.xml'
    $gx = [xml](Get-Content -Raw -LiteralPath $gf)
    Check 'two at a time: City Sample''s own BuildConfiguration.xml, which UnrealBuildTool reads (two actions, not the Build Accelerator)' ($gentle -and $gx.DocumentElement.NamespaceURI -eq 'https://www.unrealengine.com/BuildConfiguration' -and $gx.Configuration.BuildConfiguration.MaxParallelActions -eq '2' -and $gx.Configuration.BuildConfiguration.bAllowUBALocalExecutor -eq 'false') ($gx.OuterXml)
    Check 'it writes its own one again' (Set-GentleBuild $gp)
    Set-Content -LiteralPath $gf -Value '<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration"><BuildConfiguration><bUseUnityBuild>false</bUseUnityBuild></BuildConfiguration></Configuration>'
    Check 'one that someone else wrote is left as it is' ((-not (Set-GentleBuild $gp)) -and ((Get-Content -Raw -LiteralPath $gf) -match 'bUseUnityBuild'))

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
        function Find-UProjectsDeep { return @() }          # (the real one looks through the test machine's drives)
        $env:SC_HOME = Join-Path $tmp 'home'
        $Project = $cs
        $desk = [Environment]::GetFolderPath('Desktop')
        $report = Join-Path $desk 'Sunset City - send this to Claude.txt'
        $hadReport = Test-Path -LiteralPath $report
        $rc = Invoke-Main | Select-Object -Last 1
        $built = @(Get-Content -LiteralPath $marker -ErrorAction SilentlyContinue)
        Check 'it sets everything up and builds once' ($rc -eq 0 -and $built.Count -eq 1 -and $built[0] -match 'CitySampleEditor Win64 Development' -and $built[0] -match 'CitySample\.uproject') ('rc ' + $rc + ', builds: ' + ($built -join ' | '))
        $st = Get-Content -Raw -LiteralPath (Join-Path $env:SC_HOME 'state.json') | ConvertFrom-Json
        Check 'it remembers where City Sample is, that it was the one named, and what it built' ($st.Project -eq $up -and $st.Chosen -eq $up -and $st.Built)
        Check 'it writes the version it built, for the game to show' ((Test-Path -LiteralPath (Join-Path $cs 'Saved\SunsetCityVersion.txt')) -and $st.BuiltVersion -and ((Get-Content -Raw -LiteralPath (Join-Path $cs 'Saved\SunsetCityVersion.txt')).Trim() -eq $st.BuiltVersion)) ([string]$st.BuiltVersion)
        Check 'it sets up the interiors' ($script:InteriorsRuns -eq 1) ([string]$script:InteriorsRuns)
        $ck = Join-Path $env:SC_HOME 'checkup.txt'
        Check 'it writes the checkup (no Lyra and no rooms here)' ((Test-Path -LiteralPath $ck) -and ((Get-Content -Raw -LiteralPath $ck) -match 'Lyra') -and ((Get-Content -Raw -LiteralPath $ck) -match 'No rooms'))
        Set-Content -LiteralPath $report -Value 'an old report'
        $rc = Invoke-Main | Select-Object -Last 1
        Check 'the next time, nothing changed: no build' ($rc -eq 0 -and @(Get-Content -LiteralPath $marker).Count -eq 1)
        Check 'the old report is moved off the desktop, and the one there now is this run''s' (((Get-Content -Raw -LiteralPath (Join-Path $env:SC_HOME 'last report.txt')) -match 'an old report') -and -not ((Get-Content -Raw -LiteralPath $report) -match 'an old report'))
        Remove-Item -LiteralPath (Join-Path $dllDir 'UnrealEditor-SunsetCityGame.dll')
        $rc = Invoke-Main | Select-Object -Last 1
        Check 'with the DLL gone, it builds again' ($rc -eq 0 -and @(Get-Content -LiteralPath $marker).Count -eq 2)
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\BatchFiles\Build.bat') -Value @('@echo off', 'echo error C2065: something went wrong', 'exit /b 6')
        $Rebuild = $true
        $rc = Invoke-Main | Select-Object -Last 1
        $txt = ''
        if (Test-Path -LiteralPath $report) { $txt = Get-Content -Raw -LiteralPath $report }
        Check 'a failed build stops with a report on the desktop that has the error in it' ($rc -eq 1 -and $txt -match 'stopped at: building' -and $txt -match 'C2065') ('rc ' + $rc)
        $cfg = Join-Path $cs 'Saved\UnrealBuildTool\BuildConfiguration.xml'
        Remove-Item -LiteralPath $cfg -ErrorAction SilentlyContinue
        $oom = @('echo c1xx: error C3859: Failed to create virtual memory for PCH', 'echo c1xx: note: the system returned code 1455: The paging file is too small for this operation to complete.', 'exit /b 6')
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\BatchFiles\Build.bat') -Value (@('@echo off', ('if exist "' + $cfg + '" goto ok')) + $oom + @(':ok', ('mkdir "' + $dllDir + '" 2>nul'), ('echo x > "' + $dllDir + '\UnrealEditor-SunsetCityGame.dll"'), 'exit /b 0'))
        $rc = Invoke-Main | Select-Object -Last 1
        Check 'out of memory while building: it builds again two at a time (City Sample''s own BuildConfiguration.xml) and goes on' ($rc -eq 0 -and (Test-Path -LiteralPath $cfg) -and (Test-Path -LiteralPath (Join-Path $env:SC_HOME 'build-out-of-memory.log'))) ('rc ' + $rc)
        Set-Content -LiteralPath (Join-Path $eng 'Engine\Build\BatchFiles\Build.bat') -Value (@('@echo off') + $oom)
        $rc = Invoke-Main | Select-Object -Last 1
        $txt = ''
        if (Test-Path -LiteralPath $report) { $txt = Get-Content -Raw -LiteralPath $report }
        Check 'out of memory even two at a time: it stops and says how to let Windows make the paging file bigger' ($rc -eq 1 -and $txt -match 'paging file' -and $txt -match 'Automatically manage paging file size') ('rc ' + $rc)
        if (-not $hadReport) { Remove-Item -LiteralPath $report -ErrorAction SilentlyContinue }
    }
} catch {
    Write-Host ('  FAIL the tests stopped: ' + $_.Exception.Message + ' (' + $_.InvocationInfo.PositionMessage + ')') -ForegroundColor Red
    $script:failed++
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
if ($script:failed -gt 0) { Write-Host ([string]$script:failed + ' FAILED') -ForegroundColor Red; exit 1 }
Write-Host 'all passed' -ForegroundColor Green
exit 0
