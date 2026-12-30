# Many pictures on one page: for each list in a folder (kind_<name>.txt, a "picture|label" on each line) a sheet_<name>.jpg beside it.
#   powershell -File sheet.ps1 -Folder <folder> [-Cell 240] [-Cols 8]
param([Parameter(Mandatory = $true)][string]$Folder, [int]$Cell = 240, [int]$Cols = 8)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$Jpeg = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
$How = New-Object System.Drawing.Imaging.EncoderParameters 1
$How.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality, [long]90)
foreach ($List in Get-ChildItem -LiteralPath $Folder -Filter 'kind_*.txt') {
	$Rows = @(Get-Content -LiteralPath $List.FullName -Encoding UTF8 | Where-Object { $_ -match '\|' })
	if (-not $Rows.Count) { continue }
	$Down = [int][Math]::Ceiling($Rows.Count / $Cols)
	$Page = New-Object System.Drawing.Bitmap ($Cols * $Cell), ($Down * ($Cell + 22))
	$G = [System.Drawing.Graphics]::FromImage($Page)
	$G.InterpolationMode = 'HighQualityBicubic'
	$G.Clear([System.Drawing.Color]::FromArgb(24, 24, 24))
	$Font = New-Object System.Drawing.Font 'Segoe UI', 11
	for ($i = 0; $i -lt $Rows.Count; $i++) {
		$Path, $Label = $Rows[$i] -split '\|', 2
		$X = ($i % $Cols) * $Cell
		$Y = [int][Math]::Floor($i / $Cols) * ($Cell + 22)
		try {
			$P = [System.Drawing.Image]::FromFile($Path)
			$S = [Math]::Min($Cell / $P.Width, $Cell / $P.Height)
			$W = [int]($P.Width * $S); $H = [int]($P.Height * $S)
			$G.DrawImage($P, ($X + [int](($Cell - $W) / 2)), ($Y + [int](($Cell - $H) / 2)), $W, $H)
			$P.Dispose()
		} catch { $Label = "$Label (not a picture)" }
		$G.DrawString($Label, $Font, [System.Drawing.Brushes]::White, ($X + 4), ($Y + $Cell))
	}
	$To = Join-Path $Folder ($List.BaseName -replace '^kind_', 'sheet_')
	$Page.Save("$To.jpg", $Jpeg, $How)
	$G.Dispose(); $Page.Dispose()
	Write-Output "$To.jpg: $($Rows.Count)"
}
