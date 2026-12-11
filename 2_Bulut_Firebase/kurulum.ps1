# =====================================================================
#  Hava Monitörü - Google Firebase (Google Cloud) kurulumu
#  Çift tıklama: KURULUM.bat   |   Tekrar çalıştırmak güvenlidir.
#
#  Yaptıkları:
#   1. Firebase aracını hazırlar ve Google hesabınızla giriş yaptırır
#   2. Firebase projenizi seçtirir, web uygulaması ayarlarını alır
#   3. Panel giriş hesabınızı ve cihaz hesabını oluşturur
#   4. Paneli ve güvenlik kurallarını yayınlar  ->  https://<proje>.web.app
#   5. Cihaza girilecek bilgileri CIHAZ_BILGILERI.txt dosyasına yazar
# =====================================================================
param([string]$ProjeId)
$ErrorActionPreference = 'Stop'
$kok = $PSScriptRoot
$anaKlasor = Split-Path -Parent $kok
$kayitDosya = Join-Path $kok 'bulut_ayarlar.json'
$env:FIREPIT_VERSION = '1'   # Firebase aracını doğrudan komut modunda çalıştır

function Baslik($t) { Write-Host ''; Write-Host "=== $t ===" -ForegroundColor Cyan }
function Bilgi($t) { Write-Host "  $t" }
function Uyari($t) { Write-Host "  ! $t" -ForegroundColor Yellow }
function Bekle($t) { Write-Host ''; Write-Host "  >> $t" -ForegroundColor Yellow; [void](Read-Host '     Hazır olunca Enter''a basın') }

# ------------------------------------------------------------------ 1. Firebase aracı
Baslik '1/5  Firebase aracı'
$fb = @((Join-Path $kok 'araclar\firebase.exe'), "$env:USERPROFILE\firebase-tools\firebase.exe") |
      Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $fb) {
    Bilgi 'Firebase aracı indiriliyor (yaklaşık 250 MB, bir kez)...'
    New-Item -ItemType Directory -Force (Join-Path $kok 'araclar') | Out-Null
    $fb = Join-Path $kok 'araclar\firebase.exe'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest 'https://firebase.tools/bin/win/instant/latest' -OutFile $fb
}
function FbJson {
    $ErrorActionPreference = 'Continue'   # Firebase ilerleme mesajları hata sayılmasın
    $out = & $fb @args --json 2>$null | Out-String
    $ErrorActionPreference = 'Stop'
    try { $o = $out | ConvertFrom-Json } catch { throw "Firebase yanıtı okunamadı: firebase $($args -join ' ')" }
    if ($o.status -ne 'success') { throw ("firebase $($args -join ' '): " + $o.error) }
    return $o.result
}
Bilgi ("Sürüm: " + (& $fb --version))

$girisler = @(FbJson login:list)
if (-not $girisler -or $girisler.Count -eq 0 -or -not $girisler[0]) {
    Bilgi 'Tarayıcıda Google hesabınızla giriş yapıp Firebase''e izin verin.'
    & $fb login
    if ($LASTEXITCODE) { throw 'Google girişi tamamlanmadı.' }
}
$girisler = @(FbJson login:list)
Bilgi ("Google hesabı: " + $girisler[0].user.email)

# ------------------------------------------------------------------ 2. Proje
Baslik '2/5  Firebase projesi'
$kayit = $null
if (Test-Path $kayitDosya) { $kayit = Get-Content $kayitDosya -Raw -Encoding UTF8 | ConvertFrom-Json }
if (-not $ProjeId -and $kayit) { $ProjeId = $kayit.projectId; Bilgi "Kayıtlı proje: $ProjeId" }
while (-not $ProjeId) {
    $projeler = @(FbJson projects:list)
    if ($projeler.Count -eq 0) {
        Bekle 'Hiç Firebase projeniz yok. https://console.firebase.google.com adresinde "Proje oluştur" ile bir proje açın.'
        continue
    }
    for ($i = 0; $i -lt $projeler.Count; $i++) { Bilgi ("[{0}] {1}  ({2})" -f ($i + 1), $projeler[$i].displayName, $projeler[$i].projectId) }
    $s = Read-Host '  Kullanılacak projenin numarası'
    if ($s -match '^\d+$' -and [int]$s -ge 1 -and [int]$s -le $projeler.Count) { $ProjeId = $projeler[[int]$s - 1].projectId }
}

$uygulamalar = @(FbJson apps:list WEB --project $ProjeId)
$app = $uygulamalar | Where-Object { $_.appId } | Select-Object -First 1
if (-not $app) {
    Bilgi 'Web uygulaması oluşturuluyor...'
    $app = FbJson apps:create WEB 'Hava Paneli' --project $ProjeId
}
$sdk = FbJson apps:sdkconfig WEB $app.appId --project $ProjeId
$cfg = if ($sdk.sdkConfig) { $sdk.sdkConfig } else { $sdk.fileContents | ConvertFrom-Json }

$dbUrl = $cfg.databaseURL
while (-not $dbUrl) {
    try { $dbler = @(FbJson database:instances:list --project $ProjeId) } catch { $dbler = @() }
    $ilk = $dbler | Where-Object { $_.databaseUrl } | Select-Object -First 1
    if ($ilk) { $dbUrl = $ilk.databaseUrl; break }
    Bekle ('Realtime Database yok. Firebase konsolunda: Derleme (Build) > Realtime Database > "Veritabanı oluştur" > ' +
           'konum seçin > "Kilitli modda başlat". https://console.firebase.google.com/project/' + $ProjeId + '/database')
}
$dbUrl = $dbUrl.TrimEnd('/')
Bilgi "Veritabanı: $dbUrl"

# ------------------------------------------------------------------ 3. Hesaplar
Baslik '3/5  Giriş hesapları'
$apiKey = $cfg.apiKey
function KimlikIstek([string]$islem, [string]$govde) {
    $wc = New-Object Net.WebClient
    $wc.Headers['Content-Type'] = 'application/json'
    $wc.Encoding = [Text.Encoding]::UTF8
    try {
        $r = $wc.UploadString("https://identitytoolkit.googleapis.com/v1/accounts:${islem}?key=$apiKey", $govde) | ConvertFrom-Json
        return @{ uid = $r.localId; hata = $null }
    } catch [Net.WebException] {
        $hata = $_.Exception.Message
        if ($_.Exception.Response) {
            $sr = New-Object IO.StreamReader($_.Exception.Response.GetResponseStream())
            $txt = $sr.ReadToEnd()
            try { $hata = ($txt | ConvertFrom-Json).error.message } catch { $hata = $txt }
        }
        return @{ uid = $null; hata = "$hata" }
    }
}
function Hesap([string]$email, [string]$sifre) {
    $govde = @{ email = $email; password = $sifre; returnSecureToken = $true } | ConvertTo-Json
    foreach ($islem in 'signUp', 'signInWithPassword') {
        while ($true) {
            $r = KimlikIstek $islem $govde
            if ($r.uid) { return $r.uid }
            $msg = $r.hata
            if ($msg -match 'EMAIL_EXISTS') { break }   # zaten var -> giriş yap
            if ($msg -match 'OPERATION_NOT_ALLOWED|CONFIGURATION_NOT_FOUND|PASSWORD_LOGIN_DISABLED') {
                Bekle ('E-posta/şifre girişi kapalı. Firebase konsolunda: Derleme (Build) > Authentication > "Başlayın" > ' +
                       'Sign-in method > "E-posta/Şifre" > Etkinleştir > Kaydet. https://console.firebase.google.com/project/' + $ProjeId + '/authentication/providers')
                continue
            }
            if ($msg -match 'INVALID_LOGIN_CREDENTIALS|INVALID_PASSWORD') { throw "$email zaten kayıtlı ama şifre farklı. Doğru şifreyi girin veya Firebase konsolundan şifreyi sıfırlayın." }
            if ($msg -match 'WEAK_PASSWORD') { throw 'Şifre en az 6 karakter olmalı.' }
            throw "Hesap işlemi başarısız ($email): $msg"
        }
    }
}
function SifreSor([string]$soru) {
    while ($true) {
        $a = Read-Host $soru -AsSecureString
        $b = Read-Host '  Şifre (tekrar)' -AsSecureString
        $pa = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($a))
        $pb = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($b))
        if ($pa -ne $pb) { Uyari 'Şifreler aynı değil.'; continue }
        if ($pa.Length -lt 6) { Uyari 'Şifre en az 6 karakter olmalı.'; continue }
        return $pa
    }
}

$sahipEmail = $null; $sahipUid = $null
if ($kayit -and $kayit.projectId -eq $ProjeId -and $kayit.sahipUid) {
    $c = Read-Host ("  Panel hesabı: " + $kayit.sahipEmail + "  - aynısı kullanılsın mı? (E/h)")
    if ($c -notmatch '^[hHnN]') { $sahipEmail = $kayit.sahipEmail; $sahipUid = $kayit.sahipUid }
}
if (-not $sahipUid) {
    Bilgi 'Panele (telefon/bilgisayar) girerken kullanacağınız hesap:'
    do { $sahipEmail = (Read-Host '  E-posta').Trim() } while ($sahipEmail -notmatch '^[^@\s]+@[^@\s]+\.[^@\s]+$')
    $sahipSifre = SifreSor '  Şifre (en az 6 karakter)'
    $sahipUid = Hesap $sahipEmail $sahipSifre
    $sahipSifre = $null
}
Bilgi "Panel hesabı hazır: $sahipEmail"

if ($kayit -and $kayit.projectId -eq $ProjeId -and $kayit.cihazUid) {
    $cihazEmail = $kayit.cihazEmail; $cihazSifre = $kayit.cihazSifre
} else {
    $rnd = -join ((97..122) + (48..57) | Get-Random -Count 6 | ForEach-Object { [char]$_ })
    $cihazEmail = "cihaz.$rnd@$ProjeId.firebaseapp.com"
    $cihazSifre = -join ((65..90) + (97..122) + (48..57) | Get-Random -Count 24 | ForEach-Object { [char]$_ })
}
$cihazUid = Hesap $cihazEmail $cihazSifre
Bilgi "Cihaz hesabı hazır: $cihazEmail"

# KULLANICI.bat ile eklenen hesaplar korunur
$ekler = @()
if ($kayit -and $kayit.projectId -eq $ProjeId -and ($kayit.PSObject.Properties.Name -contains 'ekKullanicilar') -and $kayit.ekKullanicilar) {
    $ekler = @($kayit.ekKullanicilar)
}
$kayit = [ordered]@{
    projectId = $ProjeId; apiKey = $apiKey; authDomain = $cfg.authDomain; databaseURL = $dbUrl
    sahipEmail = $sahipEmail; sahipUid = $sahipUid
    cihazEmail = $cihazEmail; cihazSifre = $cihazSifre; cihazUid = $cihazUid
    ekKullanicilar = $ekler
}
$kayit | ConvertTo-Json -Depth 4 | Set-Content $kayitDosya -Encoding UTF8

# ------------------------------------------------------------------ 4. Yayınla
Baslik '4/5  Panel yayınlanıyor'
$yayin = Join-Path $kok 'yayin'
& (Join-Path $kok 'panel-olustur.ps1') -Cikti $yayin -IzinliUid (@($sahipUid, $cihazUid) + @($ekler | ForEach-Object { $_.uid })) -FirebaseConfig @{
    apiKey = $apiKey; authDomain = $cfg.authDomain; databaseURL = $dbUrl; projectId = $ProjeId }
Push-Location $yayin
try {
    $ErrorActionPreference = 'Continue'
    & $fb deploy --only 'hosting,database' --project $ProjeId --non-interactive
    $deployKod = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($deployKod) {
        Uyari ('Yayınlama başarısız. Firebase konsolunda Derleme (Build) > Hosting > "Başlayın" adımlarını geçip betiği tekrar çalıştırın. ' +
               'https://console.firebase.google.com/project/' + $ProjeId + '/hosting')
        throw 'Yayınlama başarısız'
    }
} finally { Pop-Location }

# ------------------------------------------------------------------ 5. Cihaz bilgileri
Baslik '5/5  Cihaz bilgileri'
$panel = "https://$ProjeId.web.app"
$metin = @"
HAVA MONİTÖRÜ - BULUT BİLGİLERİ
================================
Bu dosyayı kimseyle paylaşmayın.

PANEL ADRESİ (telefon / bilgisayar):
  $panel
  Giriş: $sahipEmail  (kurulumda belirlediğiniz şifre)

CİHAZA GİRİLECEK BİLGİLER
  Cihazla aynı Wi-Fi'deyken tarayıcıda cihazın yerel panelini açın:
  Hızlı İşlemler > "Bulut bağlantısı"  (veya http://<cihaz-ip>/bulut)
  "Bulut bağlantısı açık" kutusunu işaretleyip şunları yapıştırın:

  API anahtarı       : $apiKey
  Veritabanı adresi  : $dbUrl
  Cihaz e-postası    : $cihazEmail
  Cihaz şifresi      : $cihazSifre

Firebase projesi: $ProjeId  (https://console.firebase.google.com/project/$ProjeId)
"@
$bilgiDosya = Join-Path $anaKlasor 'CIHAZ_BILGILERI.txt'
Set-Content $bilgiDosya $metin -Encoding UTF8

# Bilgileri firmware'e de yaz: cihaz ilk açılışta kendiliğinden buluta bağlanır
function CStr([string]$s) { '"' + $s.Replace('\', '\\').Replace('"', '\"') + '"' }
$fwKlasor = Join-Path $anaKlasor '1_ESP32_Firmware\HavaMonitor'
$ayarH = @"
// Bulut (Firebase) varsayılan bilgileri.
// 2_Bulut_Firebase\KURULUM.bat bu dosyayı OTOMATİK doldurur; elle değiştirmeyin.
// Doluysa cihaz ilk açılışta kendiliğinden buluta bağlanır (/bulut sayfasından
// girilen bilgiler her zaman bunların önüne geçer).
// DİKKAT: Bu dosya cihaz şifresini içerir; yalnızca cihazın sahibiyle paylaşın.
#pragma once
#define BULUT_API_KEY $(CStr $apiKey)
#define BULUT_DB_URL  $(CStr $dbUrl)
#define BULUT_EMAIL   $(CStr $cihazEmail)
#define BULUT_SIFRE   $(CStr $cihazSifre)
"@
[IO.File]::WriteAllText((Join-Path $fwKlasor 'bulut_ayar.h'), $ayarH, (New-Object Text.UTF8Encoding $false))

# Cihazın başındaki kişiye gönderilecek paket
$paket = Join-Path $anaKlasor 'GONDERILECEK_Cihaz_Yazilimi'
if (Test-Path $paket) { Remove-Item -Recurse -Force $paket }
New-Item -ItemType Directory -Force $paket | Out-Null
Copy-Item $fwKlasor (Join-Path $paket 'HavaMonitor') -Recurse
$oku = @"
HAVA MONİTÖRÜ v1.6.0 - CİHAZA YÜKLEME
=====================================
1. Arduino IDE'de HavaMonitor\HavaMonitor.ino dosyasını açın.
2. Araçlar > Kart Yöneticisi: Deneyap Kart için "Deneyap Gelistirme Kartlari" (2.0.1)
   veya genel ESP32 paketinin eski 3.x sürümünü kullanın;
   CiftPulsarOTA kütüphanesi yeni ESP32 sürümleriyle (3.3 ve 4.0) derlenmiyor.
   Kart: Deneyap Kart (veya ESP32 Dev Module)
   Araçlar > Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA)
3. Kütüphaneler (Ctrl+Shift+I): Adafruit GFX Library, Adafruit ILI9341, Adafruit BusIO,
   DHT sensor library, Adafruit Unified Sensor, CiftPulsarOTA, ArduinoJson (YENİ)
4. Yükle. Cihaz Wi-Fi'ye bağlanınca kendiliğinden buluta bağlanır;
   başka bir şey girmeniz gerekmez. Mevcut ayarlar silinmez.

Kontrol: cihazın yerel panelinde Hızlı İşlemler > "Bulut bağlantısı" -> Durum: bağlı
Panel: $panel

Bu klasör cihaz şifresini içerir; başkalarıyla paylaşmayın.
"@
Set-Content (Join-Path $paket 'OKUBENI.txt') $oku -Encoding UTF8
Compress-Archive -Path "$paket\*" -DestinationPath "$paket.zip" -Force
Write-Host ''
Write-Host "  KURULUM TAMAM." -ForegroundColor Green
Bilgi "Panel adresi : $panel"
Bilgi "Cihaz bilgileri şu dosyada: $bilgiDosya"
Bilgi "Cihaza gönderilecek yazılım: $paket.zip"
