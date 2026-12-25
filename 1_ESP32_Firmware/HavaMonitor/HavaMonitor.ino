// ESP32 (Deneyap Kart) + 320x240 ILI9341 SPI TFT + MQ-2 Gas Sensor + Traffic LEDs
// Firmware: first-boot step-by-step setup portal, calibration, run mode with
// selectable TFT layout (classic / compact / custom) + modern web dashboard.
// OTA: CiftPulsar dual-mode (WiFi HTTP + BLE) + automatic version check against
//      https://mth.tc/havaguncel (redirects to the CiftPulsar release page).
//
// BULUT: bulut.ino -> Google Firebase üzerinden internetten izleme/kontrol.
//   Ayarlar: http://<cihaz-ip>/bulut  (kurulum: KURULUM_REHBERI.html)
//
// Sketch files: HavaMonitor.ino + bulut.ino + ekran.ino + fonts_montserrat.h +
// qrcodegen.h + qrcodegen.c + webpages.h (HTML/CSS live in webpages.h; Arduino's
// sketch preprocessor corrupts huge raw strings inside .ino files).
//
// Board: Deneyap Kart in Arduino IDE (Minimal SPIFFS 1.9MB APP with OTA)
// Libraries required:
//   "Adafruit GFX Library" + "Adafruit ILI9341" + "Adafruit BusIO"
//   "DHT sensor library" by Adafruit + "Adafruit Unified Sensor"
//   "CiftPulsarOTA" by Bilgin Demir CAN (bcan77) - WiFi + BLE OTA receiver
//   "ArduinoJson" by Benoit Blanchon (v7) - bulut bağlantısı
//   (built-in: SPI, WiFi, WebServer, DNSServer, Preferences, ESPmDNS, HTTPClient, Update)
//
// OTA usage:
//   WiFi (all browsers): http://<ESP_IP>/update  OR  https://bcan77.github.io/ciftpulsar-ota/
//   BLE  (Chrome/Edge):  https://bcan77.github.io/ciftpulsar-ota/ -> BLE tab -> CiftPulsar-...
//
// Wiring on Base Deneyap Kart:
//   ILI9341 320x240 SPI TFT (display only - touch & SD pins not connected):
//     TFT VCC / LED -> 3V3 (or 5V VCC if module regulator / open J1 is used)
//     TFT GND       -> GND
//     TFT SCK/CLK   -> D5   (GPIO 19)
//     TFT MOSI/SDI  -> D7   (GPIO 5)
//     TFT MISO/SDO  -> D6   (GPIO 18, optional for display-only)
//     TFT CS        -> D1   (GPIO 22)
//     TFT DC/RS     -> DAC1 (GPIO 25)
//     TFT RST/RESET -> DAC2 (GPIO 26)
//
//   Sensors / LEDs / Buzzer (UNCHANGED):
//     MQ-2 VCC -> 5V (VIN), GND -> GND, AO -> A0 (GPIO 36 via divider), DO -> D0 (GPIO 23)
//     IR photodiode -> A1 (GPIO 39), LDR -> A2 (GPIO 34)
//     RED LED -> D15 (GPIO 27), YELLOW LED -> D14 (GPIO 14), GREEN LED -> D13 (GPIO 12)
//     BUZZER -> D12 (GPIO 13)
//     DHT22 VCC -> 3V3, GND -> GND, DATA -> D4 (GPIO 21)
//
//   WARNING: MQ-2 AO can output up to 5V. ESP32 ADC max is 3.3V!
//   Use a voltage divider (e.g. 10k + 20k) on AO, or you WILL damage the ESP32.
//   Simplest divider: MQ2-AO -- 10k -- ESP32-A0 -- 20k -- GND
//
// TFT layouts (320x240, Turkish, screen type picked in setup step 4, changeable later):
//   Klasik   : Danger Index hero card + Temp/Hum + live gas sparkline + IR/LDR/Buzzer
//   Kompakt  : High-contrast 3 metric tiles + full-width status banner + gas bar
//   Ozel     : 4 custom token cards edited from the web panel (/api/lcd)
//
// First-boot flow:
//   1. Flash -> AP "GasMon-Setup" (pass "12345678"), TFT shows join info.
//   2. Join, open http://192.168.4.1 -> wizard (6 steps).
//   3. Device joins WiFi, warms up + calibrates baseline, checks sensors, runs.
//   4. Dashboard at DHCP IP (or gasmon.local). WiFi fails -> fallback AP.
//
// Serial keys @115200: 'b' toggle buzzer, '1' buzzer ON, '0' buzzer OFF,
//                       'r' reboot, 'w' factory reset (wipe WiFi/settings).

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "fonts_montserrat.h"
#include "qrcodegen.h"
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <LittleFS.h>
#include <CiftPulsarOTA.h>
#include <CiftPulsarOTA_BLE.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>   // "ArduinoJson" by Benoit Blanchon (v7) - bulut.ino kullanır
#include "webpages.h"
#include "dil_eslesme.h"   // /i18n.js (TR/EN) + iki aşamalı doğrulama sayfası
// Bölüm (Partition) ayarı denetimi: yazılım ~1,45 MB; varsayılan ayar yalnızca 1,25 MB yer
// verir ve IDE anlaşılmaz "Sketch too big" hatası verir. OTA (kablosuz güncelleme) için de
// iki uygulama alanı gerekir. Yeni Deneyap/ESP32 paketleri seçili ayarı bildirir; eskileri
// bildirmez, o zaman bu denetim sessizce atlanır.
#if defined(ARDUINO_PARTITION_default) || defined(ARDUINO_PARTITION_defaultffat) || \
    defined(ARDUINO_PARTITION_minimal) || defined(ARDUINO_PARTITION_noota_3g) || \
    defined(ARDUINO_PARTITION_noota_3gffat)
#error "Hafiza ayari kucuk. Araclar > Partition Scheme > 'Minimal SPIFFS (1.9MB APP with OTA)' secip tekrar yukleyin. / Tools > Partition Scheme > 'Minimal SPIFFS (1.9MB APP with OTA)'"
#elif defined(ARDUINO_PARTITION_huge_app) || defined(ARDUINO_PARTITION_no_ota) || defined(ARDUINO_PARTITION_noota_ffat)
#error "Bu ayar kablosuz guncellemeyi (OTA) bozar. Araclar > Partition Scheme > 'Minimal SPIFFS (1.9MB APP with OTA)' secin. / Tools > Partition Scheme > 'Minimal SPIFFS (1.9MB APP with OTA)'"
#endif

// KURULUM.bat bulut_ayar.h dosyasını üretir (gizli; depoya eklenmez).
// Dosya yoksa bulut bilgileri cihazın /bulut sayfasından girilir.
#if __has_include("bulut_ayar.h")
#include "bulut_ayar.h"
#else
#define BULUT_API_KEY ""
#define BULUT_DB_URL  ""
#define BULUT_EMAIL   ""
#define BULUT_SIFRE   ""
#endif

// --- 320x240 ILI9341 TFT Pinleri (Base Deneyap Kart bos SPI + GPIO pinleri) ---
#define TFT_SCLK 19  // Deneyap D5 (SCK)
#define TFT_MOSI 5   // Deneyap D7 (MOSI)
#define TFT_MISO 18  // Deneyap D6 (MISO, yalnizca ekran icin istege bagli)
#define TFT_CS   22  // Deneyap D1
#define TFT_DC   25  // Deneyap DAC1
#define TFT_RST  26  // Deneyap DAC2

// --- Pinler (direkt, aynı kalacak) ---  *** SAKIN DEĞİŞTİRME!!!!!!! ***
#define AO A0   // MQ-2 AO -> A0
#define D0 D0   // MQ-2 DO -> D0
#define D13 D13  // yesil LED
#define D14 D14 // sarı LED
#define D15 D15  // kırmızı LED
#define D12 D12  // buzzer (defined as-is per wiring)
#define D4 D4    // DHT22 DATA (defined as-is per wiring)
#define IR_PIN A1   // generic IR photodiode (analog level) -> A1
#define LDR_PIN A2  // LDR module (bright = HIGH ADC on this wiring) -> A2

// Generic ESP32 core 3.x fallback constants (Deneyap Kart defines all of these in pins_arduino.h)
#if !defined(ARDUINO_DYDK) && !defined(ARDUINO_DYDK1A) && !defined(ARDUINO_DYDK1Av2) && !defined(ARDUINO_DYDKv2) && !defined(ARDUINO_DYDKG)
static const uint8_t D0 = 0;
static const uint8_t D4 = 4;
static const uint8_t D12 = 12;
static const uint8_t D13 = 13;
static const uint8_t D14 = 14;
static const uint8_t D15 = 15;
static const uint8_t A1 = 37;
static const uint8_t A2 = 38;
#endif
#define DHTTYPE DHT22
DHT dht(D4, DHTTYPE);


// LED logic: HIGH = ON (LED + resistor to GND). Set to 0 if you wired to VCC.
#define LED_ON HIGH
#define LED_OFF LOW

// ---------- Firmware / constants ----------
#define FIRMWARE_VERSION "1.7.2"
static const char* DEFAULT_UPDATE_URL = "https://mth.tc/havaguncel";
static const char* OTA_PORTAL_URL = "https://bcan77.github.io/ciftpulsar-ota/";
static const char* AP_SSID = "GasMon-Setup";
static const char* AP_PASS = "12345678";      // min 8 chars; shown on LCD
static const IPAddress AP_IP(192, 168, 4, 1);
static const int STA_TIMEOUT_SEC = 20;
static const int HIST_N = 240;                // 5s raw ring: 20 min (covers 10m range)
static const unsigned long HIST_INTERVAL_MS = 5000;
static const unsigned long INFO_ROTATE_MS = 15000;  // TFT bottom-row rotation
// Long-range history tiers (runtime-relative, RAM rings + LittleFS backup)
static const int MIN_N = 1440;   // 1-min avg ring: up to 24h  (1h/12h/1d ranges)
static const int HR_N = 720;     // 1-hour avg ring: up to 30d (7d/30d ranges)
static const int DAY_N = 365;    // 1-day avg ring: up to 365d (365d/all ranges)
static const int AP_CHANNEL = 1; // fixed AP channel for reliable joins
static const int AP_MAXCONN = 4;

// ---------- Persisted config (NVS) ----------
String cfgName = "HAVA_N21.11-01";
String cfgSsid = "";
String cfgPass = "";
int cfgWarnDelta = 400;     // AO above baseline -> WARN
int cfgAlarmDelta = 800;    // AO above baseline -> ALARM
int cfgWarmupSec = 15;      // 0..120
bool cfgBuzzer = false;
bool cfgDone = false;       // true once setup wizard saved
String cfgUpdateUrl = DEFAULT_UPDATE_URL;  // version endpoint; "off" = disabled
int cfgUi = 0;              // 0 = classic menu, 1 = compact info, 2 = custom editor
// IR (A1) + LDR (A2) calibration bases + deltas (bright=high LDR wiring)
int cfgIrBase = 1200;
int cfgIrWarnD = 400;
int cfgIrAlarmD = 800;
int cfgLdrBase = 1500;
int cfgLdrWarnD = 500;
int cfgLdrAlarmD = 900;
// Custom 4x20 LCD rows (token strings, max 20 chars each after expansion handled at draw)
String cfgLcd0 = "T:{TEMP} H:{HUM}";
String cfgLcd1 = "G:{AO} DI:{DI}";
String cfgLcd2 = "IR:{IR} L:{LDR}";
String cfgLcd3 = "{STATUS} {IP}";
// Integrations (WIP placeholder: stored, NOT connected yet)
String cfgMqttHost = "";
int cfgMqttPort = 1883;
String cfgMqttUser = "";
bool cfgHaDisc = false;

// ---------- Runtime state ----------
enum DeviceMode { MODE_SETUP, MODE_STA, MODE_FALLBACK };
DeviceMode devMode = MODE_SETUP;
bool dnsActive = false;

int MQ2_BASELINE = 0;
int MQ2_WARN_RAW = 1000;
int MQ2_ALARM_RAW = 1600;
int IR_BASE = 1200, IR_WARN_RAW = 1600, IR_ALARM_RAW = 2000;
int LDR_BASE = 1500, LDR_WARN_RAW = 2000, LDR_ALARM_RAW = 2400;

float dhtTempC = NAN;
float dhtHum = NAN;
bool dhtOK = false;
bool mqOK = true;
String mqFault = "";

int lastAO = 0;
float lastVolts = 0;
int lastPct = 0;
int lastD0 = HIGH;
int level = 0;              // 0=clean 1=warn 2=alarm
bool buzzerEnabled = false;
// IR + LDR + Danger Index state
int lastIR = 0, lastLDR = 0;
float irEMA = -1, ldrEMA = -1;
float irFlicker = 0;        // variance of recent IR (flame flicker 1-15Hz vs steady sun)
int irWin[10]; int irWinN = 0;
float lastTempC = NAN;      // for temp-rise cross-check
unsigned long flashFoolUntil = 0;  // LDR flashlight-spike freeze window
bool flashFool = false;
int dangerIdx = 0;          // 0..100 gas-leak-predictive index
int diLevel = 0;            // DI-derived 0/1/2
float gasTrend = 0;         // AO units per minute (rate-of-rise predictor)

bool updateAvail = false;
String latestVer = "";
String updMsg = "henüz denetlenmedi";
int updCode = 0;
bool updOk = false;
unsigned long lastUpdTry = 0;
bool firstUpdDone = false;

int wifiRssi = 0;
String staIP = "";
unsigned long bootMs = 0;
unsigned long lastDhtRead = 0;
unsigned long lastSensorMs = 0;
unsigned long lastLcdMs = 0;
unsigned long lastHistMs = 0;
unsigned long lastInfoMs = 0;
unsigned long lastSerialMs = 0;
int infoPage = 0;           // LCD bottom row page
bool needRecal = false;

// History ring buffers (chronological rebuild on serve)
// Tier 0: raw 5s samples
int histAO[HIST_N];
float histT[HIST_N];
float histH[HIST_N];
int histIR[HIST_N];
int histLDR[HIST_N];
int histDI[HIST_N];
int histIdx = 0;
int histCount = 0;
// Tiered aggregates: compact int16 rings. t stored x10 C, h/di 0..100, ao/ir/ldr raw.
// -1 / -9999 sentinel = empty slot.
struct AggPt { int16_t ao; int16_t t; int16_t h; int16_t ir; int16_t ldr; int16_t di; };
AggPt *bufMin = nullptr; int minIdx = 0, minCount = 0;
AggPt *bufHr = nullptr;  int hrIdx = 0, hrCount = 0;
AggPt *bufDay = nullptr; int dayIdx = 0, dayCount = 0;
// accumulators for current minute / hour / day
long accAO = 0, accIR = 0, accLDR = 0, accDI = 0; float accT = 0, accH = 0; int accN = 0, accTN = 0, accHN = 0;
long accHrAO = 0, accHrIR = 0, accHrLDR = 0, accHrDI = 0; float accHrT = 0, accHrH = 0; int accHrN = 0, accHrTN = 0, accHrHN = 0;
long accDayAO = 0, accDayIR = 0, accDayLDR = 0, accDayDI = 0; float accDayT = 0, accDayH = 0; int accDayN = 0, accDayTN = 0, accDayHN = 0;  // *TN/*HN: only valid DHT samples
unsigned long lastMinPush = 0, lastHrPush = 0, lastDayPush = 0, lastTierSave = 0;
// Live fast ring: 0.5s samples for the live graph (core-0 sensor task writes,
// loop-task web handlers read). Guarded by fastMux (index race only — all
// scalar sensor globals are single-word and safe to share lock-free).
struct FastPt { int16_t ao; int16_t t; int16_t h; int16_t ir; int16_t ldr; int16_t di; };
static const int FAST_N = 600;   // 0.5s * 600 = 5 min live window
FastPt fastRing[FAST_N];
int fastIdx = 0, fastCount = 0;
portMUX_TYPE fastMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool calibrating = false;  // sensor task yields LEDs while true
// Fusion locals owned by the sensor task
int stAoPrev = -1; unsigned long stAoPrevMs = 0;
int stIrPersist = 0, stLdrPersist = 0;
int stDhtTick = 0;

// ---------- Objects ----------
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
WebServer server(80);
DNSServer dnsServer;
Preferences prefs;
CiftPulsarOTA cpOta(server);
CiftPulsarOTABLE cpBle(cpOta);
String bleName = "CiftPulsar-GasMon";
volatile bool otaBusy = false;
unsigned long otaLastDraw = 0;

// ============================== small helpers ==============================
String escHtml(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

String escJson(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') o += "\\\"";
    else if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else o += c;
  }
  return o;
}

String sanitizeHostname(const String& name) {
  String h = "";
  for (size_t i = 0; i < name.length() && h.length() < 24; i++) {
    char c = tolower(name[i]);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) h += c;
    else if (c == '-' || c == ' ' || c == '_') h += '-';
  }
  while (h.startsWith("-")) h.remove(0, 1);
  while (h.endsWith("-")) h.remove(h.length() - 1);
  if (h.length() == 0) h = "gasmon";
  return h;
}

String fmtUptime(unsigned long ms) {
  unsigned long s = ms / 1000;
  unsigned long d = s / 86400; s %= 86400;
  unsigned long h = s / 3600; s %= 3600;
  unsigned long m = s / 60; s %= 60;
  if (d > 0) return String(d) + "d" + String(h) + "h";
  if (h > 0) return String(h) + "h" + String(m) + "m";
  if (m > 0) return String(m) + "m" + String(s) + "s";
  return String(s) + "s";
}

// "05sa 12dk 30sn" for the compact layout
String fmtSure() {
  unsigned long s = (millis() - bootMs) / 1000;
  unsigned long h = s / 3600, m = (s % 3600) / 60, ss = s % 60;
  char b[24];
  snprintf(b, sizeof(b), "%02lusa %02ludk %02lusn", h, m, ss);
  return String(b);
}

// Returns "TEMIZ" / "UYARI" / "ALARM" (classic) - compact uses TEHLIKE itself
String levelName(int l) {
  if (l == 2) return "ALARM";
  if (l == 1) return "UYARI";
  return "TEMIZ";
}

String mgmtIP() {
  if (devMode == MODE_STA && staIP.length()) return staIP;
  return AP_IP.toString();
}

// Scroll long text in a w-wide window, steady if it fits
String marquee(const String& s, int w) {
  if ((int)s.length() <= w) return s;
  String p = s + "    ";
  int n = p.length();
  int off = (millis() / 400) % n;
  String o = "";
  for (int i = 0; i < w; i++) o += p[(off + i) % n];
  return o;
}

void setLEDs(bool green, bool yellow, bool red) {
  digitalWrite(D13, green ? LED_ON : LED_OFF);
  digitalWrite(D14, yellow ? LED_ON : LED_OFF);
  digitalWrite(D15, red ? LED_ON : LED_OFF);
}

// ============================== buzzer ==============================
void buzzerOff() {
  noTone(D12);
  digitalWrite(D12, LOW);
}

void handleBuzzer(int lvl) {
  static unsigned long lastChange = 0;
  static bool beepOn = false;
  unsigned long now = millis();
  if (!buzzerEnabled) {
    if (beepOn) { buzzerOff(); beepOn = false; }
    return;
  }
  if (lvl == 2) {
    if (now - lastChange >= (beepOn ? 200U : 200U)) {
      lastChange = now; beepOn = !beepOn;
      if (beepOn) tone(D12, 2000); else buzzerOff();
    }
  } else if (lvl == 1) {
    if (beepOn && now - lastChange >= 120) {
      lastChange = now; beepOn = false; buzzerOff();
    } else if (!beepOn && now - lastChange >= 2000) {
      lastChange = now; beepOn = true; tone(D12, 1500);
    }
  } else {
    if (beepOn) { buzzerOff(); beepOn = false; }
  }
}

// ============================== sensors ==============================
int readMQ2AnalogAveraged(uint8_t samples = 10) {
  long sum = 0;
  for (uint8_t i = 0; i < samples; i++) {
    sum += analogRead(AO);
    delay(5);
  }
  return (int)(sum / samples);
}

void recomputeThresholds() {
  MQ2_WARN_RAW = MQ2_BASELINE + cfgWarnDelta;
  MQ2_ALARM_RAW = MQ2_BASELINE + cfgAlarmDelta;
  if (MQ2_WARN_RAW < 600) MQ2_WARN_RAW = 600;
  if (MQ2_ALARM_RAW < 1000) MQ2_ALARM_RAW = 1000;
  if (MQ2_ALARM_RAW > 3800) MQ2_ALARM_RAW = 3800;
  if (MQ2_WARN_RAW > MQ2_ALARM_RAW - 200) MQ2_WARN_RAW = MQ2_ALARM_RAW - 200;
  IR_BASE = cfgIrBase; LDR_BASE = cfgLdrBase;
  IR_WARN_RAW = constrain(IR_BASE + cfgIrWarnD, 100, 3800);
  IR_ALARM_RAW = constrain(IR_BASE + cfgIrAlarmD, 200, 4000);
  if (IR_ALARM_RAW <= IR_WARN_RAW) IR_ALARM_RAW = IR_WARN_RAW + 200;
  LDR_WARN_RAW = constrain(LDR_BASE + cfgLdrWarnD, 100, 3800);
  LDR_ALARM_RAW = constrain(LDR_BASE + cfgLdrAlarmD, 200, 4000);
  if (LDR_ALARM_RAW <= LDR_WARN_RAW) LDR_ALARM_RAW = LDR_WARN_RAW + 200;
}

// ============================== IR / LDR / Danger Index ==============================
// Generic averaged analog read (MQ-2, IR, LDR share it)
int readAnalogAveraged(int pin, uint8_t samples = 10) {
  long sum = 0;
  for (uint8_t i = 0; i < samples; i++) { sum += analogRead(pin); delay(3); }
  return (int)(sum / samples);
}

// Flicker metric: variance of last-10 IR reads. Flame flickers 1-15Hz (high var),
// steady sun/flashlight/incandescent = low var. Computed on raw reads.
void irPushSample(int v) {
  for (int i = 9; i > 0; i--) irWin[i] = irWin[i-1];
  irWin[0] = v; if (irWinN < 10) irWinN++;
  if (irWinN >= 6) {
    long m = 0; for (int i = 0; i < irWinN; i++) m += irWin[i]; m /= irWinN;
    long va = 0; for (int i = 0; i < irWinN; i++) { long d = irWin[i]-m; va += d*d; } va /= irWinN;
    irFlicker = (float)va;
  }
}

// Gas-leak-predictive Danger Index 0..100.
// gas dominates (55%) + rate-of-rise trend predictor (15%) so slow leaks score
// BEFORE hitting the hard alarm; IR/temp/hum/LDR are modifiers (30% total).
int computeDangerIndex(int ao, float tC, float hum, int ir, int ldr) {
  float gasN = 0;
  int span = max(MQ2_ALARM_RAW - MQ2_BASELINE, 100);
  gasN = constrain((float)(ao - MQ2_BASELINE) / (float)span, 0, 1);
  float trendN = constrain(gasTrend / 300.0f, 0, 1);  // +300 AO/min => full trend score
  float irN = 0;
  int irSpan = max(IR_ALARM_RAW - IR_BASE, 100);
  irN = constrain((float)(ir - IR_BASE) / (float)irSpan, 0, 1);
  float tN = 0;
  if (!isnan(tC)) {
    float ref = isnan(lastTempC) ? tC : lastTempC;
    tN = constrain((tC - ref + 3.0f) / 10.0f, 0, 1);  // +7C above slow baseline => 1
  }
  float hN = 0;
  if (!isnan(hum)) hN = constrain(fabsf(hum - 55.0f) / 45.0f, 0, 1);
  float ldrN = 0;
  int ldrSpan = max(LDR_ALARM_RAW - LDR_BASE, 100);
  if (!(millis() < flashFoolUntil))  // frozen while flashlight-fooled
    ldrN = constrain((float)(ldr - LDR_BASE) / (float)ldrSpan, 0, 1);
  float di = 100.0f * (0.55f*gasN + 0.15f*trendN + 0.10f*irN + 0.10f*tN + 0.05f*hN + 0.05f*ldrN);
  return constrain((int)(di + 0.5f), 0, 100);
}

int diToLevel(int di, int cur) {
  // hysteresis +-5 to avoid flapping
  if (cur == 2) { if (di < 55) return (di >= 30 ? 1 : 0); return 2; }
  if (cur == 1) { if (di >= 60) return 2; if (di < 25) return 0; return 1; }
  if (di >= 60) return 2; if (di >= 30) return 1; return 0;
}

// ============================== tiered history ==============================
AggPt makeAgg(int ao, float t, float h, int ir, int ldr, int di) {
  AggPt p;
  p.ao = (int16_t)constrain(ao, 0, 4095);
  p.t = isnan(t) ? (int16_t)-9999 : (int16_t)constrain((int)(t*10), -500, 1500);
  p.h = isnan(h) ? (int16_t)-1 : (int16_t)constrain((int)h, 0, 100);
  p.ir = (int16_t)constrain(ir, 0, 4095);
  p.ldr = (int16_t)constrain(ldr, 0, 4095);
  p.di = (int16_t)constrain(di, 0, 100);
  return p;
}

void tierSave() {
  if (!LittleFS.begin(true)) return;
  File f;
  if (bufMin) f = LittleFS.open("/h_min.bin", "w"); if (bufMin && f) { f.write((uint8_t*)bufMin, sizeof(AggPt)*MIN_N); f.write((uint8_t*)&minIdx, 4); f.write((uint8_t*)&minCount, 4); f.close(); }
  if (bufHr) f = LittleFS.open("/h_hr.bin", "w"); if (bufHr && f) { f.write((uint8_t*)bufHr, sizeof(AggPt)*HR_N); f.write((uint8_t*)&hrIdx, 4); f.write((uint8_t*)&hrCount, 4); f.close(); }
  if (bufDay) f = LittleFS.open("/h_day.bin", "w"); if (bufDay && f) { f.write((uint8_t*)bufDay, sizeof(AggPt)*DAY_N); f.write((uint8_t*)&dayIdx, 4); f.write((uint8_t*)&dayCount, 4); f.close(); }
}

void tierLoad() {
  if (!LittleFS.begin(true)) return;
  File f;
  if (bufMin) f = LittleFS.open("/h_min.bin", "r"); if (bufMin && f && f.size() >= sizeof(AggPt)*MIN_N) { f.read((uint8_t*)bufMin, sizeof(AggPt)*MIN_N); f.read((uint8_t*)&minIdx, 4); f.read((uint8_t*)&minCount, 4); minIdx%=MIN_N; minCount=constrain(minCount,0,MIN_N); f.close(); }
  if (bufHr) f = LittleFS.open("/h_hr.bin", "r"); if (bufHr && f && f.size() >= sizeof(AggPt)*HR_N) { f.read((uint8_t*)bufHr, sizeof(AggPt)*HR_N); f.read((uint8_t*)&hrIdx, 4); f.read((uint8_t*)&hrCount, 4); hrIdx%=HR_N; hrCount=constrain(hrCount,0,HR_N); f.close(); }
  if (bufDay) f = LittleFS.open("/h_day.bin", "r"); if (bufDay && f && f.size() >= sizeof(AggPt)*DAY_N) { f.read((uint8_t*)bufDay, sizeof(AggPt)*DAY_N); f.read((uint8_t*)&dayIdx, 4); f.read((uint8_t*)&dayCount, 4); dayIdx%=DAY_N; dayCount=constrain(dayCount,0,DAY_N); f.close(); }
}

// total buffered seconds per tier (for range availability)
long tierBufferedSec() {
  long s = histCount * 5L;
  s += (long)minCount * 60L;
  s += (long)hrCount * 3600L;
  s += (long)dayCount * 86400L;
  return s;
}

String availableRangesJson() {
  // ranges gated by actual buffered duration OR uptime (whichever larger)
  long up = (millis() - bootMs) / 1000;
  long have = max(tierBufferedSec(), up);
  String r = "[\"live\",\"10m\"";
  if (have >= 3600) r += ",\"1h\"";
  if (have >= 12*3600) r += ",\"12h\"";
  if (have >= 86400) r += ",\"1d\"";
  if (have >= 7*86400) r += ",\"7d\"";
  if (have >= 30*86400) r += ",\"30d\"";
  if (have >= 365*86400L) r += ",\"365d\"";
  // 'all' whenever more than 10m exists
  if (have > 600) r += ",\"all\"";
  r += "]";
  return r;
}

// ============================== custom LCD ==============================
// Expand {TOKENS} in a custom row. Supported: TEMP HUM AO VOLT PCT IR LDR DI
// STATUS IP UP NAME SSID FW BAR. Unknown tokens left as-is.
String expandLcdRow(const String& src) {
  String o = src;
  char b[16];
  String tS = isnan(dhtTempC) ? "--.-" : String(dhtTempC, 1);
  String hS = isnan(dhtHum) ? "--" : String(dhtHum, 0);
  o.replace("{TEMP}", tS); o.replace("{HUM}", hS);
  snprintf(b, sizeof(b), "%d", lastAO); o.replace("{AO}", String(b));
  o.replace("{VOLT}", String(lastVolts, 1)); o.replace("{PCT}", String(lastPct));
  snprintf(b, sizeof(b), "%d", lastIR); o.replace("{IR}", String(b));
  snprintf(b, sizeof(b), "%d", lastLDR); o.replace("{LDR}", String(b));
  o.replace("{DI}", String(dangerIdx));
  o.replace("{STATUS}", levelName(level));
  o.replace("{IP}", mgmtIP()); o.replace("{UP}", fmtUptime(millis()-bootMs));
  o.replace("{NAME}", cfgName); o.replace("{FW}", String(FIRMWARE_VERSION));
  if (devMode == MODE_STA) o.replace("{SSID}", WiFi.SSID()); else o.replace("{SSID}", String(AP_SSID));
  o.replace("{BAR}", barGraph(lastPct));
  return o;
}

// ============================== firmware update check ==============================
bool updEnabled() {
  String u = cfgUpdateUrl; u.trim(); u.toLowerCase();
  return u.length() > 0 && u != "off" && u != "kapali" && u != "kapalı" && u != "-";
}

// Accepts "v1.2.3", " 1.2.3 ", JSON {"version":"1.2.3"} and HTML pages that
// contain a version string. Returns a clean "1.2.3" (or "" when unparseable).
String normalizeVersion(const String& raw) {
  String s = raw;
  s.trim();
  if (s.startsWith("\xEF\xBB\xBF")) s.remove(0, 3);
  int vk = s.indexOf("\"version\"");
  if (vk >= 0) {
    int c = s.indexOf(':', vk);
    if (c > 0) {
      int q1 = s.indexOf('"', c + 1);
      int q2 = (q1 >= 0) ? s.indexOf('"', q1 + 1) : -1;
      if (q1 >= 0 && q2 > q1) s = s.substring(q1 + 1, q2);
      else {
        int e = c + 1;
        while (e < (int)s.length() && (isDigit(s[e]) || s[e] == '.' || s[e] == 'v' || s[e] == 'V' || s[e] == ' ')) e++;
        s = s.substring(c + 1, e);
      }
    }
  }
  s.replace("\"", ""); s.replace("'", ""); s.trim();
  int start = -1;
  for (size_t i = 0; i < s.length(); i++) { if (isDigit(s[i])) { start = i; break; } }
  if (start < 0) return "";
  String out = "";
  for (size_t i = start; i < s.length() && out.length() < 15; i++) {
    char c = s[i];
    if (isDigit(c)) out += c;
    else if (c == '.') { if (out.length() && out[out.length() - 1] != '.') out += '.'; }
    else break;
  }
  while (out.endsWith(".")) out.remove(out.length() - 1);
  return out;
}

// Compare "a.b.c" style versions (leading "v" and extra suffixes tolerated).
int cmpVersion(const String& a, const String& b) {
  String va = normalizeVersion(a), vb = normalizeVersion(b);
  int pa = 0, pb = 0;
  while (pa < (int)va.length() || pb < (int)vb.length()) {
    long na = 0, nb = 0;
    while (pa < (int)va.length() && va[pa] != '.') { if (isDigit(va[pa])) na = na * 10 + (va[pa] - '0'); pa++; }
    while (pb < (int)vb.length() && vb[pb] != '.') { if (isDigit(vb[pb])) nb = nb * 10 + (vb[pb] - '0'); pb++; }
    if (na != nb) return (na > nb) ? 1 : -1;
    if (pa < (int)va.length() && va[pa] == '.') pa++;
    if (pb < (int)vb.length() && vb[pb] == '.') pb++;
  }
  return 0;
}

String normalizeUpdateUrl(const String& raw) {
  String u = raw; u.trim();
  String low = u; low.toLowerCase();
  if (low == "off" || low == "kapali" || low == "kapalı" || low == "-") return "off";
  if (u.length() == 0) return String(DEFAULT_UPDATE_URL);
  if (low == "mth" || low == "mth.tc" || low == "mth.tc/havaguncel") return String(DEFAULT_UPDATE_URL);
  if (!u.startsWith("http://") && !u.startsWith("https://")) u = "https://" + u;
  return u;
}

void checkForUpdate(bool manual = false) {
  if (devMode != MODE_STA) {
    if (manual) { updMsg = "WiFi bağlantısı yok"; updOk = false; updCode = -2; }
    return;
  }
  if (!updEnabled()) { updMsg = "Otomatik denetim kapalı"; updOk = false; return; }
  unsigned long now = millis();
  if (!manual && lastUpdTry != 0 && now - lastUpdTry < 6UL * 3600UL * 1000UL) return;
  lastUpdTry = now;
  String url = normalizeUpdateUrl(cfgUpdateUrl);
  Serial.printf("Update check: %s\n", url.c_str());
  HTTPClient http;
  http.setTimeout(8000);
  http.setConnectTimeout(5000);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setUserAgent(String("GasMon/") + FIRMWARE_VERSION);
  if (!http.begin(url)) {
    updCode = -1000; updOk = false; updMsg = "Adres geçersiz";
    Serial.println("Update check: bad URL");
    return;
  }
  int code = http.GET();
  updCode = code;
  if (code == 200) {
    String body = http.getString();
    String v = normalizeVersion(body);
    if (v.length()) {
      latestVer = v;
      updateAvail = (cmpVersion(v, FIRMWARE_VERSION) > 0);
      updOk = true;
      updMsg = updateAvail ? ("Yeni sürüm: v" + v) : ("Güncel (v" + String(FIRMWARE_VERSION) + ")");
      Serial.printf("FW local=%s remote=%s avail=%d\n", FIRMWARE_VERSION, v.c_str(), updateAvail);
    } else {
      updOk = false; updMsg = "Sürüm okunamadı";
      Serial.printf("Update check: parse fail (%u bytes)\n", (unsigned)body.length());
    }
  } else {
    updOk = false;
    updMsg = (code > 0) ? ("Sunucu hatası " + String(code)) : "Bağlantı hatası";
    Serial.printf("Update check HTTP %d\n", code);
  }
  http.end();
}

// ============================== config (NVS) ==============================
void loadConfig() {
  prefs.begin("gasmon", true);
  cfgName = prefs.getString("name", "GasMon");
  cfgSsid = prefs.getString("ssid", "");
  cfgPass = prefs.getString("pass", "");
  cfgWarnDelta = prefs.getInt("warnD", 400);
  cfgAlarmDelta = prefs.getInt("alarmD", 800);
  cfgWarmupSec = prefs.getInt("warmup", 15);
  cfgBuzzer = prefs.getBool("buzz", false);
  cfgDone = prefs.getBool("cfg", false);
  cfgUpdateUrl = normalizeUpdateUrl(prefs.getString("updurl", DEFAULT_UPDATE_URL));
  cfgUi = prefs.getInt("ui", 0);
  cfgIrBase = prefs.getInt("irBase", 1200);
  cfgIrWarnD = prefs.getInt("irWarnD", 400);
  cfgIrAlarmD = prefs.getInt("irAlarmD", 800);
  cfgLdrBase = prefs.getInt("ldrBase", 1500);
  cfgLdrWarnD = prefs.getInt("ldrWarnD", 500);
  cfgLdrAlarmD = prefs.getInt("ldrAlarmD", 900);
  cfgLcd0 = prefs.getString("lcd0", "T:{TEMP} H:{HUM}");
  cfgLcd1 = prefs.getString("lcd1", "G:{AO} DI:{DI}");
  cfgLcd2 = prefs.getString("lcd2", "IR:{IR} L:{LDR}");
  cfgLcd3 = prefs.getString("lcd3", "{STATUS} {IP}");
  cfgMqttHost = prefs.getString("mqHost", "");
  cfgMqttPort = prefs.getInt("mqPort", 1883);
  cfgMqttUser = prefs.getString("mqUser", "");
  cfgHaDisc = prefs.getBool("haDisc", false);
  prefs.end();
  cfgWarnDelta = constrain(cfgWarnDelta, 50, 2000);
  cfgAlarmDelta = constrain(cfgAlarmDelta, 100, 3000);
  cfgWarmupSec = constrain(cfgWarmupSec, 0, 120);
  cfgUi = constrain(cfgUi, 0, 2);
  if (cfgName.length() == 0) cfgName = "GasMon";
  buzzerEnabled = cfgBuzzer;
  IR_BASE = cfgIrBase; LDR_BASE = cfgLdrBase;
  IR_WARN_RAW = constrain(IR_BASE + cfgIrWarnD, 100, 3800);
  IR_ALARM_RAW = constrain(IR_BASE + cfgIrAlarmD, 200, 4000);
  LDR_WARN_RAW = constrain(LDR_BASE + cfgLdrWarnD, 100, 3800);
  LDR_ALARM_RAW = constrain(LDR_BASE + cfgLdrAlarmD, 200, 4000);
}

void persistConfig(bool markDone) {
  prefs.begin("gasmon", false);
  prefs.putString("name", cfgName);
  prefs.putString("ssid", cfgSsid);
  prefs.putString("pass", cfgPass);
  prefs.putInt("warnD", cfgWarnDelta);
  prefs.putInt("alarmD", cfgAlarmDelta);
  prefs.putInt("warmup", cfgWarmupSec);
  prefs.putBool("buzz", buzzerEnabled);
  prefs.putBool("cfg", markDone);
  prefs.putString("updurl", cfgUpdateUrl);
  prefs.putInt("ui", cfgUi);
  prefs.putInt("irBase", cfgIrBase);
  prefs.putInt("irWarnD", cfgIrWarnD);
  prefs.putInt("irAlarmD", cfgIrAlarmD);
  prefs.putInt("ldrBase", cfgLdrBase);
  prefs.putInt("ldrWarnD", cfgLdrWarnD);
  prefs.putInt("ldrAlarmD", cfgLdrAlarmD);
  prefs.putString("lcd0", cfgLcd0);
  prefs.putString("lcd1", cfgLcd1);
  prefs.putString("lcd2", cfgLcd2);
  prefs.putString("lcd3", cfgLcd3);
  prefs.putString("mqHost", cfgMqttHost);
  prefs.putInt("mqPort", cfgMqttPort);
  prefs.putString("mqUser", cfgMqttUser);
  prefs.putBool("haDisc", cfgHaDisc);
  prefs.end();
}

void factoryReset() {
  prefs.begin("gasmon", false);
  prefs.clear();
  prefs.end();
  eslesmeSil();   // eşleşmiş tüm uygulama/tarayıcıları unut
}

// ============================== web handlers (pages live in webpages.h) ==============================
static String copyFlashSlice(const char* p, size_t n) {
  String s;
  s.reserve(n + 256);
  char buf[257];
  size_t off = 0;
  while (off < n) {
    size_t take = n - off;
    if (take > 256) take = 256;
    memcpy(buf, p + off, take);
    buf[take] = '\0';
    s += buf;
    off += take;
  }
  return s;
}

static void applyPagePlaceholders(String& h) {
  h.replace("{{DEV}}", escHtml(cfgName));
  h.replace("{{FW}}", String(FIRMWARE_VERSION));
  h.replace("{{BLE}}", escHtml(bleName));
  h.replace("{{IP}}", mgmtIP());
  h.replace("{{NAMEV}}", escHtml(cfgName));
  h.replace("{{SSIDV}}", escHtml(cfgSsid));
  h.replace("{{WARNV}}", String(cfgWarnDelta));
  h.replace("{{ALARMV}}", String(cfgAlarmDelta));
  h.replace("{{WARMUPV}}", String(cfgWarmupSec));
  h.replace("{{UPDV}}", escHtml(cfgUpdateUrl));
  h.replace("{{BUZZC}}", buzzerEnabled ? "checked" : "");
  h.replace("{{UI0S}}", cfgUi == 0 ? "selected" : "");
  h.replace("{{UI1S}}", cfgUi == 1 ? "selected" : "");
  h.replace("{{UI2S}}", cfgUi == 2 ? "selected" : "");
  h.replace("{{UI0C}}", cfgUi == 0 ? "checked" : "");
  h.replace("{{UI1C}}", cfgUi == 1 ? "checked" : "");
  h.replace("{{UI2C}}", cfgUi == 2 ? "checked" : "");
  h.replace("{{IRWARNV}}", String(cfgIrWarnD));
  h.replace("{{IRALARMV}}", String(cfgIrAlarmD));
  h.replace("{{LDRWARNV}}", String(cfgLdrWarnD));
  h.replace("{{LDRALARMV}}", String(cfgLdrAlarmD));
  h.replace("{{LCD0}}", escHtml(cfgLcd0));
  h.replace("{{LCD1}}", escHtml(cfgLcd1));
  h.replace("{{LCD2}}", escHtml(cfgLcd2));
  h.replace("{{LCD3}}", escHtml(cfgLcd3));
  h.replace("{{MQHOST}}", escHtml(cfgMqttHost));
  h.replace("{{MQPORT}}", String(cfgMqttPort));
  h.replace("{{MQUSER}}", escHtml(cfgMqttUser));
  h.replace("{{HADISC}}", cfgHaDisc ? "checked" : "");
}

static void sendFlashChunked(const char* p, size_t len) {
  size_t off = 0;
  while (off < len) {
    size_t take = len - off;
    if (take > 1436) take = 1436;
    server.sendContent(p + off, take);
    off += take;
  }
}

// Stream template via chunked transfer so APP_CSS (~24 KB) and <script> (~26 KB)
// go straight from flash without ever creating a >65,535-byte Arduino String.
static void sendTemplatePage(const char* tpl) {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  const char* cssPos = strstr(tpl, "{{CSS}}");
  if (cssPos) {
    String pre = copyFlashSlice(tpl, (size_t)(cssPos - tpl));
    applyPagePlaceholders(pre);
    if (pre.length()) server.sendContent(pre);
    sendFlashChunked(APP_CSS, strlen(APP_CSS));
    const char* rest = cssPos + 7;
    const char* scrPos = strstr(rest, "<script>");
    if (scrPos) {
      String mid = copyFlashSlice(rest, (size_t)(scrPos - rest));
      applyPagePlaceholders(mid);
      if (mid.length()) server.sendContent(mid);
      sendFlashChunked(scrPos, strlen(scrPos));
    } else {
      String tail = copyFlashSlice(rest, strlen(rest));
      applyPagePlaceholders(tail);
      if (tail.length()) server.sendContent(tail);
    }
  } else {
    String whole = copyFlashSlice(tpl, strlen(tpl));
    applyPagePlaceholders(whole);
    if (whole.length()) server.sendContent(whole);
  }
  server.sendContent("");
}

void handleRoot() { sendTemplatePage(cfgDone ? DASH_HTML : SETUP_HTML); }
void handleSetupPage() { sendTemplatePage(SETUP_HTML); }
void handleOtaPage() { sendTemplatePage(OTA_HTML); }

// Shared form parsing for /save (final, reboots) and /api/setup-save (per-step, no reboot)
void applyConfigFromRequest() {
  String name = server.arg("name"); name.trim();
  String ssid = server.arg("ssid"); ssid.trim();
  String pass = server.arg("pass");  // blank = keep old
  String upd = server.arg("updateurl"); upd.trim();
  int warn = server.arg("warn").toInt();
  int alarm = server.arg("alarm").toInt();
  int warm = server.arg("warmup").toInt();
  bool buzz = server.hasArg("buzzer");
  if (name.length()) cfgName = name.substring(0, 24);
  if (server.hasArg("ssid")) cfgSsid = ssid.substring(0, 32);
  if (pass.length()) cfgPass = pass.substring(0, 64);
  if (warn >= 50 && warn <= 2000) cfgWarnDelta = warn;
  if (alarm >= 100 && alarm <= 3000) cfgAlarmDelta = alarm;
  if (cfgAlarmDelta <= cfgWarnDelta) cfgAlarmDelta = cfgWarnDelta + 200;
  if (server.hasArg("warmup")) cfgWarmupSec = constrain(warm, 0, 120);
  if (server.hasArg("ui")) cfgUi = constrain(server.arg("ui").toInt(), 0, 2);
  if (server.hasArg("updateurl")) cfgUpdateUrl = normalizeUpdateUrl(upd.substring(0, 128));
  int irW = server.arg("irwarn").toInt(), irA = server.arg("iralarm").toInt();
  int ldrW = server.arg("ldrwarn").toInt(), ldrA = server.arg("ldralarm").toInt();
  if (irW >= 100 && irW <= 2000) cfgIrWarnD = irW;
  if (irA >= 200 && irA <= 3000) cfgIrAlarmD = irA;
  if (ldrW >= 100 && ldrW <= 2000) cfgLdrWarnD = ldrW;
  if (ldrA >= 200 && ldrA <= 3000) cfgLdrAlarmD = ldrA;
  if (cfgIrAlarmD <= cfgIrWarnD) cfgIrAlarmD = cfgIrWarnD + 200;
  if (cfgLdrAlarmD <= cfgLdrWarnD) cfgLdrAlarmD = cfgLdrWarnD + 200;
  if (server.hasArg("lcd0")) cfgLcd0 = server.arg("lcd0").substring(0, 60);
  if (server.hasArg("lcd1")) cfgLcd1 = server.arg("lcd1").substring(0, 60);
  if (server.hasArg("lcd2")) cfgLcd2 = server.arg("lcd2").substring(0, 60);
  if (server.hasArg("lcd3")) cfgLcd3 = server.arg("lcd3").substring(0, 60);
  // Integrations: stored only (WIP, no connection attempted)
  if (server.hasArg("mqhost")) cfgMqttHost = server.arg("mqhost").substring(0, 64);
  if (server.hasArg("mqport")) cfgMqttPort = constrain(server.arg("mqport").toInt(), 1, 65535);
  if (server.hasArg("mquser")) cfgMqttUser = server.arg("mquser").substring(0, 32);
  cfgHaDisc = server.hasArg("hadisc");
  recomputeThresholds();
  buzzerEnabled = buzz;
  cfgBuzzer = buzz;
  updateAvail = false; latestVer = ""; updOk = false; updCode = 0;
  updMsg = "henüz denetlenmedi"; lastUpdTry = 0;
}

void handleSave() {
  applyConfigFromRequest();
  cfgDone = true;
  persistConfig(true);
  Serial.printf("Config saved: name=%s ssid=%s warnD=%d alarmD=%d warmup=%d ui=%d buzz=%d upd=%s\n",
    cfgName.c_str(), cfgSsid.c_str(), cfgWarnDelta, cfgAlarmDelta, cfgWarmupSec, cfgUi, cfgBuzzer, cfgUpdateUrl.c_str());
  // Friendly waiting page: polls for the device to come back, tells the user
  // to check the TFT for the new address (AP drops when STA succeeds).
  server.send(200, "text/html",
    "<!DOCTYPE html><html lang='tr'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<meta name='theme-color' content='#090a0c'><title>Yeniden başlatılıyor</title><script src='/i18n.js'></script>"
    "<style>*{box-sizing:border-box}body{margin:0;min-height:100vh;display:grid;place-items:center;padding:20px;font:14.5px/1.5 system-ui,-apple-system,sans-serif;background:#090a0c;color:#f2f4f7}"
    ".c{width:min(420px,100%);background:#111317;border:1px solid rgba(255,255,255,.1);border-radius:16px;padding:24px;text-align:center}"
    "h2{margin:0 0 8px;font-size:18px;font-weight:750}p{margin:0;color:#8e96a6;font-size:13.5px}"
    ".spin{width:38px;height:38px;border:3px solid rgba(255,255,255,.12);border-top-color:#ff5a36;border-radius:50%;margin:18px auto;animation:s .9s linear infinite}"
    "@keyframes s{to{transform:rotate(360deg)}}</style></head><body><div class='c'>"
    "<h2 id='t'>Kaydedildi. Cihaz yeniden başlatılıyor…</h2><div class='spin'></div>"
    "<p id='m'>Cihaz kalibre oluyor, sonra TFT ekranda yeni adres görünecek. Lütfen bekleyin.</p>"
    "</div><script>let n=0,iv=setInterval(async()=>{n++;try{const r=await fetch('/api/status',{cache:'no-store'});"
    "if(r.ok){clearInterval(iv);document.getElementById('t').textContent='Cihaz geri geldi!';"
    "document.getElementById('m').innerHTML=\"<a href='/' style='color:#ff5a36;font-weight:700'>Panele git</a>\";location.href='/';}}catch(e){}"
    "if(n>30){clearInterval(iv);document.getElementById('m').textContent='Cihaz yeni WiFi ağına geçti. Cihaz ekranındaki IP adresini tarayıcınıza yazın.';}},2000)</script>"
    "</body></html>");
  rebootWithNotice(cfgSsid.length() ? ("WiFi:" + cfgSsid).substring(0, 20) : "Ayarlar kaydedildi");
}

// Per-step wizard save: persists WITHOUT reboot so the user can keep
// configuring after the WiFi step. Only the final summary submits /save.
void handleSetupSave() {
  applyConfigFromRequest();
  persistConfig(cfgDone);  // keep cfgDone as-is (false during first setup)
  Serial.printf("Setup step saved (no reboot): ssid=%s name=%s\n", cfgSsid.c_str(), cfgName.c_str());
  server.send(200, "application/json", "{\"ok\":true}");
}

// Try WiFi credentials WITHOUT rebooting: STA probe while the setup AP stays
// up, then restore AP mode. Result JSON: {ok, rssi, ip} or {ok:false}.
void handleTestWifi() {
  String ssid = server.arg("ssid"); ssid.trim();
  String pass = server.arg("pass");
  if (!ssid.length()) { server.send(200, "application/json", "{\"ok\":false,\"err\":\"empty\"}"); return; }
  Serial.printf("WiFi test: %s\n", ssid.c_str());
  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  bool ok = false; int rssi = 0; String ip = "";
  for (int t = 0; t < 120; t++) {
    ekranWifiTest(ssid, (uint8_t)t);
    if (WiFi.status() == WL_CONNECTED) { ok = true; rssi = WiFi.RSSI(); ip = WiFi.localIP().toString(); break; }
    if (dnsActive) dnsServer.processNextRequest();
    delay(100);
  }
  WiFi.disconnect(true);
  // Restore setup AP (mode switch drops softAP state)
  startAP("wifitest-restore");
  ekranBilgi(ok ? "WIFI TEST BASARILI" : "WIFI TEST BASARISIZ",
             ssid,
             ok ? ("IP: " + ip + " (" + String(rssi) + " dBm)") : "Ad veya sifre hatali",
             "Kurulum ekrani geri geliyor...");
  delay(900);
  ekranSifirla();
  Serial.printf("WiFi test %s rssi=%d ip=%s\n", ok ? "OK" : "FAIL", rssi, ip.c_str());
  if (ok) server.send(200, "application/json",
    "{\"ok\":true,\"rssi\":" + String(rssi) + ",\"ip\":\"" + ip + "\"}");
  else server.send(200, "application/json", "{\"ok\":false}");
}

void handleApiStatus() {
  if (devMode == MODE_STA) wifiRssi = WiFi.RSSI();
  String host = sanitizeHostname(cfgName) + ".local";
  String j; j.reserve(1400);
  j = "{";
  j += "\"name\":\"" + escJson(cfgName) + "\",";
  j += "\"status\":\"" + String(level == 2 ? "ALARM" : (level == 1 ? "WARN" : "OK")) + "\",";
  j += "\"durum\":\"" + levelName(level) + "\",";
  j += "\"ao\":" + String(lastAO) + ",\"volts\":" + String(lastVolts, 2) + ",\"pct\":" + String(lastPct) + ",";
  j += "\"d0\":\"" + String(lastD0 == LOW ? "LOW" : "HIGH") + "\",";
  j += "\"baseline\":" + String(MQ2_BASELINE) + ",\"warn\":" + String(MQ2_WARN_RAW) + ",\"alarm\":" + String(MQ2_ALARM_RAW) + ",";
  j += "\"temp\":" + String(isnan(dhtTempC) ? "null" : String(dhtTempC, 1)) + ",";
  j += "\"hum\":" + String(isnan(dhtHum) ? "null" : String(dhtHum, 0)) + ",";
  j += "\"ir\":" + String(lastIR) + ",\"ldr\":" + String(lastLDR) + ",";
  j += "\"irBase\":" + String(IR_BASE) + ",\"irWarn\":" + String(IR_WARN_RAW) + ",\"irAlarm\":" + String(IR_ALARM_RAW) + ",";
  j += "\"ldrBase\":" + String(LDR_BASE) + ",\"ldrWarn\":" + String(LDR_WARN_RAW) + ",\"ldrAlarm\":" + String(LDR_ALARM_RAW) + ",";
  j += "\"flicker\":" + String((int)irFlicker) + ",\"flashFool\":" + String(flashFool ? "true" : "false") + ",";
  j += "\"di\":" + String(dangerIdx) + ",\"diLevel\":" + String(diLevel) + ",";
  j += "\"trend\":" + String(gasTrend, 0) + ",";
  j += "\"dhtOk\":" + String(dhtOK ? "true" : "false") + ",\"mqOk\":" + String(mqOK ? "true" : "false") + ",";
  j += "\"mqFault\":\"" + escJson(mqFault) + "\",";
  j += "\"buzzer\":" + String(buzzerEnabled ? "true" : "false") + ",";
  j += "\"ui\":" + String(cfgUi) + ",";
  j += "\"uptime\":\"" + fmtUptime(millis() - bootMs) + "\",";
  j += "\"rssi\":" + String(wifiRssi) + ",";
  j += "\"ip\":\"" + mgmtIP() + "\",\"mdns\":\"" + host + "\",";
  j += "\"ssid\":\"" + escJson(devMode == MODE_STA ? WiFi.SSID() : (devMode == MODE_FALLBACK ? String("(Yedek AP)") : String(AP_SSID))) + "\",";
  j += "\"mode\":\"" + String(devMode == MODE_STA ? "STA" : (devMode == MODE_FALLBACK ? "AP-FALLBACK" : "AP-SETUP")) + "\",";
  j += "\"fw\":\"" + String(FIRMWARE_VERSION) + "\",";
  j += "\"upd\":" + String(updateAvail ? "true" : "false") + ",";
  j += "\"updOn\":" + String(updEnabled() ? "true" : "false") + ",";
  j += "\"updOk\":" + String(updOk ? "true" : "false") + ",";
  j += "\"updCode\":" + String(updCode) + ",";
  j += "\"updMsg\":\"" + escJson(updMsg) + "\",";
  j += "\"updChecked\":" + String(lastUpdTry == 0 ? -1 : (long)((millis() - lastUpdTry) / 1000)) + ",";
  j += "\"updUrl\":\"" + escJson(normalizeUpdateUrl(cfgUpdateUrl)) + "\",";
  j += "\"latest\":\"" + escJson(latestVer) + "\",";
  j += "\"ble\":\"" + escJson(bleName) + "\",";
  j += "\"heap\":" + String(ESP.getFreeHeap());
  j += "}";
  server.send(200, "application/json", j);
}

void handleApiHistory() {
  // ?range=live|10m|1h|12h|1d|7d|30d|365d|all (all series always returned)
  String range = server.hasArg("range") ? server.arg("range") : "live";
  if (range == "live") {
    // 0.5s fast ring, newest last, max 150 pts (~75s) to bound JSON size
    FastPt tmp[150]; int n = 0;
    taskENTER_CRITICAL(&fastMux);
    int take = fastCount; if (take > 150) take = 150;
    int start = (fastIdx - take + FAST_N * 2) % FAST_N;
    for (int k = 0; k < take; k++) tmp[k] = fastRing[(start + k) % FAST_N];
    n = take;
    taskEXIT_CRITICAL(&fastMux);
    String j; j.reserve(5000);
    j = "{\"range\":\"live\",\"interval\":0.5,\"ranges\":" + availableRangesJson()
      + ",\"baseline\":" + String(MQ2_BASELINE)
      + ",\"warn\":" + String(MQ2_WARN_RAW) + ",\"alarm\":" + String(MQ2_ALARM_RAW)
      + ",\"diWarn\":30,\"diAlarm\":60,\"count\":" + String(n);
    const char* keys[6] = {"ao","t","h","ir","ldr","di"};
    for (int m = 0; m < 6; m++) {
      j += ",\""; j += keys[m]; j += "\":[";
      for (int k = 0; k < n; k++) {
        if (k) j += ",";
        const FastPt& p = tmp[k];
        if (m == 0) j += String(p.ao);
        else if (m == 1) j += (p.t <= -9999 ? "null" : String(p.t / 10.0, 1));
        else if (m == 2) j += (p.h < 0 ? "null" : String(p.h));
        else if (m == 3) j += String(p.ir);
        else if (m == 4) j += String(p.ldr);
        else j += String(p.di);
      }
      j += "]";
    }
    j += "}";
    server.send(200, "application/json", j);
    return;
  }
  // pick tier: raw(10m) -> min(1h/12h/1d) -> hr(7d/30d) -> day(365d/all)
  const AggPt* buf = nullptr; int cnt = 0, idx = 0; long intervalSec = 5;
  if (range == "7d" || range == "30d") { buf = bufHr; cnt = hrCount; idx = hrIdx; intervalSec = 3600; }
  else if (range == "365d" || range == "all") { buf = bufDay; cnt = dayCount; idx = dayIdx; intervalSec = 86400; }
  else if (range == "1h" || range == "12h" || range == "1d") { buf = bufMin; cnt = minCount; idx = minIdx; intervalSec = 60; }
  long wantSec = 600;
  if (range == "1h") wantSec = 3600; else if (range == "12h") wantSec = 43200;
  else if (range == "1d") wantSec = 86400; else if (range == "7d") wantSec = 7*86400L;
  else if (range == "30d") wantSec = 30*86400L; else if (range == "365d") wantSec = 365*86400L;
  else if (range == "all") wantSec = 365*86400L;
  // "all": until there are enough daily points use the finest tier that has data
  if (range == "all" && dayCount < 2) {
    if (hrCount >= 2) { buf = bufHr; cnt = hrCount; idx = hrIdx; intervalSec = 3600; }
    else { buf = bufMin; cnt = minCount; idx = minIdx; intervalSec = 60; }
  }
  // Only the newest part that belongs to the range, downsampled to <=240 pts
  int take = 0, stride = 1;
  if (buf && cnt > 0) {
    take = cnt;
    long maxPts = wantSec / intervalSec;
    if (maxPts < take) take = (int)maxPts;
    stride = (take + 239) / 240;
  } else {
    intervalSec = 5;   // raw 5s ring is served below
  }
  String j; j.reserve(8000);   // one allocation instead of hundreds of small ones
  j = "{\"range\":\"" + range + "\",\"interval\":" + String(intervalSec * stride)
    + ",\"ranges\":" + availableRangesJson()
    + ",\"baseline\":" + String(MQ2_BASELINE)
    + ",\"warn\":" + String(MQ2_WARN_RAW) + ",\"alarm\":" + String(MQ2_ALARM_RAW)
    + ",\"diWarn\":30,\"diAlarm\":60";
  if (buf && cnt > 0) {
    int cap = (buf == bufDay) ? DAY_N : (buf == bufHr ? HR_N : MIN_N);
    int k0 = cnt - take + (take - 1) % stride;   // last point is always the newest
    int out = (take - 1) / stride + 1;
    j += ",\"count\":" + String(out);
    const char* keys[6] = {"ao","t","h","ir","ldr","di"};
    for (int m = 0; m < 6; m++) {
      j += ",\""; j += keys[m]; j += "\":[";
      bool first = true;
      for (int k = k0; k < cnt; k += stride) {
        int bi = (idx - cnt + k + cap * 4) % cap;
        const AggPt& p = buf[bi];
        if (!first) j += ",";
        first = false;
        if (m == 0) j += String(p.ao);
        else if (m == 1) j += (p.t <= -9999 ? "null" : String(p.t / 10.0, 1));
        else if (m == 2) j += (p.h < 0 ? "null" : String(p.h));
        else if (m == 3) j += String(p.ir);
        else if (m == 4) j += String(p.ldr);
        else j += String(p.di);
      }
      j += "]";
    }
  } else {
    // raw 5s ring (default 10m view)
    int histCount = (range == "10m") ? min(::histCount, 120) : ::histCount;   // 120 * 5s = 10 min
    j += ",\"count\":" + String(histCount);
    j += ",\"ao\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += (histAO[i2] < 0 ? "null" : String(histAO[i2]));
    }
    j += "],\"t\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += (isnan(histT[i2]) ? "null" : String(histT[i2], 1));
    }
    j += "],\"h\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += (isnan(histH[i2]) ? "null" : String(histH[i2], 0));
    }
    j += "],\"ir\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += String(histIR[i2]);
    }
    j += "],\"ldr\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += String(histLDR[i2]);
    }
    j += "],\"di\":[";
    for (int k = 0; k < histCount; k++) {
      int i2 = (histIdx - histCount + k + HIST_N * 2) % HIST_N;
      if (k) j += ",";
      j += String(histDI[i2]);
    }
    j += "]";
  }
  j += "}";
  server.send(200, "application/json", j);
}

void handleApiRanges() {
  server.send(200, "application/json", "{\"ranges\":" + availableRangesJson() + "}");
}

// First 20 characters of a row; never cuts a Turkish (2-byte UTF-8) letter in half
static String lcdOnizleme(const String& row) {
  String o = expandLcdRow(row);
  size_t i = 0; int n = 0;
  while (i < o.length() && n < 20) { i++; while (i < o.length() && ((uint8_t)o[i] & 0xC0) == 0x80) i++; n++; }
  return o.substring(0, i);
}

void handleApiLcd() {
  if (server.method() == HTTP_POST) {
    if (server.hasArg("lcd0")) cfgLcd0 = server.arg("lcd0").substring(0, 60);
    if (server.hasArg("lcd1")) cfgLcd1 = server.arg("lcd1").substring(0, 60);
    if (server.hasArg("lcd2")) cfgLcd2 = server.arg("lcd2").substring(0, 60);
    if (server.hasArg("lcd3")) cfgLcd3 = server.arg("lcd3").substring(0, 60);
    if (server.hasArg("mode")) cfgUi = constrain(server.arg("mode").toInt(), 0, 2);
    prefs.begin("gasmon", false);
    prefs.putString("lcd0", cfgLcd0); prefs.putString("lcd1", cfgLcd1);
    prefs.putString("lcd2", cfgLcd2); prefs.putString("lcd3", cfgLcd3);
    prefs.putInt("ui", cfgUi);
    prefs.end();
    ekranSifirla();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  String j = "{\"mode\":" + String(cfgUi)
    + ",\"lcd0\":\"" + escJson(cfgLcd0) + "\",\"lcd1\":\"" + escJson(cfgLcd1)
    + "\",\"lcd2\":\"" + escJson(cfgLcd2) + "\",\"lcd3\":\"" + escJson(cfgLcd3) + "\""
    + ",\"preview\":[\"" + escJson(lcdOnizleme(cfgLcd0)) + "\",\""
    + escJson(lcdOnizleme(cfgLcd1)) + "\",\""
    + escJson(lcdOnizleme(cfgLcd2)) + "\",\""
    + escJson(lcdOnizleme(cfgLcd3)) + "\"]}";
  server.send(200, "application/json", j);
}

void handleApiScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  int shown = 0;
  for (int i = 0; i < n && shown < 20; i++) {
    String ss = WiFi.SSID(i);
    if (!ss.length()) continue;
    if (shown) j += ",";
    j += "{\"ssid\":\"" + escJson(ss) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
    shown++;
  }
  j += "]";
  WiFi.scanDelete();   // free the scan results
  server.send(200, "application/json", j);
}

void handleApiBuzzer() {
  if (server.hasArg("on")) {
    buzzerEnabled = (server.arg("on") == "1");
    cfgBuzzer = buzzerEnabled;
    prefs.begin("gasmon", false);
    prefs.putBool("buzz", buzzerEnabled);
    prefs.end();
    if (!buzzerEnabled) buzzerOff();
  }
  server.send(200, "application/json", String("{\"buzzer\":") + (buzzerEnabled ? "true}" : "false}"));
}

void handleApiCalibrate() {
  needRecal = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCheckUpdate() {
  checkForUpdate(true);
  server.send(200, "application/json",
    String("{\"upd\":") + (updateAvail ? "true" : "false")
    + ",\"ok\":" + (updOk ? "true" : "false")
    + ",\"latest\":\"" + escJson(latestVer)
    + "\",\"msg\":\"" + escJson(updMsg) + "\"}");
}

void handleReboot() {
  server.send(200, "text/plain", "rebooting");
  delay(200);
  rebootWithNotice("Panelden istendi");
}

void handleReset() {
  server.send(200, "text/html",
    "<!DOCTYPE html><html lang='tr'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<meta name='theme-color' content='#090a0c'><title>Fabrika ayarları</title><script src='/i18n.js'></script>"
    "<style>*{box-sizing:border-box}body{margin:0;min-height:100vh;display:grid;place-items:center;padding:20px;font:14.5px/1.5 system-ui,-apple-system,sans-serif;background:#090a0c;color:#f2f4f7}"
    ".c{width:min(420px,100%);background:#111317;border:1px solid rgba(255,255,255,.1);border-radius:16px;padding:24px;text-align:center}"
    "h2{margin:0 0 8px;font-size:18px;font-weight:750}p{margin:0;color:#8e96a6;font-size:13.5px}</style></head><body><div class='c'>"
    "<h2>Fabrika ayarları geri yükleniyor…</h2><p>Kurulum moduna dönülüyor. Kısa süre sonra GasMon-Setup ağına bağlanabilirsiniz.</p></div></body></html>");
  delay(200);
  factoryReset();
  rebootWithNotice("Fabrika ayarlari");
}

// CiftPulsar OTA: WiFi HTTP routes + BLE receiver. Route order matters:
// our pages/routes are registered first, then the library adds its own
// (/version, /api/version, /status, POST /update). It also replaces
// onNotFound, so re-register ours afterwards.
void startOtaServices() {
  String host = sanitizeHostname(cfgName);
  bleName = "CiftPulsar-" + host;
  if (bleName.length() > 28) bleName = bleName.substring(0, 28);

  cpOta.setVersion(FIRMWARE_VERSION);
  cpOta.setHostname(host);
  cpOta.setTitle(String(cfgName) + " OTA");
  cpOta.enableMDNS(false);   // we already run MDNS with our own hostname
  cpOta.enableCORS(true);

  cpOta.onStart([](const String& filename, size_t size) {
    otaBusy = true;
    Serial.printf("[OTA] start: %s (%u bytes)\n", filename.c_str(), (unsigned)size);
    ekranOtaBasla(filename);
  });
  cpOta.onProgress([](size_t progress, size_t total) {
    unsigned long now = millis();
    if (now - otaLastDraw < 400) return;
    otaLastDraw = now;
    int pct = total ? (int)((progress * 100ULL) / total) : 0;
    ekranOtaIlerleme(pct);
  });
  cpOta.onEnd([](bool ok) {
    otaBusy = false;
    Serial.printf("[OTA] end: %s\n", ok ? "OK" : "FAIL");
    ekranOtaBitti(ok);
  });
  cpOta.onError([](const String& msg) {
    Serial.printf("[OTA] error: %s\n", msg.c_str());
    if (!cpOta.isUpdating()) { otaBusy = false; ekranOtaHata(msg); }
  });

  cpOta.begin(false);
  eslesmeBasliklar();   // Cookie + X-GM-Auth başlıkları okunabilsin (kütüphaneden sonra)
  server.onNotFound(handleNotFound);
  server.begin();
  cpBle.begin(bleName);
  Serial.printf("[OTA] WiFi /update + BLE '%s' ready\n", bleName.c_str());
}

void handleNotFound() {
  if (dnsActive) {  // captive portal: send phones/computers to our page
    server.sendHeader("Location", String("http://") + AP_IP.toString() + "/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "not found");
  }
}

// KORU(f): iki aşamalı doğrulama (eslesme.ino) geçilmeden işleyici çalışmaz
#define KORU(f) []() { if (yetkiGerekli()) f(); }

void setupWebRoutes() {
  eslesmeRoutes(); // /api/pair/* + /i18n.js (eslesme.ino) - açık uçlar
  server.on("/", KORU(handleRoot));
  server.on("/setup", KORU(handleSetupPage));
  server.on("/save", HTTP_POST, KORU(handleSave));
  server.on("/api/setup-save", HTTP_POST, KORU(handleSetupSave));
  server.on("/api/test-wifi", HTTP_POST, KORU(handleTestWifi));
  server.on("/api/status", handleApiStatus);   // açık: uygulamalar cihazı bununla bulur
  server.on("/api/history", KORU(handleApiHistory));
  server.on("/api/ranges", KORU(handleApiRanges));
  server.on("/api/lcd", KORU(handleApiLcd));
  server.on("/api/scan", KORU(handleApiScan));
  server.on("/api/buzzer", HTTP_POST, KORU(handleApiBuzzer));
  server.on("/api/calibrate", HTTP_POST, KORU(handleApiCalibrate));
  server.on("/api/check-update", HTTP_POST, KORU(handleCheckUpdate));
  bulutRoutes();   // /bulut ayar sayfası + /api/bulut-cfg (bulut.ino)
  server.on("/update", HTTP_GET, KORU(handleOtaPage));
  server.on("/reboot", HTTP_POST, KORU(handleReboot));
  server.on("/reset", HTTP_POST, KORU(handleReset));
  server.on("/generate_204", handleNotFound);
  server.on("/gen_204", handleNotFound);
  server.on("/connecttest.txt", handleNotFound);
  server.on("/redirect", handleNotFound);
  server.on("/hotspot-detect.html", handleNotFound);
  server.on("/canonical.html", handleNotFound);
  server.on("/ncsi.txt", handleNotFound);
  server.on("/fwlink", handleNotFound);
  server.onNotFound(handleNotFound);
}

// ============================== WiFi ==============================
// Reliable softAP: no sleep, full TX power, fixed channel, limited clients,
// DNS wildcard + all OS captive probes answered (phones drop "no internet" APs
// when probes fail -> the classic 50/50 join behaviour).
void apCommonFixups() {
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
}

void startAP(const char* why) {
  WiFi.mode(WIFI_AP);
  apCommonFixups();
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, 0, AP_MAXCONN);
  dnsServer.stop();
  dnsServer.setTTL(60);
  dnsServer.start(53, "*", AP_IP);
  dnsActive = true;
  Serial.printf("AP started (%s): SSID=%s IP=%s ch=%d max=%d\n", why, AP_SSID, AP_IP.toString().c_str(), AP_CHANNEL, AP_MAXCONN);
}

bool trySTAConnect() {
  if (!cfgSsid.length()) return false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(sanitizeHostname(cfgName).c_str());
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
  Serial.printf("Connecting to %s ...\n", cfgSsid.c_str());
  for (int t = 0; t < STA_TIMEOUT_SEC * 10; t++) {
    if (WiFi.status() == WL_CONNECTED) break;
    ekranWifiBaglan(cfgSsid, t / 10 + 1, STA_TIMEOUT_SEC, (uint8_t)t);
    if (t % 10 == 0) Serial.printf("  wifi ... %d/%ds\n", t / 10 + 1, STA_TIMEOUT_SEC);
    setLEDs(false, ((t / 5) % 2 == 0), false);
    delay(100);
  }
  setLEDs(false, false, false);
  if (WiFi.status() == WL_CONNECTED) {
    staIP = WiFi.localIP().toString();
    wifiRssi = WiFi.RSSI();
    Serial.printf("STA connected: %s RSSI=%d\n", staIP.c_str(), wifiRssi);
    ekranWifiBaglandi(staIP);
    delay(900);
    return true;
  }
  Serial.println("STA connect failed -> fallback AP");
  return false;
}

void startFallbackAP() {
  WiFi.mode(WIFI_AP_STA);  // keep STA retrying in background
  apCommonFixups();
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, 0, AP_MAXCONN);
  if (cfgSsid.length()) WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
  dnsServer.stop();
  dnsServer.setTTL(60);
  dnsServer.start(53, "*", AP_IP);
  dnsActive = true;
  Serial.printf("Fallback AP: %s -> http://%s\n", AP_SSID, AP_IP.toString().c_str());
}

// ============================== LCD layouts ==============================
// Klasik:
//   ISI:XX.X C [OK]
//   HAVA: XXXX [-------]
//   NEM: XX.X%
//   <IP / Calisma Suresi / GUNCELLEME - 15s rotate>
// Kompakt:
//   [DEVICE NAME]
//   XX.X C / %XX / XXXX
//   ---- TEMIZ/UYARI/TEHLIKE ----
//   <IP / SSID / Sure / Surum - 15s rotate>
String barGraph(int pct) {
  int bars = map(constrain(pct, 0, 100), 0, 100, 0, 11);
  String s = "[";
  for (int i = 0; i < 11; i++) s += (i < bars) ? "#" : "-";
  s += "]";
  return s;
}

String row3Text() {
  if (infoPage == 2 && updateAvail) {
    return "GUNCELLEME VAR! v" + latestVer;
  }
  if (infoPage == 1) {
    return "Calisma Suresi: " + fmtUptime(millis() - bootMs);
  }
  return "IP:" + mgmtIP();
}

String compactRow3(int p) {
  bool sta = (devMode == MODE_STA);
  // order: IP, [SSID if STA], Sure, Surum
  if (p == 0) return "IP : " + mgmtIP();
  if (sta) {
    if (p == 1) return "SSID : " + WiFi.SSID();
    if (p == 2) return "Sure: " + fmtSure();
    return updateAvail ? ("Guncelleme: v" + latestVer) : "En Guncel Surum!";
  }
  if (p == 1) return "Sure: " + fmtSure();
  return updateAvail ? ("Guncelleme: v" + latestVer) : "En Guncel Surum!";
}

// ============================== calibration ==============================
void warmupAndCalibrate() {
  // Warmup countdown
  unsigned long totalWarmMs = (unsigned long)cfgWarmupSec * 1000UL;
  uint8_t wTick = 0;
  for (int s = cfgWarmupSec; s > 0; s--) {
    Serial.printf("MQ-2 warmup: %ds\n", s);
    setLEDs(false, (s % 2 == 0), false);
    for (int k = 0; k < 10; k++) {  // keep portal alive during warmup
      unsigned long remMs = (unsigned long)(s - 1) * 1000UL + (unsigned long)(10 - k) * 100UL;
      ekranIsinma(remMs, totalWarmMs, wTick++);
      if (dnsActive) dnsServer.processNextRequest();
      server.handleClient();
      delay(100);
    }
  }
  setLEDs(false, false, false);

  // Baseline in clean air
  Serial.println("Calibrating MQ-2 baseline in clean air...");
  long sum = 0;
  int mn = 99999, mx = -99999;
  const int calSamples = 20;
  uint8_t calTick = 0;
  for (int i = 0; i < calSamples; i++) {
    int v = readMQ2AnalogAveraged(5);
    sum += v;
    mn = min(mn, v); mx = max(mx, v);
    ekranKalibrasyon("TEMIZ HAVA AYARI", "Gaz sensoru baz olcumu", i + 1, calSamples * 2,
                     "AO = " + String(v), calTick++);
    Serial.printf(" cal %d/%d AO=%d\n", i + 1, calSamples, v);
    if (dnsActive) dnsServer.processNextRequest();
    server.handleClient();
  }
  MQ2_BASELINE = (int)(sum / calSamples);
  recomputeThresholds();   // the sensor task must not compare the new baseline with old limits
  // IR (A1) + LDR (A2) ambient calibration: mean + spread -> warn/alarm deltas
  long irSum = 0, ldrSum = 0; int irMn = 99999, irMx = -99999, ldrMn = 99999, ldrMx = -99999;
  for (int i = 0; i < calSamples; i++) {
    int iv = readAnalogAveraged(IR_PIN, 5);
    int lv = readAnalogAveraged(LDR_PIN, 5);
    irSum += iv; ldrSum += lv;
    irMn = min(irMn, iv); irMx = max(irMx, iv);
    ldrMn = min(ldrMn, lv); ldrMx = max(ldrMx, lv);
    ekranKalibrasyon("TEMIZ HAVA AYARI", "Ortam IR / Isik olcumu", calSamples + i + 1, calSamples * 2,
                     "IR:" + String(iv) + "  LDR:" + String(lv), calTick++);
    if (dnsActive) dnsServer.processNextRequest();
    server.handleClient();
  }
  cfgIrBase = (int)(irSum / calSamples);
  cfgLdrBase = (int)(ldrSum / calSamples);
  int irSpread = irMx - irMn, ldrSpread = ldrMx - ldrMn;
  // warn >= 3x ambient spread (min 300/400), alarm >= 6x spread (min 700/800):
  // steady flashlight/sun shifts are absorbed into base on next recal; sudden
  // spikes are rejected at runtime by persistence + cross-check, not here.
  cfgIrWarnD = constrain(max(300, irSpread * 3), 100, 2000);
  cfgIrAlarmD = constrain(max(700, irSpread * 6), 200, 3000);
  cfgLdrWarnD = constrain(max(400, ldrSpread * 3), 100, 2000);
  cfgLdrAlarmD = constrain(max(800, ldrSpread * 6), 200, 3000);
  persistConfig(true);  // run mode: setup already done
  recomputeThresholds();

  // Sensor sanity checks
  mqOK = true; mqFault = "";
  if (MQ2_BASELINE <= 20) { mqOK = false; mqFault = "AO ~0: AO kablosu/bolucu kontrol (GND kisa devre?)"; }
  else if (MQ2_BASELINE >= 4000) { mqOK = false; mqFault = "AO ~max: 5V direkt ADC'ye mi? bolucu yok?"; }
  else if ((mx - mn) < 5) { mqOK = false; mqFault = "AO kalibrasyonda sabit: isitici/kablo supheli"; }
  // IR/LDR rail checks (append, don't overwrite MQ faults)
  if (cfgIrBase <= 20 || cfgIrBase >= 4080) { mqOK = false; mqFault += (mqFault.length() ? " | " : "") + String("IR A1 railde: kablo/kutup kontrol"); }
  else if (irSpread < 3) { mqOK = false; mqFault += (mqFault.length() ? " | " : "") + String("IR A1 sabit: sensor olu/supheli"); }
  if (cfgLdrBase <= 20 || cfgLdrBase >= 4080) { mqOK = false; mqFault += (mqFault.length() ? " | " : "") + String("LDR A2 railde: kablo/isik kontrol"); }
  // DHT check
  // The sensor task already reads the DHT every 2s; two tasks reading it at once
  // corrupts the reading. Give it a moment if it has no valid value yet.
  for (int i = 0; i < 25 && !dhtOK; i++) delay(100);

  Serial.printf("Baseline AO=%d (min=%d max=%d) -> WARN=%d ALARM=%d DHT=%s MQ=%s\n",
    MQ2_BASELINE, mn, mx, MQ2_WARN_RAW, MQ2_ALARM_RAW,
    dhtOK ? "OK" : "FAIL", mqOK ? "OK" : mqFault.c_str());
  Serial.printf("IR base=%d W=%d A=%d | LDR base=%d W=%d A=%d\n",
    IR_BASE, IR_WARN_RAW, IR_ALARM_RAW, LDR_BASE, LDR_WARN_RAW, LDR_ALARM_RAW);

  ekranKalibrasyonOzet();
  delay(3800);
  ekranSifirla();
}

void doQuickRecal() {
  needRecal = false;
  calibrating = true;
  Serial.println("Quick recalibration...");
  long sum = 0, irS = 0, ldrS = 0;
  for (int i = 0; i < 10; i++) {
    int v = readMQ2AnalogAveraged(5);
    int iv = readAnalogAveraged(IR_PIN, 5);
    int lv = readAnalogAveraged(LDR_PIN, 5);
    sum += v; irS += iv; ldrS += lv;
    ekranKalibrasyon("YENIDEN KALIBRASYON", "Temiz hava baz seviyesi", i + 1, 10,
                     "AO:" + String(v) + "  IR:" + String(iv), (uint8_t)i);
    delay(200);
  }
  MQ2_BASELINE = (int)(sum / 10);
  cfgIrBase = (int)(irS / 10);
  cfgLdrBase = (int)(ldrS / 10);
  persistConfig(true);
  recomputeThresholds();
  Serial.printf("New baseline AO=%d W=%d A=%d | IR=%d LDR=%d\n", MQ2_BASELINE, MQ2_WARN_RAW, MQ2_ALARM_RAW, cfgIrBase, cfgLdrBase);
  ekranBilgi("KALIBRASYON TAMAM", "Yeni Baz AO: " + String(MQ2_BASELINE),
             "Uyari: " + String(MQ2_WARN_RAW) + "  Alarm: " + String(MQ2_ALARM_RAW), "Izleme devam ediyor...");
  delay(1200);
  ekranSifirla();
  calibrating = false;
}

// ============================== setup-mode loop (never returns except via reboot) ==============================
void setupModeLoop() {
  Serial.println("Setup mode: join AP and open http://192.168.4.1");
  uint8_t apStep = 0;
  unsigned long lastApTick = 0;
  while (true) {
    if (dnsActive) dnsServer.processNextRequest();
    server.handleClient();
    unsigned long now = millis();
    if (!otaBusy && (now - lastApTick >= 100 || lastApTick == 0)) {
      lastApTick = now;
      ekranKurulumModu(apStep++);
      setLEDs(false, (now / 500) % 2 == 0, false);
    }
    // Serial keys still work in setup
    while (Serial.available()) {
      char c = (char)Serial.read();
      if (c == 'w' || c == 'W') { factoryReset(); rebootWithNotice("Fabrika ayarlari"); }
      if (c == 'r' || c == 'R') { rebootWithNotice("Seriden istendi"); }
    }
    delay(20);
  }
}

// ============================== restart notice ==============================
// Every reboot path shows this first so the user isn't left guessing.
void showRestartScreen(const String& why) {
  setLEDs(false, true, false);
  ekranYenidenBaslat(why);
}

void rebootWithNotice(const String& why) {
  Serial.println("Reboot: " + why);
  showRestartScreen(why);
  ESP.restart();
}

// ============================== serial ==============================
void handleSerialToggle() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == 'b' || c == 'B') {
      buzzerEnabled = !buzzerEnabled;
      prefs.begin("gasmon", false);
      prefs.putBool("buzz", buzzerEnabled);
      prefs.end();
      Serial.printf("Buzzer %s\n", buzzerEnabled ? "ON" : "OFF");
      if (!buzzerEnabled) buzzerOff();
    } else if (c == '1') {
      buzzerEnabled = true;
      prefs.begin("gasmon", false); prefs.putBool("buzz", true); prefs.end();
      Serial.println("Buzzer ON");
    } else if (c == '0') {
      buzzerEnabled = false;
      prefs.begin("gasmon", false); prefs.putBool("buzz", false); prefs.end();
      buzzerOff();
      Serial.println("Buzzer OFF");
    } else if (c == 'r' || c == 'R') {
      rebootWithNotice("Seriden istendi");
    } else if (c == 'w' || c == 'W') {
      factoryReset();
      rebootWithNotice("Fabrika ayarlari");
    }
  }
}

// ============================== sensor task (core 0) ==============================
// The ESP32 has 2 cores: fast sampling + fusion runs here on core 0 at a fixed
// 500ms cadence, while the loop task (core 1) serves the web UI, LCD, tiers and
// OTA. Scalar globals are single-word (lock-free safe); only the fast ring
// index is guarded by fastMux. LEDs/buzzer yield while calibrating or in setup
// (those modes drive the LEDs themselves).
void sensorTaskFn(void* arg) {
  (void)arg;
  TickType_t prev = xTaskGetTickCount();
  // stagger: let setup() finish pin/ADC init before first read
  vTaskDelayUntil(&prev, pdMS_TO_TICKS(500));
  for (;;) {
    unsigned long now = millis();

    // DHT22 every ~2s
    if (++stDhtTick >= 4) {
      stDhtTick = 0;
      float h = dht.readHumidity();
      float t = dht.readTemperature();
      if (!isnan(h) && !isnan(t)) { dhtHum = h; dhtTempC = t; dhtOK = true; }
      else { dhtOK = false; }
    }

    lastAO = readMQ2AnalogAveraged(10);
    lastVolts = lastAO * (3.3f / 4095.0f);
    lastPct = map(constrain(lastAO, 0, 4095), 0, 4095, 0, 100);
    lastD0 = digitalRead(D0);
    // IR + LDR with EMA smoothing (kills single-sample spikes)
    int irRaw = readAnalogAveraged(IR_PIN, 8);
    int ldrRaw = readAnalogAveraged(LDR_PIN, 8);
    irPushSample(irRaw);
    if (irEMA < 0) irEMA = irRaw; else irEMA = 0.7f * irEMA + 0.3f * irRaw;
    if (ldrEMA < 0) ldrEMA = ldrRaw; else ldrEMA = 0.7f * ldrEMA + 0.3f * ldrRaw;
    int prevIR = lastIR, prevLDR = lastLDR;
    lastIR = (int)irEMA; lastLDR = (int)ldrEMA;
    // Flashlight-fool detector: LDR jumps fast while IR barely moves
    if (abs(lastLDR - prevLDR) > 1200 && abs(lastIR - prevIR) < 150) {
      flashFoolUntil = now + 30000UL;
    }
    flashFool = (now < flashFoolUntil);
    // Gas trend predictor (AO/min)
    if (stAoPrev >= 0 && stAoPrevMs > 0) {
      float dtMin = (now - stAoPrevMs) / 60000.0f;
      if (dtMin > 0.2f) {
        float inst = (lastAO - stAoPrev) / dtMin;
        gasTrend = 0.8f * gasTrend + 0.2f * inst;
        stAoPrev = lastAO; stAoPrevMs = now;
      }
    } else { stAoPrev = lastAO; stAoPrevMs = now; }
    // Danger Index + fusion
    dangerIdx = computeDangerIndex(lastAO, dhtTempC, dhtHum, lastIR, lastLDR);
    diLevel = diToLevel(dangerIdx, diLevel);
    stIrPersist = (lastIR >= IR_WARN_RAW) ? min(stIrPersist + 1, 10) : 0;
    stLdrPersist = (!flashFool && lastLDR >= LDR_WARN_RAW) ? min(stLdrPersist + 1, 10) : 0;
    bool irFire = (stIrPersist >= 3 && lastIR >= IR_ALARM_RAW && irFlicker > 8000
                   && !isnan(dhtTempC) && dhtTempC > (isnan(lastTempC) ? 99 : lastTempC + 1.0f));

    bool gasDigital = (lastD0 == LOW);
    bool gasAnalog = (lastAO >= MQ2_ALARM_RAW);
    bool warnAnalog = (lastAO >= MQ2_WARN_RAW);
    bool gas = gasDigital || gasAnalog;
    bool warn = warnAnalog && !gas;
    int gasLevel = gas ? 2 : (warn || gasDigital ? 1 : 0);
    if (gasDigital && !warnAnalog && !gasAnalog) gasLevel = 1;
    level = gasLevel;
    if (diLevel > level) level = diLevel;
    if (irFire && level < 1) level = 1;
    // Baseline not measured yet (boot warm-up): a cold MQ-2 reads high, don't report a false alarm
    if (calibrating && MQ2_BASELINE == 0) { level = 0; diLevel = 0; dangerIdx = 0; }
    if (!isnan(dhtTempC)) {
      if (isnan(lastTempC)) lastTempC = dhtTempC;
      else lastTempC = 0.99f * lastTempC + 0.01f * dhtTempC;
    }

    // Live ring push (0.5s)
    FastPt p;
    p.ao = (int16_t)constrain(lastAO, 0, 4095);
    p.t = isnan(dhtTempC) ? (int16_t)-9999 : (int16_t)constrain((int)(dhtTempC * 10), -500, 1500);
    p.h = isnan(dhtHum) ? (int16_t)-1 : (int16_t)constrain((int)dhtHum, 0, 100);
    p.ir = (int16_t)constrain(lastIR, 0, 4095);
    p.ldr = (int16_t)constrain(lastLDR, 0, 4095);
    p.di = (int16_t)constrain(dangerIdx, 0, 100);
    taskENTER_CRITICAL(&fastMux);
    fastRing[fastIdx] = p;
    fastIdx = (fastIdx + 1) % FAST_N;
    if (fastCount < FAST_N) fastCount++;
    taskEXIT_CRITICAL(&fastMux);

    if (devMode != MODE_SETUP && !calibrating && !otaBusy) {
      static unsigned long lastBlink = 0;
      static bool phase = false;
      if (now - lastBlink > 400) { lastBlink = now; phase = !phase; }
      if (level == 2) setLEDs(false, false, phase);
      else if (level == 1) setLEDs(false, true, false);
      else setLEDs(true, false, false);
      handleBuzzer(level);

      static unsigned long lastLogMs = 0;
      if (now - lastLogMs >= 5000) {
        lastLogMs = now;
        Serial.printf("AO=%d D0=%d base=%d W=%d A=%d lvl=%d %s T=%.1fC H=%.0f%% IR=%d LDR=%d DI=%d trend=%+.0f/min %s\n",
          lastAO, lastD0, MQ2_BASELINE, MQ2_WARN_RAW, MQ2_ALARM_RAW,
          level, levelName(level).c_str(),
          isnan(dhtTempC) ? -99 : dhtTempC, isnan(dhtHum) ? -99 : dhtHum,
          lastIR, lastLDR, dangerIdx, gasTrend, flashFool ? "FLASHFOOL " : "");
      }
    } else {
      handleBuzzer(0);   // don't leave a tone hanging when calibration / OTA starts mid-beep
    }
    vTaskDelayUntil(&prev, pdMS_TO_TICKS(500));
  }
}

// ============================== arduino entry ==============================
void setup() {
  bootMs = millis();
  Serial.begin(115200);
  delay(500);
  Serial.println("\nESP32 Gas Monitor (ILI9341 320x240 TFT + MQ-2 + DHT22 + IR + LDR + web panel)");
  Serial.printf("Pins: AO=A0=%d D0=%d IR=A1=%d LDR=A2=%d RED=D15=%d YEL=D14=%d GRN=D13=%d BZ=D12=%d DHT=D4=%d\n",
    (int)AO, (int)D0, (int)IR_PIN, (int)LDR_PIN, (int)D15, (int)D14, (int)D13, (int)D12, (int)D4);
  Serial.printf("TFT: SCK=%d MOSI=%d MISO=%d CS=%d DC=%d RST=%d\n",
    TFT_SCLK, TFT_MOSI, TFT_MISO, TFT_CS, TFT_DC, TFT_RST);
  Serial.println("Serial: 'b' buzzer, '1'/'0' on/off, 'r' reboot, 'w' factory reset");

  for (int i = 0; i < HIST_N; i++) { histAO[i] = -1; histT[i] = NAN; histH[i] = NAN; histIR[i] = 0; histLDR[i] = 0; histDI[i] = 0; }
  bufMin = (AggPt*)malloc(sizeof(AggPt) * MIN_N);
  bufHr = (AggPt*)malloc(sizeof(AggPt) * HR_N);
  bufDay = (AggPt*)malloc(sizeof(AggPt) * DAY_N);
  if (bufMin) { for (int i = 0; i < MIN_N; i++) bufMin[i] = {-1,-9999,-1,0,0,0}; }
  if (bufHr) { for (int i = 0; i < HR_N; i++) bufHr[i] = {-1,-9999,-1,0,0,0}; }
  if (bufDay) { for (int i = 0; i < DAY_N; i++) bufDay[i] = {-1,-9999,-1,0,0,0}; }
  lastMinPush = lastHrPush = lastDayPush = lastTierSave = millis();

  loadConfig();
  eslesmeYukle();

  ekranBaslat();

  dht.begin();
  pinMode(D12, OUTPUT);
  digitalWrite(D12, LOW);
  pinMode(D13, OUTPUT); pinMode(D14, OUTPUT); pinMode(D15, OUTPUT);
  setLEDs(false, false, true); delay(300);
  setLEDs(false, true, false); delay(300);
  setLEDs(true, false, false); delay(300);
  setLEDs(false, false, false);

  pinMode(D0, INPUT_PULLUP);  // MQ-2 DO (LOW = gas)
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  // Core 0: fast sensor sampling; loop() stays on core 1 for web/TFT/tiers.
  calibrating = true;   // no alarm / LEDs / buzzer / cloud report until the baseline is known
  xTaskCreatePinnedToCore(sensorTaskFn, "sens", 6144, NULL, 1, NULL, 0);

  // ---- First boot? -> setup AP + portal ----
  if (!cfgDone) {
    devMode = MODE_SETUP;
    startAP("first-boot");
    setupWebRoutes();
    startOtaServices();
    MDNS.begin(sanitizeHostname(cfgName).c_str());
    ekranKurulumModu(0);
    setupModeLoop();  // blocks until user saves (which reboots)
  }

  // ---- Configured: try STA, fallback to own AP ----
  if (trySTAConnect()) {
    devMode = MODE_STA;
  } else {
    devMode = MODE_FALLBACK;
    startFallbackAP();
    for (int t = 0; t < 30; t++) {
      ekranYedekAP((uint8_t)t);
      delay(100);
    }
  }
  tierLoad();  // restore long-range history survived from previous runtime
  setupWebRoutes();
  startOtaServices();
  if (dnsActive) { dnsServer.stop(); dnsServer.start(53, "*", AP_IP); }
  String host = sanitizeHostname(cfgName);
  WiFi.setHostname(host.c_str());
  MDNS.begin(host.c_str());
  Serial.printf("Web panel: http://%s/ (http://%s.local/)\n", mgmtIP().c_str(), host.c_str());
  bulutBaslat();   // internet bağlantısı (ayarlıysa) - ayrı görevde çalışır

  calibrating = true;
  warmupAndCalibrate();
  calibrating = false;
  lastUpdTry = 0;  // allow the first automatic check ~2 min after boot
  ekranSifirla();
  Serial.println("Running. Open the web panel for history + settings.");
}

void loop() {
  if (dnsActive) dnsServer.processNextRequest();
  server.handleClient();
  handleSerialToggle();
  if (needRecal && !otaBusy) doQuickRecal();

  unsigned long now = millis();

  // Safety: never leave the LCD stuck on the OTA screen if an upload dies
  // without firing onEnd (e.g. Update.begin failed).
  static unsigned long otaIdleAt = 0;
  if (otaBusy && !cpOta.isUpdating()) {
    if (!otaIdleAt) otaIdleAt = now;
    else if (now - otaIdleAt > 5000) { otaBusy = false; otaIdleAt = 0; }
  } else {
    otaIdleAt = 0;
  }

  // NOTE: DHT + sensor sampling/fusion now runs on core 0 (sensorTaskFn) at a
  // fixed 500ms cadence. loop() on core 1 only consumes the snapshot below.

  // History push every 5s (+ tier aggregation)
  if (now - lastHistMs >= HIST_INTERVAL_MS || lastHistMs == 0) {
    lastHistMs = now;
    histAO[histIdx] = lastAO;
    histT[histIdx] = dhtTempC;
    histH[histIdx] = dhtHum;
    histIR[histIdx] = lastIR;
    histLDR[histIdx] = lastLDR;
    histDI[histIdx] = dangerIdx;
    histIdx = (histIdx + 1) % HIST_N;
    if (histCount < HIST_N) histCount++;
    // minute / hour / day accumulators
    accAO += lastAO; accIR += lastIR; accLDR += lastLDR; accDI += dangerIdx;
    if (!isnan(dhtTempC)) { accT += dhtTempC; accTN++; } if (!isnan(dhtHum)) { accH += dhtHum; accHN++; } accN++;
    accHrAO += lastAO; accHrIR += lastIR; accHrLDR += lastLDR; accHrDI += dangerIdx;
    if (!isnan(dhtTempC)) { accHrT += dhtTempC; accHrTN++; } if (!isnan(dhtHum)) { accHrH += dhtHum; accHrHN++; } accHrN++;
    accDayAO += lastAO; accDayIR += lastIR; accDayLDR += lastLDR; accDayDI += dangerIdx;
    if (!isnan(dhtTempC)) { accDayT += dhtTempC; accDayTN++; } if (!isnan(dhtHum)) { accDayH += dhtHum; accDayHN++; } accDayN++;
    if (bufMin && now - lastMinPush >= 60000UL && accN > 0) {
      lastMinPush = now;
      float at = accTN ? accT / accTN : NAN, ah = accHN ? accH / accHN : NAN;
      bufMin[minIdx] = makeAgg((int)(accAO/accN), at, ah, (int)(accIR/accN), (int)(accLDR/accN), (int)(accDI/accN));
      minIdx = (minIdx + 1) % MIN_N; if (minCount < MIN_N) minCount++;
      accAO = accIR = accLDR = accDI = 0; accT = accH = 0; accN = accTN = accHN = 0;
    }
    if (bufHr && now - lastHrPush >= 3600000UL && accHrN > 0) {
      lastHrPush = now;
      bufHr[hrIdx] = makeAgg((int)(accHrAO/accHrN), accHrTN ? accHrT/accHrTN : NAN, accHrHN ? accHrH/accHrHN : NAN, (int)(accHrIR/accHrN), (int)(accHrLDR/accHrN), (int)(accHrDI/accHrN));
      hrIdx = (hrIdx + 1) % HR_N; if (hrCount < HR_N) hrCount++;
      accHrAO = accHrIR = accHrLDR = accHrDI = 0; accHrT = accHrH = 0; accHrN = accHrTN = accHrHN = 0;
    }
    if (bufDay && now - lastDayPush >= 86400000UL && accDayN > 0) {
      lastDayPush = now;
      bufDay[dayIdx] = makeAgg((int)(accDayAO/accDayN), accDayTN ? accDayT/accDayTN : NAN, accDayHN ? accDayH/accDayHN : NAN, (int)(accDayIR/accDayN), (int)(accDayLDR/accDayN), (int)(accDayDI/accDayN));
      dayIdx = (dayIdx + 1) % DAY_N; if (dayCount < DAY_N) dayCount++;
      accDayAO = accDayIR = accDayLDR = accDayDI = 0; accDayT = accDayH = 0; accDayN = accDayTN = accDayHN = 0;
    }
    if (now - lastTierSave >= 600000UL) { lastTierSave = now; tierSave(); }
    // Delayed first update check (~2 min after boot), then every 6h
    if (!otaBusy) {
      if (!firstUpdDone && now - bootMs > 120000) { firstUpdDone = true; checkForUpdate(true); }
      else if (firstUpdDone) checkForUpdate(false);
    }
    // If STA dropped, keep AP fallback reachable info fresh
    if (devMode == MODE_STA && WiFi.status() != WL_CONNECTED) {
      Serial.println("STA lost -> enabling fallback AP");
      devMode = MODE_FALLBACK;
      startFallbackAP();
    } else if (devMode == MODE_FALLBACK && WiFi.status() == WL_CONNECTED) {
      staIP = WiFi.localIP().toString();
      devMode = MODE_STA;
      dnsServer.stop(); dnsActive = false;
      WiFi.softAPdisconnect(true);   // back on WiFi: close the fallback AP
      Serial.printf("STA reconnected: %s\n", staIP.c_str());
    }
  }

  // TFT refresh 500ms (paused while OTA draws its own progress screen)
  if (now - lastLcdMs >= 500 && !otaBusy) {
    lastLcdMs = now;
    if (!eslesmeEkrani()) ekranGuncelle();   // eşleştirme kodu varsa o gösterilir
  }

  delay(5);
}
