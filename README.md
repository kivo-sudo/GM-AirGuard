
# HAVA v2 — Internet Control & Air Quality Monitoring System

![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)
![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue.svg)
![Arduino IDE](https://img.shields.io/badge/Built%20with-Arduino%20IDE-00979D.svg)

An ESP32-based smart air quality, gas leak and environmental monitoring system featuring a 20x4 I2C LCD, multi-sensor fusion, a responsive local web dashboard, and dual-mode (WiFi + BLE) OTA firmware updates.

Developed by **Geleceğin Mühendisleri – HAVAv2 Project Team**.

---

## Key Features

- **Multi-Sensor Fusion & Danger Index (DI):** Combines the MQ-2 gas sensor, DHT11 temperature/humidity sensor, IR photodiode (flame flicker detection) and LDR ambient light sensor (with flashlight false-trigger filtering) into a predictive 0–100 Danger Index.
- **20x4 I2C LCD Interface:** Classic, Compact and Custom token-based layouts with automatic alarm alerts.
- **Modern Web Dashboard:** Real-time telemetry, multi-range historical charts (from a 5-second live ring buffer up to 365-day LittleFS backups), a WiFi setup wizard and a custom LCD editor.
- **Dual-Mode OTA Updates:** Wireless firmware updates over WiFi HTTP (`/update`) and Bluetooth Low Energy (CiftPulsar OTA).
- **Cross-Platform Clients:** Companion Windows and Android applications, available on the [Releases](../../releases) page.

---

## Hardware & Pinout (ESP32 Dev Module)

| Component | ESP32 Pin | Power | Notes |
| :--- | :--- | :--- | :--- |
| 20x4 I2C LCD | SDA → GPIO21, SCL → GPIO22 | 5V (VIN) | 5V needed for proper contrast. I2C address `0x27` or `0x3F` |
| MQ-2 Gas Sensor | AO → GPIO36, DO → GPIO0 | 5V | AO through a voltage divider (10kΩ top, 20kΩ to GND) to keep it below 3.3V |
| DHT11 Temp/Humidity | GPIO4 | 3.3V | |
| IR Photodiode | GPIO37 | 3.3V | Analog flame / IR level |
| LDR Light Sensor | GPIO38 | 3.3V | Ambient light and spike detection |
| Status LEDs | GPIO13 (Green), GPIO14 (Yellow), GPIO15 (Red) | — | Each with a 220Ω series resistor |
| Buzzer | GPIO12 | — | Audible warnings and alarms |

> **Note:** All ESP32 GPIOs are 3.3V logic. Never feed a 5V signal directly into an ESP32 input pin.

---

## Quick Start

1. **Flash the firmware**
   - Place `esp32_20x4_lcd.ino` and `webpages.h` **in the same folder** (the sketch uses `#include "webpages.h"`).
   - Open the `.ino` file in Arduino IDE, select **ESP32 Dev Module** as the board, and upload.
2. **Initial setup**
   - On first boot, connect to the `GasMon-Setup` WiFi hotspot (default password: `12345678`).
   - Open `http://192.168.4.1` in your browser.
3. **Configure & run**
   - Complete the 6-step setup wizard: connect to your WiFi network, calibrate sensor baselines and open the live dashboard.

> **Security tip:** Change the default hotspot password before deploying the device.

---

## Downloads (Android & Windows)

Pre-compiled `.apk` (Android) and `.exe` (Windows) packages are available on the [Releases](../../releases) page.

---

## Team

This project is developed and maintained by **Geleceğin Mühendisleri – HAVAv2 Project Team**.

---

## License

This project is licensed under the [MIT License](LICENSE).
A Turkish translation (for information only) is available in [LICENSE.tr.md](LICENSE.tr.md).

Copyright (c) 2026 Geleceğin Mühendisleri – HAVAv2 Project Team
