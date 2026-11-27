# Hava Monitörü

ESP32 tabanlı hava kalitesi, sıcaklık, nem ve ışık izleme cihazı. Cihazın kendi web paneli var; Google Firebase üzerinden **internetten** de izlenip yönetilebilir. Windows ve Android uygulamaları da bulunur.

![Platform](https://img.shields.io/badge/ESP32-Arduino-00979D) ![Bulut](https://img.shields.io/badge/Firebase-Spark%20(ücretsiz)-FFCA28) ![Sürüm](https://img.shields.io/badge/firmware-v1.4.0-38E8FF)

## Özellikler

- **Sensörler:** MQ-2 gaz, DHT11 sıcaklık/nem, IR ve LDR ışık sensörleri; birleşik **tehlike endeksi** (0–100)
- **Uyarı:** 20x4 LCD, trafik ışığı LED'leri, buzzer
- **Yerel web paneli:** canlı grafikler (5 dk – 1 yıl), ayarlar, LCD düzenleyici, kalibrasyon
- **İnternetten erişim:** Firebase üzerinden şifreli giriş; yerel panelin birebir aynısı
- **Kablosuz güncelleme:** CiftPulsar OTA (Wi-Fi + BLE)
- **Uygulamalar:** Windows (`.exe`) ve Android (`.apk`); yerel ağda cihazı otomatik bulur, dışarıdayken bulut paneline bağlanır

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
| [`1_ESP32_Firmware/HavaMonitor`](1_ESP32_Firmware/HavaMonitor) | Arduino firmware'i (`HavaMonitor.ino`, `bulut.ino`, `webpages.h`) |
| [`2_Bulut_Firebase`](2_Bulut_Firebase) | Bulut paneli (`sablon/`), kurulum (`KURULUM.bat`) ve kullanıcı yönetimi (`KULLANICI.bat`) |
| [`3_Windows_EXE/kaynak`](3_Windows_EXE/kaynak) | Windows uygulaması (C#, ek bağımlılık yok) |
| [`4_Android_APK/kaynak`](4_Android_APK/kaynak) | Android uygulaması (Java, Gradle'sız derleme) |
| [`KURULUM_REHBERI.html`](KURULUM_REHBERI.html) | Adım adım Türkçe kurulum rehberi |

## Hızlı başlangıç

### 1. Firmware

- **Arduino IDE** → kart: **ESP32 Dev Module**
- **Partition Scheme:** `Minimal SPIFFS (1.9MB APP with OTA)`. Firmware yaklaşık 1,4 MB; varsayılan bölüm yetmez.
- **Kütüphaneler:** LiquidCrystal I2C · DHT sensor library · Adafruit Unified Sensor · CiftPulsarOTA · ArduinoJson (v7)

> **Not:** CiftPulsarOTA kütüphanesi ESP32 Arduino çekirdeğinin 3.3 ve 4.0 sürümleriyle derlenmiyor (`collectHeaders` imzası değişti). Daha eski bir 3.x çekirdek kullanın.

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

### 3. Uygulamalar

```powershell
# Windows (.NET Framework 4 csc ile; indirme gerekmez)
3_Windows_EXE\kaynak\build.ps1
# Android (JDK 17 + Android SDK build-tools 34)
4_Android_APK\kaynak\build.ps1
```

Derlenmiş `.exe` ve `.apk` dosyaları Releases bölümünde yayınlanır.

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
