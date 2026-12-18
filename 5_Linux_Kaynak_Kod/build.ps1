# Hava Monitörü Linux paketi: ..\0_Linux_Indir\HavaMonitor-Linux.tar.gz
# Windows 10/11'deki yerleşik tar.exe ile çalışır; ek indirme gerekmez.
# Pakete Montserrat (fonts\) ve buton sesleri (depo kökündeki sesler\*.wav) de girer.
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$indir = Join-Path (Split-Path -Parent $here) '0_Linux_Indir'
$is = Join-Path $env:TEMP ('hava-linux-' + [guid]::NewGuid().ToString('N'))
$paket = Join-Path $is 'hava-monitor'
New-Item -ItemType Directory -Force $paket, "$paket\fonts", $indir | Out-Null

$utf8 = New-Object Text.UTF8Encoding $false
foreach ($f in 'hava-monitor.py', 'kur.sh', 'kaldir.sh', 'hava-monitor.svg', 'BENIOKU.txt') {
    $t = [IO.File]::ReadAllText((Join-Path $here $f), [Text.Encoding]::UTF8)
    $t = $t.Replace("`r`n", "`n")   # Linux satır sonu (LF) şart
    [IO.File]::WriteAllText((Join-Path $paket $f), $t, $utf8)
}
Copy-Item (Join-Path $here 'fonts\*') "$paket\fonts"
$wav = @(Get-ChildItem (Join-Path (Split-Path -Parent $here) 'sesler') -Filter *.wav -ErrorAction SilentlyContinue)
if ($wav.Count) { New-Item -ItemType Directory -Force "$paket\sesler" | Out-Null; $wav | Copy-Item -Destination "$paket\sesler" }
Write-Host "Buton sesi: $($wav.Count) dosya"
$cikti = Join-Path $indir 'HavaMonitor-Linux.tar.gz'
if (Test-Path $cikti) { Remove-Item $cikti }
& "$env:SystemRoot\System32\tar.exe" -czf $cikti -C $is 'hava-monitor'
if ($LASTEXITCODE -ne 0) { throw 'Paket oluşturulamadı' }
Remove-Item -Recurse -Force $is
Get-Item $cikti | Select-Object FullName, Length
