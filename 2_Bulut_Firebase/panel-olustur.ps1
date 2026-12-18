# Bulut panelinin yayına hazır dosyalarını üretir (kurulum.ps1 çağırır).
#   - sablon\ klasörünü yayin\ klasörüne kopyalar
#   - cihazın yerel panelini (webpages.h içindeki DASH_HTML + APP_CSS) buluta aktarır
#   - config.js ve database.rules.json dosyalarını yazar
param(
    [Parameter(Mandatory)] [hashtable] $FirebaseConfig,   # apiKey, authDomain, databaseURL, projectId
    [Parameter(Mandatory)] [string[]] $IzinliUid,          # panele ve veritabanına erişebilecek hesaplar
    [string] $Cikti = (Join-Path $PSScriptRoot 'yayin'),
    [switch] $Emulator
)
$ErrorActionPreference = 'Stop'
$sablon = Join-Path $PSScriptRoot 'sablon'
$webpages = Join-Path $PSScriptRoot '..\1_ESP32_Firmware\HavaMonitor\webpages.h'

if (Test-Path $Cikti) { Remove-Item -Recurse -Force $Cikti }
Copy-Item $sablon $Cikti -Recurse
Remove-Item (Join-Path $Cikti 'database.rules.sablon.json')
Remove-Item (Join-Path $Cikti 'i18n-bulut.js')
# Türkçe / İngilizce: cihazın çeviri betiği + bulut metinleri -> public/i18n.js
& (Join-Path $PSScriptRoot 'i18n-olustur.ps1') -Public (Join-Path $Cikti 'public')

# Not: Firebase ücretsiz planı .apk/.exe/.AppImage barındırmaz; /indir sayfası dosyaları
# doğrudan GitHub deposundaki 0_*_Indir/ klasörlerinden (raw/main/...) indirir.

# 1) Yerel paneli çıkar
$src = [IO.File]::ReadAllText((Resolve-Path $webpages), [Text.Encoding]::UTF8)
$css = [regex]::Match($src, 'APP_CSS\[\]\s*=\s*R"CSS\((.*?)\)CSS"', 'Singleline')
$dash = [regex]::Match($src, 'DASH_HTML\[\]\s*=\s*R"HTML\((.*?)\)HTML"', 'Singleline')
if (-not $css.Success -or -not $dash.Success) { throw 'webpages.h içinde DASH_HTML / APP_CSS bulunamadı' }
$panelDir = Join-Path $Cikti 'public\panel'
New-Item -ItemType Directory -Force $panelDir | Out-Null
$utf8 = New-Object Text.UTF8Encoding $false
[IO.File]::WriteAllText((Join-Path $panelDir 'dash.html'), $dash.Groups[1].Value, $utf8)
[IO.File]::WriteAllText((Join-Path $panelDir 'app.css'), $css.Groups[1].Value, $utf8)

# 2) config.js
$cfg = [ordered]@{
    firebase = [ordered]@{
        apiKey      = $FirebaseConfig.apiKey
        authDomain  = $FirebaseConfig.authDomain
        databaseURL = $FirebaseConfig.databaseURL
        projectId   = $FirebaseConfig.projectId
    }
    emulator = [bool]$Emulator
}
$json = $cfg | ConvertTo-Json -Depth 5
[IO.File]::WriteAllText((Join-Path $Cikti 'public\config.js'), "window.HAVA_CONFIG = $json;`n", $utf8)

# 3) Güvenlik kuralları: yalnızca bu hesaplar okuyup yazabilir
$kosul = 'auth != null && (' + (($IzinliUid | ForEach-Object { "auth.uid === '$_'" }) -join ' || ') + ')'
$rules = [IO.File]::ReadAllText((Join-Path $sablon 'database.rules.sablon.json'), [Text.Encoding]::UTF8).Replace('__IZIN__', $kosul)
[IO.File]::WriteAllText((Join-Path $Cikti 'database.rules.json'), $rules, $utf8)

Write-Host "Panel dosyaları hazır: $Cikti"
