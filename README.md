**🇬🇧 English** | [🇹🇷 Türkçe](README.tr.md)

<img src="logo.png" alt="GM AirGuard" width="96" align="right">

# GM AirGuard

Software of the **Hassas Akıllı Ventilasyon Aygıtı (HAVA) v.2** project: the device firmware and the **GM AirGuard** apps.

An ESP32-based device that monitors air quality, temperature, humidity and light. It has its own web dashboard and can also be monitored and controlled **over the internet** through Google Firebase. Windows, Android and Linux apps are included.

*Developed by the student group "Geleceğin Mühendisleri" (Engineers of the Future).*

![Platform](https://img.shields.io/badge/ESP32-Arduino-00979D) ![Cloud](https://img.shields.io/badge/Firebase-Spark%20(free)-FFCA28) ![Version](https://img.shields.io/badge/firmware-v1.6.1-2DD4BF)

## ⬇️ Download the app

| | File | Installation |
|---|---|---|
| <img src="docs/logolar/android.svg" alt="Android" height="30" align="center"> &nbsp;**Android** | [**HavaMonitor-Android.apk**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Android_Indir/HavaMonitor-Android.apk) | [Step by step](0_Android_Indir) |
| <img src="docs/logolar/windows.svg" alt="Windows" height="26" align="center"> &nbsp;**Windows** | [**HavaMonitor-Windows-Kurulum.exe**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Windows_Indir/HavaMonitor-Windows-Kurulum.exe) | [Step by step](0_Windows_Indir) |
| <img src="docs/logolar/linux-tux.svg" alt="Linux" height="32" align="center"> &nbsp;**Linux** | [**HavaMonitor-Linux.AppImage**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Linux_Indir/HavaMonitor-Linux.AppImage) · [**HavaMonitor-Linux.tar.gz**](https://github.com/kivo-sudo/GM-AirGuard/raw/main/0_Linux_Indir/HavaMonitor-Linux.tar.gz) | [Step by step](0_Linux_Indir) |
| <picture><source media="(prefers-color-scheme: dark)" srcset="docs/logolar/apple-beyaz.svg"><img src="docs/logolar/apple.svg" alt="iPhone" height="28" align="center"></picture> &nbsp;**Browser / iPhone** | [hava-monitor.web.app](https://hava-monitor.web.app) | No installation needed |

> The apps' interface is currently in Turkish.

## Features

- **Sensors:** MQ-2 gas, DHT22 temperature/humidity, IR and LDR light sensors, combined into a single **danger index** (0–100).
- **Alerts:** 320x240 ILI9341 SPI TFT display, traffic-light LEDs and a buzzer on the device. **The apps warn you too:** when the air gets polluted or gas is detected, they show a flashing banner, play an alarm and send a notification that says what to do.
- **Local web dashboard:** live charts (live, 10 min – 1 year), settings, TFT layout editor and calibration.
- **Internet access:** password-protected login through Firebase. The cloud dashboard is identical to the local one.
- **Wireless updates:** CiftPulsar OTA (Wi-Fi + BLE).
- **Apps:** Windows (`.exe`), Android (`.apk`) and Linux (`.AppImage`, `.tar.gz`). They find the device automatically on the local network and use the cloud dashboard when you are away from home.

## Hardware (HAVA v.2)

| Position | Part | Size |
|---|---|---|
| Inside the case | Deneyap Kart | 63.50 × 25.40 mm |
| Inside the case | 2 × breadboard (joined) | 93.50 × 39.50 mm |
| Mounted on the outside of the case | MQ-2 gas and smoke sensor | Ø 20 mm |
| Mounted on the outside of the case | DHT22 temperature and humidity sensor | 15.00 × 12.50 mm |
| Mounted on the outside of the case | 2.8" TFT LCD (ILI9341, 320×240) | 68.50 × 50.00 mm |
| Mounted on the outside of the case | Red, yellow and green LEDs | Ø 5 mm each |
| Mounted on the outside of the case | IR receiver/emitter LED (flame detection) | Ø 5 mm |
| Mounted on the outside of the case | Buzzer | Ø 11 mm |
| Mounted on the outside of the case | LDR light sensor | 4.19 × 3.56 mm |

## Architecture

```
 ESP32 device ──(HTTPS)──▶ Firebase Realtime Database ◀──(HTTPS)── Phone / Computer
   │  /cihazlar/<id>  : status every 30 s                         https://<project>.web.app
   │  /tunel/<id>/q   : dashboard requests (e.g. GET /api/status)
   └─ /tunel/<id>/r   : device responses
```

Home routers block incoming connections, so the device **connects out** to Firebase by itself. The cloud dashboard reuses the device's own dashboard template. Its API calls are relayed to the device through Firebase, acting as a tunnel, so the local and cloud dashboards share the same code.

**Security:**
- Database rules allow reads and writes only from approved accounts.
- Risky actions are blocked from the cloud: factory reset, `.bin` upload, Wi-Fi scan and cloud settings.
- The device also keeps its own allow-list of permitted actions.

## Repository layout

| Folder | Contents |
|---|---|
| [`0_Android_Indir`](0_Android_Indir) | **Ready-to-install Android app (APK)** |
| [`0_Windows_Indir`](0_Windows_Indir) | **Ready-to-run Windows setup wizard** |
| [`0_Linux_Indir`](0_Linux_Indir) | **Linux package (Python 3)** |
| [`1_ESP32_Firmware/HavaMonitor`](1_ESP32_Firmware/HavaMonitor) | Arduino firmware (`HavaMonitor.ino`, `bulut.ino`, `ekran.ino`, `webpages.h`) |
| [`2_Bulut_Firebase`](2_Bulut_Firebase) | Cloud dashboard (`sablon/`), setup (`KURULUM.bat`) and user management (`KULLANICI.bat`) |
| [`3_Windows_Kaynak_Kod`](3_Windows_Kaynak_Kod) | Source code of the Windows app and its setup wizard (C#) |
| [`4_Android_Kaynak_Kod`](4_Android_Kaynak_Kod) | Source code of the Android app (Java, built without Gradle) |
| [`5_Linux_Kaynak_Kod`](5_Linux_Kaynak_Kod) | Source code of the Linux app (Python 3, standard library only) |
| [`KURULUM_REHBERI.html`](KURULUM_REHBERI.html) | Step-by-step installation guide (Turkish) |

## Quick start

### 1. Firmware

- **Arduino IDE** → board: **Deneyap Kart** (or **ESP32 Dev Module**)
- **Partition Scheme:** `Minimal SPIFFS (1.9MB APP with OTA)`. The firmware is about 1.4 MB, so the default partition is too small.
- **Libraries:** Adafruit GFX Library · Adafruit ILI9341 · Adafruit BusIO · DHT sensor library · Adafruit Unified Sensor · CiftPulsarOTA · ArduinoJson (v7)

> **Note:** On the generic ESP32 package, CiftPulsarOTA requires a 3.x core older than 3.3 (`collectHeaders` signature changed). On the **Deneyap Gelistirme Kartlari** (`2.0.1`) core it compiles as-is.

### 2. Cloud (Firebase)

1. Create a project in the [Firebase console](https://console.firebase.google.com).
2. Enable **Authentication → Email/Password**.
3. Create a **Realtime Database** in locked mode.
4. Run `2_Bulut_Firebase/KURULUM.bat`. The script:
   - publishes the dashboard,
   - uploads the security rules,
   - creates the device account,
   - writes the cloud credentials into the firmware (`bulut_ayar.h`, kept private).

To add or remove dashboard users, run `2_Bulut_Firebase/KULLANICI.bat`.

### 3. Building the apps (for developers)

```powershell
# Windows: app + setup wizard (.NET Framework 4 csc; nothing to download)
3_Windows_Kaynak_Kod\build.ps1
# Android (JDK 17 + Android SDK build-tools 34)
4_Android_Kaynak_Kod\build.ps1
# Linux tar.gz (on Windows)
5_Linux_Kaynak_Kod\build.ps1
```

```bash
# Linux tar.gz + AppImage (on Linux; requires python3, tar, mksquashfs, appimagetool)
bash 5_Linux_Kaynak_Kod/build-appimage.sh
```

Build outputs are written directly to `0_Windows_Indir`, `0_Android_Indir` and `0_Linux_Indir`.

## Dependencies

These lists also appear on GitHub's **Insights → Dependency graph** page: [`2_Bulut_Firebase/sablon/package.json`](2_Bulut_Firebase/sablon/package.json) for the web dashboard and [`.github/bagimliliklar.json`](.github/bagimliliklar.json) for the device firmware (submitted by a GitHub Actions workflow).

**Device firmware (install in the Arduino IDE)**

| Library | Used for | Source |
|---|---|---|
| Adafruit GFX Library | Drawing on the display | [adafruit/Adafruit-GFX-Library](https://github.com/adafruit/Adafruit-GFX-Library) |
| Adafruit ILI9341 | 2.8" TFT display | [adafruit/Adafruit_ILI9341](https://github.com/adafruit/Adafruit_ILI9341) |
| Adafruit BusIO | Display communication (SPI) | [adafruit/Adafruit_BusIO](https://github.com/adafruit/Adafruit_BusIO) |
| DHT sensor library | DHT22 temperature and humidity | [adafruit/DHT-sensor-library](https://github.com/adafruit/DHT-sensor-library) |
| Adafruit Unified Sensor | Required by the DHT library | [adafruit/Adafruit_Sensor](https://github.com/adafruit/Adafruit_Sensor) |
| ArduinoJson (v7) | Data exchange with the apps and the cloud | [bblanchon/ArduinoJson](https://github.com/bblanchon/ArduinoJson) |
| CiftPulsarOTA | Wireless updates over Wi-Fi and Bluetooth | [bcan77.github.io/ciftpulsar-ota](https://bcan77.github.io/ciftpulsar-ota/) |

Board package: **Deneyap Geliştirme Kartları 2.0.1**. Wi-Fi, the web server, mDNS, LittleFS and Preferences come with this package and need no separate install.

**Included in the repository (no install needed):** the QR code generator [nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) (MIT) and the [Montserrat](https://github.com/JulietaUla/Montserrat) font (SIL Open Font License 1.1).

**Web dashboard:** Firebase JavaScript SDK **10.14.1** (loaded from Google's servers when the page opens).

**Apps:** no external dependencies. Windows uses only .NET Framework 4 (built into Windows), Android only the Android platform libraries, and Linux only the Python 3 standard library.

## Private files

These files are excluded with `.gitignore` and **must never be shared**:

- `bulut_ayar.h`
- `bulut_ayarlar.json`
- `CIHAZ_BILGILERI.txt`
- the Android signing key (`keystore/`)

A template for `bulut_ayar.h` is provided: [`bulut_ayar.ornek.h`](1_ESP32_Firmware/HavaMonitor/bulut_ayar.ornek.h). The firmware still compiles without it; in that case the cloud credentials are entered on the device's `/bulut` page.

## Cost

The free Firebase **Spark** plan is enough:

- With the dashboard closed, the device uses about 0.3 GB per month.
- With the dashboard open, it uses about 20 MB per hour.
- The free limit is 10 GB per month.

## License

[MIT](LICENSE) © Geleceğin Mühendisleri - HAVAv2 Project Team

<sub>Logos: Tux by Larry Ewing (lewing@isc.tamu.edu) with The GIMP. The Android robot is reproduced from work created and shared by Google, used under the [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) license. Windows and Apple logos are trademarks of their respective owners and are used here only to show which platforms are supported. Logo files come from [Wikimedia Commons](https://commons.wikimedia.org).</sub>
