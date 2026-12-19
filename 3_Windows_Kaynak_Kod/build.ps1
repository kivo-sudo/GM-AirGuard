# Hava Monitörü Windows derleme betiği (.NET Framework 4.x csc, indirme gerekmez)
#   1) cikti\HavaMonitor.exe                         - uygulama (taşınabilir)
#   2) ..\0_Windows_Indir\HavaMonitor-Windows-Kurulum.exe - kurulum sihirbazı (uygulamayı içinde taşır)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $here 'cikti'
$indir = Join-Path (Split-Path -Parent $here) '0_Windows_Indir'
New-Item -ItemType Directory -Force $out, $indir | Out-Null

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
        $bg = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(9, 10, 12))
        $g.FillEllipse($bg, 0, 0, $s - 1, $s - 1)
        $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(45, 212, 191)), ([Math]::Max(1.5, $s / 14))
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
# Gömülü kaynaklar: GitHub simgesi, Montserrat (fonts\, SIL OFL) ve buton sesleri
# (depo kökündeki sesler\*.wav -> ses_<ad>.wav; yoksa uygulama sessiz çalışır)
$kaynak = @("/resource:$(Join-Path $here 'github.png'),github.png")
foreach ($f in @(@('Montserrat-Regular.ttf', 'font_regular.ttf'), @('Montserrat-SemiBold.ttf', 'font_semibold.ttf'), @('Montserrat-Bold.ttf', 'font_bold.ttf'))) {
    $p = Join-Path $here "fonts\$($f[0])"
    if (Test-Path $p) { $kaynak += "/resource:$p,$($f[1])" }
}
$sesler = Join-Path (Split-Path -Parent $here) 'sesler'
$wav = @(Get-ChildItem $sesler -Filter *.wav -ErrorAction SilentlyContinue)
foreach ($w in $wav) { $kaynak += "/resource:$($w.FullName),ses_$($w.Name)" }
Write-Host "Buton sesi: $($wav.Count) dosya"
# WebView2 (uygulama içi panel): uygulama yalnızca DLL'lere başvurur; DLL'leri kurulum programı
# uygulamanın yanına koyar (taşınabilir cikti\ klasörüne de kopyalanır)
$wv2 = Join-Path $here 'lib\webview2'
$kaynak += "/r:$(Join-Path $wv2 'Microsoft.Web.WebView2.Core.dll')"
$kaynak += "/r:$(Join-Path $wv2 'Microsoft.Web.WebView2.WinForms.dll')"
Copy-Item (Join-Path $wv2 'Microsoft.Web.WebView2.Core.dll'), (Join-Path $wv2 'Microsoft.Web.WebView2.WinForms.dll') $out -Force
Copy-Item (Join-Path $wv2 'x64\WebView2Loader.dll') $out -Force
$kurKaynak = @("/resource:$(Join-Path $wv2 'Microsoft.Web.WebView2.Core.dll'),wv2_core.dll",
    "/resource:$(Join-Path $wv2 'Microsoft.Web.WebView2.WinForms.dll'),wv2_winforms.dll",
    "/resource:$(Join-Path $wv2 'x64\WebView2Loader.dll'),wv2_loader_x64.dll",
    "/resource:$(Join-Path $wv2 'x86\WebView2Loader.dll'),wv2_loader_x86.dll")
& $csc /nologo /target:winexe /optimize+ /codepage:65001 /win32icon:"$ico" `
    /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll `
    @kaynak `
    /out:"$out\HavaMonitor.exe" (Join-Path $here 'HavaMonitor.cs')
if ($LASTEXITCODE -ne 0) { throw "Uygulama derlenemedi" }

& $csc /nologo /target:winexe /optimize+ /codepage:65001 /win32icon:"$ico" `
    /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll `
    /resource:"$out\HavaMonitor.exe,HavaMonitor.exe" `
    @kurKaynak `
    /out:"$indir\HavaMonitor-Windows-Kurulum.exe" (Join-Path $here 'Kurulum.cs')
if ($LASTEXITCODE -ne 0) { throw "Kurulum derlenemedi" }
Get-Item "$out\HavaMonitor.exe", "$indir\HavaMonitor-Windows-Kurulum.exe" | Select-Object FullName, Length
