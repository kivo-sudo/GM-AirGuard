# Bulut paneli için public/i18n.js dosyasını üretir (panel-olustur.ps1 çağırır).
#   - Cihazın çeviri betiğini (dil_eslesme.h içindeki I18N_JS) alır,
#   - bulut sayfalarının metinlerini (sablon/i18n-bulut.js) sözlüğe ekler,
#   - panel bir iframe içinde açıldığı için dil değişimini üst sayfaya iletir.
param([Parameter(Mandatory)] [string] $Public)
$ErrorActionPreference = 'Stop'
$h = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\1_ESP32_Firmware\HavaMonitor\dil_eslesme.h'), [Text.Encoding]::UTF8)
$m = [regex]::Match($h, 'I18N_JS\[\]\s*=\s*R"JS\((.*?)\)JS"', 'Singleline')
if (-not $m.Success) { throw 'dil_eslesme.h içinde I18N_JS bulunamadı' }
$js = $m.Groups[1].Value

$ek = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'sablon\i18n-bulut.js'), [Text.Encoding]::UTF8)
$iM = $ek.IndexOf('//@M'); $iR = $ek.IndexOf('//@R')
if ($iM -lt 0 -or $iR -lt 0) { throw 'i18n-bulut.js içinde //@M veya //@R yok' }
$ekM = $ek.Substring($iM + 4, $iR - $iM - 4).Trim()
$ekR = $ek.Substring($iR + 4).Trim()

function Degistir([string]$eski, [string]$yeni) {
    $i = $script:js.IndexOf($eski)
    if ($i -lt 0 -or $script:js.IndexOf($eski, $i + 1) -ge 0) { throw "I18N_JS içinde tek olmalı: $eski" }
    $script:js = $script:js.Substring(0, $i) + $yeni + $script:js.Substring($i + $eski.Length)
}
Degistir 'var M={' ("var M={`n" + $ekM + "`n")
Degistir 'var R=[' ("var R=[`n" + $ekR + "`n")
# iframe (srcdoc) içindeyken adres çubuğu yok: dil seçimini üst sayfa uygular
Degistir 'W.gmSetLang=function(x){' 'W.gmSetLang=function(x){if(W.parent!==W){try{W.parent.gmSetLang(x);return;}catch(e){}}'

$utf8 = New-Object Text.UTF8Encoding $false
[IO.File]::WriteAllText((Join-Path $Public 'i18n.js'), "// Otomatik üretildi (i18n-olustur.ps1); elle düzenlemeyin.`n" + $js + "`n", $utf8)
Write-Host "i18n.js hazır: $Public"
