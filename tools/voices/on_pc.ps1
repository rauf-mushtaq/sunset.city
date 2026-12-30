# Records and judges the story's voices on a PC with an NVIDIA card (6 GB or more free). Everything stays in one folder, about 14 GB; nothing is
# installed in Windows.
#   powershell -ExecutionPolicy Bypass -File on_pc.ps1 -Folder "C:\somewhere\voices" -Ref <commit>      starts hidden; how far it is: <folder>\voices.log
#   powershell -ExecutionPolicy Bypass -File on_pc.ps1 -Folder "C:\somewhere\voices" -Stop              stops it; what is recorded stays
param([Parameter(Mandatory = $true)][string]$Folder, [string]$Ref = '', [int]$Tries = 3, [switch]$Stop)
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
$pidFile = Join-Path $Folder 'job.pid'; $log = Join-Path $Folder 'voices.log'

function Stop-Tree([int]$Id) {
    foreach ($c in @(Get-CimInstance Win32_Process -Filter ('ParentProcessId=' + $Id) -ErrorAction SilentlyContinue)) { Stop-Tree $c.ProcessId }
    Stop-Process -Id $Id -Force -ErrorAction SilentlyContinue
}
function Get-Running {
    if (-not (Test-Path -LiteralPath $pidFile)) { return $null }
    $id, $began = (Get-Content -LiteralPath $pidFile -Raw).Trim() -split ' ', 2
    $p = Get-Process -Id ([int]$id) -ErrorAction SilentlyContinue
    if ($p -and $p.StartTime.Ticks.ToString() -eq $began) { return $p }
    return $null
}

$now = Get-Running
if ($Stop) { if ($now) { Stop-Tree $now.Id; 'Stopped.' } else { 'Nothing was running.' }; return }
if ($now) { 'Already running.'; return }
if ($Ref -notmatch '^[0-9a-f]{40}$') { throw 'Give the full commit id with -Ref.' }

$files = Join-Path $Folder 'files'; $bin = Join-Path $Folder 'bin'
New-Item -ItemType Directory -Force -Path $files, $bin, (Join-Path $files 'voices'), (Join-Path $Folder 'takes') | Out-Null
$base = "https://raw.githubusercontent.com/rauf-mushtaq/sunset.city/$Ref/tools/voices/"
Invoke-WebRequest -UseBasicParsing -Uri ($base + 'files.txt') -OutFile (Join-Path $files 'files.txt')
foreach ($f in Get-Content -LiteralPath (Join-Path $files 'files.txt')) {
    if ($f -match '^[A-Za-z0-9_./-]+$' -and $f -notmatch '\.\.') { Invoke-WebRequest -UseBasicParsing -Uri ($base + $f) -OutFile (Join-Path $files ($f -replace '/', '\')) }
}
$uv = Join-Path $bin 'uv.exe'
if (-not (Test-Path -LiteralPath $uv)) {
    $zip = Join-Path $bin 'uv.zip'
    Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/astral-sh/uv/releases/download/0.11.32/uv-x86_64-pc-windows-msvc.zip' -OutFile $zip
    Expand-Archive -LiteralPath $zip -DestinationPath $bin -Force; Remove-Item -LiteralPath $zip
    if (-not (Test-Path -LiteralPath $uv)) { $uv = (Get-ChildItem -LiteralPath $bin -Recurse -Filter uv.exe | Select-Object -First 1).FullName }
}
$py = Join-Path $Folder 'env\Scripts\python.exe'; $make = Join-Path $files 'make_voices.py'; $lines = Join-Path $files 'lines.json'; $takes = Join-Path $Folder 'takes'; $final = Join-Path $Folder 'final'; $model = Join-Path $Folder 'VoxCPM2'
$b = @('@echo off', 'chcp 65001 >nul')
foreach ($e in @("UV_CACHE_DIR=$Folder\cache", "UV_PYTHON_INSTALL_DIR=$Folder\python", "HF_HOME=$Folder\hub", "MODEL=$model", 'HF_HUB_DISABLE_TELEMETRY=1', 'PYTHONUTF8=1', 'PYTHONUNBUFFERED=1', 'TQDM_DISABLE=1', 'HF_HUB_DISABLE_PROGRESS_BARS=1', 'UV_NO_PROGRESS=1')) { $b += 'set "' + $e + '"' }
function Step([string]$Say, [string]$Line) { $script:b += "echo [%time%] $Say"; $script:b += $Line; $script:b += 'if errorlevel 1 goto failed' }
if (-not (Test-Path -LiteralPath (Join-Path $Folder 'ready.txt'))) {
    Step 'getting Python' "`"$uv`" venv --python 3.11 --clear `"$Folder\env`""
    Step 'getting PyTorch for the graphics card' "`"$uv`" pip install --python `"$py`" --index-url https://download.pytorch.org/whl/cu128 torch==2.8.0 torchaudio==2.8.0"
    Step 'getting the voice maker' "`"$uv`" pip install --python `"$py`" transformers==5.27.1 huggingface_hub==2.8.0 librosa==0.11.0 soundfile==0.14.0 einops==0.8.2 pydantic==2.14.4 safetensors==0.8.0 tqdm brotli dill typing_extensions faster-whisper==1.2.1 speechmos==0.0.1.1 webrtcvad-wheels setuptools==78.1.0"
    Step 'getting the voice maker, 2' "`"$uv`" pip install --python `"$py`" --no-deps voxcpm==2.0.3 Resemblyzer==0.1.4"
    Step 'getting the voices themselves (5 GB)' "`"$py`" -c `"import os; from huggingface_hub import snapshot_download as d; d('openbmb/VoxCPM2', local_dir=os.environ['MODEL'])`""
    Step 'ready' "echo ready> `"$Folder\ready.txt`""
}
Step 'the graphics card' "`"$py`" -c `"import torch; print(torch.__version__, torch.cuda.is_available(), torch.cuda.get_device_name(0))`""
foreach ($n in 1..$Tries) {
    Step "recording, take $n of $Tries" "`"$py`" `"$make`" lines `"$model`" `"$takes`" `"$lines`" $n"
    Step "listening to take $n" "`"$py`" `"$make`" judge `"$takes`" `"$lines`""
    Step 'choosing the best' "`"$py`" `"$make`" choose `"$takes`" `"$lines`" `"$final`""
}
$b += 'echo [%time%] ALL DONE', 'exit /b 0', ':failed', 'echo [%time%] FAILED', 'exit /b 1'
$cmd = Join-Path $Folder 'run.cmd'
[IO.File]::WriteAllText($cmd, ($b -join "`r`n") + "`r`n", (New-Object Text.UTF8Encoding $false))
$p = Start-Process -FilePath $env:ComSpec -ArgumentList ('/d /c ""' + $cmd + '" > "' + $log + '" 2>&1"') -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value ($p.Id.ToString() + ' ' + $p.StartTime.Ticks) -Encoding ascii
'Recording in the background. Progress: ' + $log
