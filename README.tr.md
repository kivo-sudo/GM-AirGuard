[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

<img src="logo.png" alt="GM AirGuard" width="96" align="right">

# GM AirGuard

**Hassas Akıllı Ventilasyon Aygıtı (HAVA) v.2** projesinin yazılımları: cihaz yazılımı ve **GM AirGuard** uygulamaları.

ESP32 tabanlı hava kalitesi, sıcaklık, nem ve ışık izleme cihazı. Cihazın kendi web paneli var; Google Firebase üzerinden **internetten** de izlenip yönetilebilir. Windows, Android ve Linux uygulamaları da bulunur.

*Geleceğin Mühendisleri adlı öğrenci grubu tarafından yapılmıştır.*

![Platform](https://img.shields.io/badge/ESP32-Arduino-00979D) ![Bulut](https://img.shields.io/badge/Firebase-Spark%20(ücretsiz)-FFCA28) ![Sürüm](https://img.shields.io/badge/firmware-v1.6.1-2DD4BF)

## ⬇️ Uygulamayı indir

| | Dosya | Kurulum |
|---|---|---|
| <img src="docs/logolar/android.svg" alt="Android" height="30" align="center"> &nbsp;**Android** | [**HavaMonitor-Android.apk**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Android_Indir/HavaMonitor-Android.apk) | [Adım adım](0_Android_Indir/README.tr.md) |
| <img src="docs/logolar/windows.svg" alt="Windows" height="26" align="center"> &nbsp;**Windows** | [**HavaMonitor-Windows-Kurulum.exe**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Windows_Indir/HavaMonitor-Windows-Kurulum.exe) | [Adım adım](0_Windows_Indir/README.tr.md) |
| <img src="docs/logolar/linux-tux.svg" alt="Linux" height="32" align="center"> &nbsp;**Linux** | [**HavaMonitor-Linux.AppImage**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Linux_Indir/HavaMonitor-Linux.AppImage) · [**HavaMonitor-Linux.tar.gz**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Linux_Indir/HavaMonitor-Linux.tar.gz) | [Adım adım](0_Linux_Indir/README.tr.md) |
| <picture><source media="(prefers-color-scheme: dark)" srcset="docs/logolar/apple-beyaz.svg"><img src="docs/logolar/apple.svg" alt="iPhone" height="28" align="center"></picture> &nbsp;**Tarayıcı / iPhone** | [hava-monitor.web.app](https://hava-monitor.web.app) | Kurulum gerekmez |

## Özellikler

- **Sensörler:** MQ-2 gaz, DHT22 sıcaklık/nem, IR ve LDR ışık sensörleri; birleşik **tehlike endeksi** (0–100)
- **Uyarı:** Cihazda 320x240 ILI9341 SPI TFT ekran, trafik ışığı LED'leri ve buzzer var. **Uygulamalar da uyarır:** hava kirlendiğinde veya gaz algılandığında yanıp sönen şerit gösterir, sesli alarm çalar ve ne yapılacağını söyleyen bir bildirim gönderir.
- **Yerel web paneli:** canlı grafikler (canlı, 10 dk – 1 yıl), ayarlar, ekran düzenleyici, kalibrasyon
- **İnternetten erişim:** Firebase üzerinden şifreli giriş; yerel panelin birebir aynısı
- **Kablosuz güncelleme:** CiftPulsar OTA (Wi-Fi + BLE)
- **Uygulamalar:** Windows (`.exe`), Android (`.apk`) ve Linux (`.AppImage`, `.tar.gz`); yerel ağda cihazı otomatik bulur, dışarıdayken bulut paneline bağlanır

## Donanım (HAVA v.2)

| Konum | Parça | Ölçü |
|---|---|---|
| Kutu içi | Deneyap Kart | 63,50 × 25,40 mm |
| Kutu içi | 2 × breadboard (birbirine bağlı) | 93,50 × 39,50 mm |
| Kutu dışı | MQ-2 gaz ve duman sensörü | Ø 20 mm |
| Kutu dışı | DHT22 sıcaklık ve nem sensörü | 15,00 × 12,50 mm |
| Kutu dışı | 2,8" TFT LCD ekran (ILI9341, 320×240) | 68,50 × 50,00 mm |
| Kutu dışı | Kırmızı, sarı ve yeşil LED | Ø 5 mm (her biri) |
| Kutu dışı | IR alıcı/verici LED (alev algılama) | Ø 5 mm |
| Kutu dışı | Buzzer | Ø 11 mm |
| Kutu dışı | LDR ışık sensörü | 4,19 × 3,56 mm |

## Mimari

```
 ESP32 cihaz ──(HTTPS)──▶ Firebase Realtime Database ◀──(HTTPS)── Telefon / Bilgisayar
   │  /cihazlar/<id>  : 30 sn'de bir durum                         https://<proje>.web.app
   │  /tunel/<id>/q   : panelin istekleri (ör. GET /api/status)
   └─ /tunel/<id>/r   : cihazın yanıtları
```

Ev modemi dışarıdan bağlantıya izin vermediği için cihaz Firebase'e **kendisi bağlanır**. Bulut paneli, cihazın yerel panel şablonunu kullanır; API çağrıları Firebase üzerinden cihaza iletilir (bir tür tünel). Böylece yerel ve bulut paneli için ayrı kod gerekmez.

**Güvenlik:** Veritabanı kuralları yalnızca izin verilen hesaplara okuma/yazma izni verir. Fabrika ayarı, `.bin` yükleme, Wi-Fi tarama ve bulut ayarları gibi riskli işlemler buluttan engellenir; cihaz tarafında da ayrıca izin listesi vardır.

## Klasör yapısı

| Klasör | İçerik |
|---|---|
| [`0_Android_Indir`](0_Android_Indir/README.tr.md) | **Hazır Android uygulaması (APK)** |
| [`0_Windows_Indir`](0_Windows_Indir/README.tr.md) | **Hazır Windows kurulum sihirbazı** |
| [`0_Linux_Indir`](0_Linux_Indir/README.tr.md) | **Linux paketi (Python 3)** |
| [`1_ESP32_Firmware/HavaMonitor`](1_ESP32_Firmware/HavaMonitor) | Arduino firmware'i (`HavaMonitor.ino`, `bulut.ino`, `ekran.ino`, `webpages.h`) |
| [`2_Bulut_Firebase`](2_Bulut_Firebase) | Bulut paneli (`sablon/`), kurulum (`KURULUM.bat`) ve kullanıcı yönetimi (`KULLANICI.bat`) |
| [`3_Windows_Kaynak_Kod`](3_Windows_Kaynak_Kod/README.tr.md) | Windows uygulaması ve kurulum sihirbazının kaynak kodu (C#) |
| [`4_Android_Kaynak_Kod`](4_Android_Kaynak_Kod/README.tr.md) | Android uygulamasının kaynak kodu (Java, Gradle'sız derleme) |
| [`5_Linux_Kaynak_Kod`](5_Linux_Kaynak_Kod/README.tr.md) | Linux uygulamasının kaynak kodu (Python 3, yalnızca standart kütüphane) |
| [`KURULUM_REHBERI.html`](KURULUM_REHBERI.html) | Adım adım Türkçe kurulum rehberi |

## Hızlı başlangıç

### 1. Firmware

- **Arduino IDE** → kart: **Deneyap Kart** (veya **ESP32 Dev Module**)
- **Partition Scheme:** `Minimal SPIFFS (1.9MB APP with OTA)`. Firmware yaklaşık 1,4 MB; varsayılan bölüm yetmez.
- **Kütüphaneler:** Adafruit GFX Library · Adafruit ILI9341 · Adafruit BusIO · DHT sensor library · Adafruit Unified Sensor · CiftPulsarOTA · ArduinoJson (v7)

> **Not:** Genel ESP32 çekirdeğinde CiftPulsarOTA için 3.3 öncesi bir 3.x sürümü gerekir (`collectHeaders` imzası değişti). **Deneyap Geliştirme Kartları (`2.0.1`)** paketinde doğrudan derlenir.

### 2. Bulut (Firebase)

1. [Firebase konsolunda](https://console.firebase.google.com) bir proje oluşturun.
2. **Authentication → E-posta/Şifre**'yi etkinleştirin.
3. **Realtime Database**'i oluşturun (kilitli mod).
4. `2_Bulut_Firebase/KURULUM.bat` dosyasını çalıştırın. Betik:
   - paneli yayınlar,
   - güvenlik kurallarını yükler,
   - cihaz hesabını oluşturur,
   - bulut bilgilerini firmware'e yazar (`bulut_ayar.h`, gizli).

Panele başka kişi eklemek veya birini çıkarmak için `2_Bulut_Firebase/KULLANICI.bat` dosyasını çalıştırın.

### 3. Uygulamaları derlemek (geliştiriciler için)

```powershell
# Windows: uygulama + kurulum sihirbazı (.NET Framework 4 csc; indirme gerekmez)
3_Windows_Kaynak_Kod\build.ps1
# Android (JDK 17 + Android SDK build-tools 34)
4_Android_Kaynak_Kod\build.ps1
# Linux tar.gz (Windows'ta)
5_Linux_Kaynak_Kod\build.ps1
```

```bash
# Linux tar.gz + AppImage (Linux'ta; python3, tar, mksquashfs, appimagetool gerekir)
bash 5_Linux_Kaynak_Kod/build-appimage.sh
```

Çıktılar doğrudan `0_Windows_Indir`, `0_Android_Indir` ve `0_Linux_Indir` klasörlerine yazılır.

## Bağımlılıklar

Bu listeler GitHub'ın **Insights → Dependency graph** (Bağımlılıklar) sayfasında da görünür: web paneli için [`2_Bulut_Firebase/sablon/package.json`](2_Bulut_Firebase/sablon/package.json), cihaz yazılımı için [`.github/bagimliliklar.json`](.github/bagimliliklar.json) (GitHub Actions ile bildirilir).

**Cihaz yazılımı (Arduino IDE'de kurulmalı)**

| Kütüphane | Ne için | Kaynak |
|---|---|---|
| Adafruit GFX Library | Ekran çizimi | [adafruit/Adafruit-GFX-Library](https://github.com/adafruit/Adafruit-GFX-Library) |
| Adafruit ILI9341 | 2,8" TFT ekran | [adafruit/Adafruit_ILI9341](https://github.com/adafruit/Adafruit_ILI9341) |
| Adafruit BusIO | Ekran haberleşmesi (SPI) | [adafruit/Adafruit_BusIO](https://github.com/adafruit/Adafruit_BusIO) |
| DHT sensor library | DHT22 sıcaklık-nem | [adafruit/DHT-sensor-library](https://github.com/adafruit/DHT-sensor-library) |
| Adafruit Unified Sensor | DHT kütüphanesinin gerektirdiği | [adafruit/Adafruit_Sensor](https://github.com/adafruit/Adafruit_Sensor) |
| ArduinoJson (v7) | Uygulama ve bulutla veri alışverişi | [bblanchon/ArduinoJson](https://github.com/bblanchon/ArduinoJson) |
| CiftPulsarOTA | Wi-Fi + Bluetooth ile kablosuz güncelleme | [bcan77.github.io/ciftpulsar-ota](https://bcan77.github.io/ciftpulsar-ota/) |

Kart paketi: **Deneyap Geliştirme Kartları 2.0.1**. Wi-Fi, web sunucusu, mDNS, LittleFS ve Preferences bu paketle gelir, ayrıca kurulmaz.

**Projenin içinde hazır gelenler (kurulum gerekmez):** QR kod üretici [nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) (MIT) ve [Montserrat](https://github.com/JulietaUla/Montserrat) yazı tipi (SIL Open Font License 1.1).

**Web paneli:** Firebase JavaScript SDK **10.14.1** (sayfa açılırken Google'ın sunucusundan yüklenir).

**Uygulamalar:** dış bağımlılık yok. Windows yalnızca .NET Framework 4 (Windows'ta hazır), Android yalnızca Android'in kendi kütüphaneleri, Linux yalnızca Python 3 standart kütüphanesi kullanır.

## Gizli dosyalar

Şu dosyalar `.gitignore` ile depo dışında tutulur ve **asla paylaşılmamalıdır**:

- `bulut_ayar.h`
- `bulut_ayarlar.json`
- `CIHAZ_BILGILERI.txt`
- Android imza anahtarı (`keystore/`)

`bulut_ayar.h` için şablon: [`bulut_ayar.ornek.h`](1_ESP32_Firmware/HavaMonitor/bulut_ayar.ornek.h). Dosya yoksa firmware yine derlenir; bulut bilgileri cihazın `/bulut` sayfasından girilir.

## Maliyet

Firebase'in ücretsiz **Spark** planı yeterlidir:

- Panel kapalıyken cihaz ayda yaklaşık 0,3 GB veri kullanır.
- Panel açıkken saatte yaklaşık 20 MB kullanılır.
- Ücretsiz sınır ayda 10 GB'dır.

## Lisans

[MIT](LICENSE) © Geleceğin Mühendisleri - HAVAv2 Project Team

<sub>Logolar: Tux, Larry Ewing (lewing@isc.tamu.edu) tarafından The GIMP ile çizilmiştir. Android robotu, Google'ın oluşturup paylaştığı çalışmadan [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) lisansıyla alınmıştır. Windows ve Apple logoları sahiplerinin ticari markalarıdır ve yalnızca desteklenen platformları göstermek için kullanılmıştır. Logo dosyaları [Wikimedia Commons](https://commons.wikimedia.org)'tan alınmıştır.</sub>
