# =====================================================================
#  Hava Monitörü - panel kullanıcısı ekle / sil / listele
#  Çift tıklama: KULLANICI.bat
#  (Önce KURULUM.bat bir kez çalıştırılmış olmalı.)
#
#  Panel girişi güvenlik kurallarıyla korunur: yalnızca listede olan hesaplar
#  cihaz verilerini görebilir. Bu betik hesabı oluşturur VE kurallara ekler.
# =====================================================================
$ErrorActionPreference = 'Stop'
$kok = $PSScriptRoot
$kayitDosya = Join-Path $kok 'bulut_ayarlar.json'
$env:FIREPIT_VERSION = '1'

function Bilgi($t) { Write-Host "  $t" }
function Uyari($t) { Write-Host "  ! $t" -ForegroundColor Yellow }

if (-not (Test-Path $kayitDosya)) { throw 'Önce KURULUM.bat çalıştırılmalı (bulut_ayarlar.json bulunamadı).' }
$k = Get-Content $kayitDosya -Raw -Encoding UTF8 | ConvertFrom-Json
$ek = @()
if ($k.PSObject.Properties.Name -contains 'ekKullanicilar' -and $k.ekKullanicilar) { $ek = @($k.ekKullanicilar) }

$fb = @((Join-Path $kok 'araclar\firebase.exe'), "$env:USERPROFILE\firebase-tools\firebase.exe") |
      Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $fb) { throw 'Firebase aracı bulunamadı. Önce KURULUM.bat çalıştırın.' }

function Listele {
    Write-Host ''
    Write-Host "  Panele girebilen hesaplar ($($k.projectId)):" -ForegroundColor Cyan
    Bilgi "  1. $($k.sahipEmail)  (ana hesap)"
    $i = 2
    foreach ($u in $ek) { Bilgi "  $i. $($u.email)"; $i++ }
}

function Hesap([string]$email, [string]$sifre) {
    $govde = @{ email = $email; password = $sifre; returnSecureToken = $true } | ConvertTo-Json
    try {
        return (Invoke-RestMethod -Method Post -ContentType 'application/json' -Body $govde `
            -Uri "https://identitytoolkit.googleapis.com/v1/accounts:signUp?key=$($k.apiKey)").localId
    } catch {
        $msg = ''; try { $msg = (($_.ErrorDetails.Message | ConvertFrom-Json).error.message) } catch { $msg = $_.Exception.Message }
        if ($msg -notmatch 'EMAIL_EXISTS') {
            if ($msg -match 'WEAK_PASSWORD') { throw 'Şifre en az 6 karakter olmalı.' }
            throw "Hesap oluşturulamadı: $msg"
        }
    }
    try {
        return (Invoke-RestMethod -Method Post -ContentType 'application/json' -Body $govde `
            -Uri "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=$($k.apiKey)").localId
    } catch { throw "$email zaten kayıtlı ama şifre farklı. O hesabın mevcut şifresini girin." }
}

function SifreSor {
    while ($true) {
        $a = Read-Host '  Şifre (en az 6 karakter)' -AsSecureString
        $b = Read-Host '  Şifre (tekrar)' -AsSecureString
        $pa = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($a))
        $pb = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($b))
        if ($pa -ne $pb) { Uyari 'Şifreler aynı değil.'; continue }
        if ($pa.Length -lt 6) { Uyari 'Şifre en az 6 karakter olmalı.'; continue }
        return $pa
    }
}

function Yayinla {
    $uidler = @($k.sahipUid, $k.cihazUid) + @($ek | ForEach-Object { $_.uid })
    $yayin = Join-Path $kok 'yayin'
    & (Join-Path $kok 'panel-olustur.ps1') -Cikti $yayin -IzinliUid $uidler -FirebaseConfig @{
        apiKey = $k.apiKey; authDomain = $k.authDomain; databaseURL = $k.databaseURL; projectId = $k.projectId } | Out-Null
    Push-Location $yayin
    try {
        $ErrorActionPreference = 'Continue'
        & $fb deploy --only database --project $k.projectId --non-interactive
        $kod = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        if ($kod) { throw 'Güvenlik kuralları yüklenemedi. (Google girişi gerekiyorsa KURULUM.bat çalıştırın.)' }
    } finally { Pop-Location }
}

function Kaydet {
    $o = [ordered]@{}
    foreach ($p in $k.PSObject.Properties) { if ($p.Name -ne 'ekKullanicilar') { $o[$p.Name] = $p.Value } }
    $o['ekKullanicilar'] = @($ek)
    $o | ConvertTo-Json -Depth 4 | Set-Content $kayitDosya -Encoding UTF8
}

Listele
Write-Host ''
Bilgi '[E] Kullanıcı ekle    [S] Kullanıcı sil    [Ç] Çıkış'
$secim = (Read-Host '  Seçiminiz').Trim().ToUpper()

if ($secim -eq 'E') {
    do { $email = (Read-Host '  Yeni kullanıcının e-postası').Trim() } while ($email -notmatch '^[^@\s]+@[^@\s]+\.[^@\s]+$')
    if ($email -eq $k.sahipEmail -or ($ek | Where-Object { $_.email -eq $email })) { Uyari 'Bu hesap zaten listede.'; exit }
    Bilgi 'Bu kişinin panele girerken kullanacağı şifreyi belirleyin:'
    $uid = Hesap $email (SifreSor)
    $ek = @($ek) + [pscustomobject]@{ email = $email; uid = $uid }
    Yayinla
    Kaydet
    Write-Host ''
    Write-Host "  EKLENDİ: $email artık https://$($k.projectId).web.app adresine girebilir." -ForegroundColor Green
    Bilgi 'E-posta ve şifreyi kişiye kendiniz iletin.'
}
elseif ($secim -eq 'S') {
    if ($ek.Count -eq 0) { Uyari 'Silinecek ek kullanıcı yok (ana hesap silinemez).'; exit }
    $n = Read-Host '  Silinecek kullanıcının numarası (2 ve sonrası)'
    if ($n -notmatch '^\d+$' -or [int]$n -lt 2 -or [int]$n -gt $ek.Count + 1) { Uyari 'Geçersiz numara.'; exit }
    $sil = $ek[[int]$n - 2]
    $c = Read-Host "  $($sil.email) panel erişimi kaldırılsın mı? (E/h)"
    if ($c -notmatch '^[eEyY]') { exit }
    $ek = @($ek | Where-Object { $_.uid -ne $sil.uid })
    Yayinla
    Kaydet
    Write-Host ''
    Write-Host "  KALDIRILDI: $($sil.email) artık cihaz verilerini göremez." -ForegroundColor Green
    Bilgi ('Hesabı tamamen silmek isterseniz: Firebase konsolu > Authentication > Kullanıcılar. ' +
           "https://console.firebase.google.com/project/$($k.projectId)/authentication/users")
}
