# Hava Monitörü Windows EXE derleme betiği (.NET Framework 4.x csc, indirme gerekmez)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Split-Path -Parent $here   # 3_Windows_EXE
New-Item -ItemType Directory -Force $out | Out-Null

# Simge (icon.ico) yoksa üret
$ico = Join-Path $here 'icon.ico'
if (-not (Test-Path $ico)) {
    Add-Type -AssemblyName System.Drawing
    $sizes = 16, 32, 48, 256
    $pngs = foreach ($s in $sizes) {
        $bmp = New-Object System.Drawing.Bitmap $s, $s
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.SmoothingMode = 'AntiAlias'
        $g.Clear([System.Drawing.Color]::Transparent)
        $bg = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(11, 18, 32))
        $g.FillEllipse($bg, 0, 0, $s - 1, $s - 1)
        $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(56, 232, 255)), ([Math]::Max(1.5, $s / 14))
        $pen.StartCap = 'Round'; $pen.EndCap = 'Round'
        $u = $s / 24.0
        $g.DrawLine($pen, 5 * $u, 9 * $u, 15 * $u, 9 * $u)
        $g.DrawArc($pen, 13 * $u, 5 * $u, 4 * $u, 4 * $u, 90, -270)
        $g.DrawLine($pen, 5 * $u, 13 * $u, 18 * $u, 13 * $u)
        $g.DrawArc($pen, 16 * $u, 13 * $u, 4 * $u, 4 * $u, -90, 270)
        $g.DrawLine($pen, 5 * $u, 17 * $u, 11 * $u, 17 * $u)
        $g.Dispose()
        $ms = New-Object System.IO.MemoryStream
        $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        , $ms.ToArray()
    }
    $fs = [System.IO.File]::Create($ico); $bw = New-Object System.IO.BinaryWriter $fs
    $bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $s = $sizes[$i]; $d = if ($s -ge 256) { 0 } else { $s }
        $bw.Write([byte]$d); $bw.Write([byte]$d); $bw.Write([byte]0); $bw.Write([byte]0)
        $bw.Write([uint16]1); $bw.Write([uint16]32); $bw.Write([uint32]$pngs[$i].Length); $bw.Write([uint32]$offset)
        $offset += $pngs[$i].Length
    }
    foreach ($p in $pngs) { $bw.Write($p) }
    $bw.Close()
}

$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $csc /nologo /target:winexe /optimize+ /codepage:65001 /win32icon:"$ico" `
    /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll `
    /resource:"$(Join-Path $here 'github.png'),github.png" `
    /out:"$out\HavaMonitor.exe" (Join-Path $here 'HavaMonitor.cs')
if ($LASTEXITCODE -ne 0) { throw "Derleme başarısız" }
Get-Item "$out\HavaMonitor.exe" | Select-Object FullName, Length
