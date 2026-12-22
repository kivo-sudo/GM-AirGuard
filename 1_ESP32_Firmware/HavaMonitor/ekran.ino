// ============================== 320x240 ILI9341 TFT EKRAN ==============================
// Base Deneyap Kart SPI TFT modulu (dokunmatik kullanilmaz):
//   TFT_SCLK -> D5   (GPIO 19)
//   TFT_MOSI -> D7   (GPIO 5)
//   TFT_MISO -> D6   (GPIO 18, istege bagli)
//   TFT_CS   -> D1   (GPIO 22)
//   TFT_DC   -> DAC1 (GPIO 25)
//   TFT_RST  -> DAC2 (GPIO 26)
//   VCC / LED -> 3V3, GND -> GND

// RGB565 Carbon Instrument renk paleti
#define TC_BG      0x0841  // derin karbon arka plan
#define TC_HEADER  0x10A2  // ust / alt cubuk
#define TC_PANEL   0x18E4  // kart yuzeyi
#define TC_PANEL2  0x2946  // kenarlik / bos ray
#define TC_PANEL3  0x39E8  // ince ayirici
#define TC_TEXT    0xF7BE  // parlak beyaz-gri yazi
#define TC_MUTED   0x94B2  // ikincil gri-mavi yazi
#define TC_ACCENT  0x2EBB  // teal vurgu (#2DD4BF)
#define TC_ACC_DIM 0x0B29  // koyu teal parlama
#define TC_OK      0x262B  // yesil (#22C55E)
#define TC_WARN    0xF4E1  // kehribar (#F59E0B)
#define TC_BAD     0xEA28  // kirmizi (#EF4444)
#define TC_BAD_DK  0x7800  // koyu kirmizi (alarm yanip sonme)
#define TC_TEMP    0xFD20  // sicaklik turuncusu
#define TC_HUM     0x3DFD  // nem mavisi
#define TC_WHITE   0xFFFF
#define TC_BLACK   0x0000

#define TFT_W 320
#define TFT_H 240

// Montserrat font hiyerarsisi (fonts_montserrat.h)
#define F_XS (&MontserratSemiBold7pt7b)
#define F_SM (&MontserratSemiBold9pt7b)
#define F_MD (&MontserratBold12pt7b)
#define F_LG (&MontserratBold20pt7b)

static SemaphoreHandle_t tftMux = nullptr;

enum EkranModu {
  EKR_YOK = 0,
  EKR_KURULUM,
  EKR_WIFI,
  EKR_WIFI_OK,
  EKR_WIFI_TEST,
  EKR_YEDEK_AP,
  EKR_ISINMA,
  EKR_KALIB,
  EKR_OZET,
  EKR_BILGI,
  EKR_REBOOT,
  EKR_OTA,
  EKR_CALIS,
  EKR_ESLESME
};

static EkranModu ekrMod = EKR_YOK;
static int ekrCalisUi = -1;
static unsigned long ekrSonGrafikMs = 0;

// Kismi yeniden cizim onbellekleri
static String ckHeaderTitle = "\x01";
static int    ckHeaderLvl = -1;
static bool   ckHeaderFlash = false;
static int    ckHeaderWifi = -1;
static int    ckHeaderRssiB = -1;
static int    ckHeaderBulut = -1;

static String ckFooterL = "\x01";
static String ckFooterR = "\x01";

static int    ckDi = -1, ckLvl = -1, ckAo = -1, ckBase = -1, ckPct = -1;
static int    ckIr = -1, ckLdr = -1, ckBuzz = -1, ckFool = -1;
static float  ckTrend = 99999.0f;
static String ckTemp = "\x01", ckHum = "\x01", ckOzel[4] = {"\x01", "\x01", "\x01", "\x01"};
static bool   ckDhtOk = true, ckMqOk = true, ckCompactFlash = false, ckOzelAlarm0 = false;
static String ckCalSub = "\x01", ckCalVal = "\x01";
static int    ckWifiBar = -1, ckWarmBar = -1, ckCalBar = -1, ckOtaBar = -1;
static int    ckWifiSec = -1, ckWarmSec = -1, ckCalStep = -1;
static uint8_t ckSpinStep = 0;

static bool tftLock(uint32_t waitMs = 200) {
  if (!tftMux) return true;
  return xSemaphoreTake(tftMux, pdMS_TO_TICKS(waitMs)) == pdTRUE;
}

static void tftUnlock() {
  if (tftMux) xSemaphoreGive(tftMux);
}

// Turkce UTF-8 ve ozel karakterleri GFX fontlarinin destekledigi ASCII'ye cevirir
String tftAscii(const String& s) {
  String o;
  o.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c >= 32 && c < 127) {
      o += (char)c;
    } else if (c == 0xC3 && i + 1 < s.length()) {
      uint8_t d = (uint8_t)s[++i];
      if      (d == 0x87) o += 'C';
      else if (d == 0xA7) o += 'c';
      else if (d == 0x96) o += 'O';
      else if (d == 0xB6) o += 'o';
      else if (d == 0x9C) o += 'U';
      else if (d == 0xBC) o += 'u';
    } else if (c == 0xC4 && i + 1 < s.length()) {
      uint8_t d = (uint8_t)s[++i];
      if      (d == 0x9E) o += 'G';
      else if (d == 0x9F) o += 'g';
      else if (d == 0xB0) o += 'I';
      else if (d == 0xB1) o += 'i';
    } else if (c == 0xC5 && i + 1 < s.length()) {
      uint8_t d = (uint8_t)s[++i];
      if      (d == 0x9E) o += 'S';
      else if (d == 0x9F) o += 's';
    } else if (c == 0xC2 && i + 1 < s.length()) {
      uint8_t d = (uint8_t)s[++i];
      if      (d == 0xB7) o += '-';
      else if (d == 0xB0) o += ' ';
    } else if (c == 0xE2 && i + 2 < s.length()) {
      uint8_t d1 = (uint8_t)s[i + 1], d2 = (uint8_t)s[i + 2];
      i += 2;
      if (d1 == 0x80 && d2 == 0xA6) o += "...";
      else if (d1 == 0x80 && (d2 == 0x93 || d2 == 0x94)) o += '-';
      else if (d1 == 0x86 && d2 == 0x92) o += "->";
    } else if ((c & 0xE0) == 0xC0 && i + 1 < s.length()) {
      i += 1;
    } else if ((c & 0xF0) == 0xE0 && i + 2 < s.length()) {
      i += 2;
    } else if ((c & 0xF8) == 0xF0 && i + 3 < s.length()) {
      i += 3;
    }
  }
  return o;
}

static uint16_t tftTextWidth(const String& txt, const GFXfont* font) {
  tft.setFont(font);
  tft.setTextSize(1);
  int16_t x1 = 0, y1 = 0;
  uint16_t w = 0, h = 0;
  tft.getTextBounds(txt.c_str(), 0, 0, &x1, &y1, &w, &h);
  return w;
}

// Piksel genisligine sigmayan metnin sonuna "..." ekler
String tftFitText(const String& raw, const GFXfont* font, int16_t maxPx) {
  String s = tftAscii(raw);
  s.trim();
  if (maxPx <= 8) return "";
  if ((int16_t)tftTextWidth(s, font) <= maxPx) return s;

  String ell = "...";
  if ((int16_t)tftTextWidth(ell, font) > maxPx) return ".";
  int len = (int)s.length();
  while (len > 0) {
    String sub = s.substring(0, len);
    while (sub.length() > 0 && sub[sub.length() - 1] == ' ') sub.remove(sub.length() - 1);
    String cand = sub + ell;
    if ((int16_t)tftTextWidth(cand, font) <= maxPx) return cand;
    len--;
  }
  return ell;
}

static uint16_t tftStatusColor(int lvl) {
  if (lvl >= 2) return TC_BAD;
  if (lvl == 1) return TC_WARN;
  return TC_OK;
}

static void tftText(int16_t x, int16_t y, const String& s, uint16_t color, const GFXfont* font) {
  String txt = tftAscii(s);
  if (!txt.length()) return;
  tft.setFont(font);
  tft.setTextSize(1);
  tft.setTextColor(color);
  int16_t x1 = 0, y1 = 0;
  uint16_t w = 0, h = 0;
  tft.getTextBounds(txt.c_str(), 0, 0, &x1, &y1, &w, &h);
  tft.setCursor(x - x1, y - y1);
  tft.print(txt);
}

static void tftTextFit(int16_t x, int16_t y, const String& s, uint16_t color,
                       const GFXfont* font, int16_t maxPx) {
  tftText(x, y, tftFitText(s, font, maxPx), color, font);
}

static void tftTextCenteredFit(int16_t x, int16_t y, int16_t w, int16_t h,
                               const String& s, uint16_t color, const GFXfont* font) {
  String txt = tftFitText(s, font, max(4, w - 4));
  if (!txt.length()) return;
  tft.setFont(font);
  tft.setTextSize(1);
  tft.setTextColor(color);
  int16_t x1 = 0, y1 = 0;
  uint16_t tw = 0, th = 0;
  tft.getTextBounds(txt.c_str(), 0, 0, &x1, &y1, &tw, &th);
  tft.setCursor(x + (w - (int16_t)tw) / 2 - x1,
                y + (h - (int16_t)th) / 2 - y1);
  tft.print(txt);
}

static void tftTextRightFit(int16_t right, int16_t y, const String& s, uint16_t color,
                            const GFXfont* font, int16_t maxPx) {
  String txt = tftFitText(s, font, maxPx);
  if (!txt.length()) return;
  tft.setFont(font);
  tft.setTextSize(1);
  tft.setTextColor(color);
  int16_t x1 = 0, y1 = 0;
  uint16_t tw = 0, th = 0;
  tft.getTextBounds(txt.c_str(), 0, 0, &x1, &y1, &tw, &th);
  tft.setCursor(right - (int16_t)tw - x1, y - y1);
  tft.print(txt);
}

// Sicaklik degerini vektorel derece dairesi ile cizer (orn. "24.8 oC")
static void tftDrawTempValue(int16_t x, int16_t y, const String& val, uint16_t color,
                             const GFXfont* font, bool centered, int16_t boxW = 0, int16_t boxH = 0) {
  String v = tftAscii(val);
  tft.setFont(font);
  tft.setTextSize(1);
  int16_t vx1 = 0, vy1 = 0, cx1 = 0, cy1 = 0;
  uint16_t vw = 0, vh = 0, cw = 0, ch = 0;
  tft.getTextBounds(v.c_str(), 0, 0, &vx1, &vy1, &vw, &vh);
  tft.getTextBounds("C", 0, 0, &cx1, &cy1, &cw, &ch);
  int16_t degGap = 9; // derece dairesi genisligi
  int16_t totalW = (int16_t)vw + degGap + (int16_t)cw;

  int16_t sx = centered ? (x + (boxW - totalW) / 2) : x;
  int16_t sy = centered ? (y + (boxH - (int16_t)vh) / 2) : y;

  tft.setTextColor(color);
  tft.setCursor(sx - vx1, sy - vy1);
  tft.print(v);

  int16_t degCx = sx + (int16_t)vw + 4;
  int16_t degCy = sy + 3;
  tft.drawCircle(degCx, degCy, 2, color);
  if (font == F_MD || font == F_LG) tft.drawCircle(degCx, degCy, 3, color);

  tft.setCursor(sx + (int16_t)vw + degGap - cx1, sy - vy1);
  tft.print("C");
}

// Kalin halka yayi cizer (deg0..deg1 saat yonunde, 0 = saat 12 yukari)
static void tftDrawArcSegment(int16_t cx, int16_t cy, int16_t rOut, int16_t rIn,
                              int16_t deg0, int16_t deg1, uint16_t color) {
  if (deg1 <= deg0) return;
  const int16_t step = 6;
  float a0 = (deg0 - 90) * 0.01745329f;
  int16_t ox0 = cx + (int16_t)lroundf(cosf(a0) * rOut);
  int16_t oy0 = cy + (int16_t)lroundf(sinf(a0) * rOut);
  int16_t ix0 = cx + (int16_t)lroundf(cosf(a0) * rIn);
  int16_t iy0 = cy + (int16_t)lroundf(sinf(a0) * rIn);

  for (int16_t d = deg0 + step; d <= deg1 + step - 1; d += step) {
    int16_t cd = min(d, deg1);
    float a1 = (cd - 90) * 0.01745329f;
    int16_t ox1 = cx + (int16_t)lroundf(cosf(a1) * rOut);
    int16_t oy1 = cy + (int16_t)lroundf(sinf(a1) * rOut);
    int16_t ix1 = cx + (int16_t)lroundf(cosf(a1) * rIn);
    int16_t iy1 = cy + (int16_t)lroundf(sinf(a1) * rIn);
    tft.fillTriangle(ox0, oy0, ox1, oy1, ix1, iy1, color);
    tft.fillTriangle(ox0, oy0, ix1, iy1, ix0, iy0, color);
    ox0 = ox1; oy0 = oy1; ix0 = ix1; iy0 = iy1;
  }
}

// Donen modern spinny bar: rayi cizer ve sadece degisen aci dilimlerini gunceller
static void tftSpinnerInit(int16_t cx, int16_t cy, int16_t rOut, int16_t rIn) {
  tftDrawArcSegment(cx, cy, rOut, rIn, 0, 360, TC_PANEL2);
}

static void tftSpinnerTick(int16_t cx, int16_t cy, int16_t rOut, int16_t rIn,
                           uint8_t step, uint16_t color, uint16_t track = TC_PANEL2) {
  int16_t prevDeg = ((int16_t)((step + 11) % 12)) * 30;
  int16_t curDeg  = ((int16_t)(step % 12)) * 30;
  // Eski kuyruk dilimini sil, yeni bas dilimini ve uclarini ciz
  tftDrawArcSegment(cx, cy, rOut, rIn, prevDeg, prevDeg + 30, track);
  tftDrawArcSegment(cx, cy, rOut, rIn, curDeg, curDeg + 120, color);
}

// Kapsul ilerleme cubugu + akici parlama efekti
static void tftDrawShimmerBar(int16_t x, int16_t y, int16_t w, int16_t h, int pct,
                              uint16_t fill, uint8_t animStep, uint16_t track = TC_PANEL2) {
  pct = constrain(pct, 0, 100);
  int16_t r = max(1, h / 2);
  tft.fillRoundRect(x, y, w, h, r, track);
  int16_t fw = (int16_t)(((int32_t)(w - 2) * pct) / 100);
  if (fw <= 2) return;

  int16_t ir = max(1, (h - 2) / 2);
  tft.fillRoundRect(x + 1, y + 1, fw, h - 2, ir, fill);

  if (fw > 26 && h >= 6) {
    int16_t sw = min(22, fw / 3);
    int16_t span = max(1, fw - sw);
    int16_t sx = x + 1 + (int16_t)(((animStep % 16) * (uint32_t)span) / 15);
    tft.fillRoundRect(sx, y + 2, sw, max(2, h - 4), max(1, (h - 4) / 2), TC_WHITE);
  }
}

// Nayuki QR kodunu beyaz cerceve icinde pikselsiz tasma ile cizer
static void tftDrawQR(int16_t x, int16_t y, int16_t boxSize, const String& payload) {
  uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  bool ok = qrcodegen_encodeText(payload.c_str(), temp, qr,
                                 qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true);
  tft.fillRoundRect(x, y, boxSize, boxSize, 6, TC_WHITE);
  if (!ok) {
    tftTextCenteredFit(x, y, boxSize, boxSize, "QR sığmadı", TC_BAD, F_XS);
    return;
  }
  int sz = qrcodegen_getSize(qr);
  int scale = max(1, (boxSize - 8) / sz);
  int qrPx = sz * scale;
  int ox = x + (boxSize - qrPx) / 2;
  int oy = y + (boxSize - qrPx) / 2;
  for (int qy = 0; qy < sz; qy++) {
    for (int qx = 0; qx < sz; qx++) {
      if (qrcodegen_getModule(qr, qx, qy)) {
        tft.fillRect(ox + qx * scale, oy + qy * scale, scale, scale, TC_BLACK);
      }
    }
  }
}

// Vektorel mikro ikonlar
static int wifiSignalBars(int rssi, bool connected) {
  if (!connected) return 0;
  if (rssi >= -60) return 4;
  if (rssi >= -70) return 3;
  if (rssi >= -82) return 2;
  return 1;
}

static void tftDrawWifiIcon(int16_t x, int16_t y, int bars, bool connected) {
  for (int i = 0; i < 4; i++) {
    int16_t bh = 4 + i * 3;
    int16_t bx = x + i * 5;
    int16_t by = y + 14 - bh;
    uint16_t col = connected ? ((i < bars) ? TC_ACCENT : TC_PANEL2) : ((i == 0) ? TC_WARN : TC_PANEL2);
    tft.fillRoundRect(bx, by, 3, bh, 1, col);
  }
}

static void tftDrawCloudIcon(int16_t x, int16_t y, int state) {
  uint16_t col = (state == 1) ? TC_ACCENT : (state == 2 ? TC_WARN : TC_PANEL2);
  tft.fillCircle(x + 5, y + 8, 4, col);
  tft.fillCircle(x + 11, y + 5, 5, col);
  tft.fillCircle(x + 17, y + 8, 4, col);
  tft.fillRect(x + 5, y + 7, 13, 5, col);
}

static void tftDrawBuzzerIcon(int16_t x, int16_t y, bool on) {
  uint16_t col = on ? TC_WARN : TC_MUTED;
  tft.fillRect(x, y + 4, 4, 5, col);
  tft.fillTriangle(x + 4, y + 4, x + 9, y, x + 9, y + 12, col);
  tft.fillTriangle(x + 4, y + 4, x + 4, y + 8, x + 9, y + 12, col);
  if (on) {
    tft.drawFastVLine(x + 12, y + 4, 5, TC_WARN);
    tft.drawFastVLine(x + 15, y + 2, 9, TC_WARN);
  } else {
    tft.drawLine(x + 11, y + 3, x + 16, y + 9, TC_BAD);
    tft.drawLine(x + 16, y + 3, x + 11, y + 9, TC_BAD);
  }
}

static void tftDrawTempIcon(int16_t x, int16_t y, uint16_t col) {
  tft.drawRoundRect(x + 2, y, 5, 10, 2, col);
  tft.fillCircle(x + 4, y + 11, 3, col);
  tft.fillRect(x + 4, y + 4, 2, 6, col);
}

static void tftDrawHumIcon(int16_t x, int16_t y, uint16_t col) {
  tft.fillTriangle(x + 4, y, x, y + 7, x + 8, y + 7, col);
  tft.fillCircle(x + 4, y + 8, 4, col);
}

static void tftDrawCheckIcon(int16_t cx, int16_t cy, int16_t r, uint16_t col) {
  tft.fillCircle(cx, cy, r, col);
  int16_t s = r / 2;
  tft.drawLine(cx - s, cy, cx - 1, cy + s - 1, TC_BG);
  tft.drawLine(cx - s, cy + 1, cx - 1, cy + s, TC_BG);
  tft.drawLine(cx - 1, cy + s - 1, cx + s + 1, cy - s + 1, TC_BG);
  tft.drawLine(cx - 1, cy + s, cx + s + 1, cy - s + 2, TC_BG);
}

static void tftDrawCrossIcon(int16_t cx, int16_t cy, int16_t r, uint16_t col) {
  tft.fillCircle(cx, cy, r, col);
  int16_t s = max(2, r / 2);
  tft.drawLine(cx - s, cy - s, cx + s, cy + s, TC_WHITE);
  tft.drawLine(cx - s + 1, cy - s, cx + s, cy + s - 1, TC_WHITE);
  tft.drawLine(cx + s, cy - s, cx - s, cy + s, TC_WHITE);
  tft.drawLine(cx + s - 1, cy - s, cx - s, cy + s - 1, TC_WHITE);
}

void ekranSifirla() {
  ekrMod = EKR_YOK;
  ekrCalisUi = -1;
  ekrSonGrafikMs = 0;
  ckHeaderTitle = "\x01";
  ckHeaderLvl = -1;
  ckHeaderFlash = false;
  ckHeaderWifi = -1;
  ckHeaderRssiB = -1;
  ckHeaderBulut = -1;
  ckFooterL = "\x01";
  ckFooterR = "\x01";
  ckDi = -1; ckLvl = -1; ckAo = -1; ckBase = -1; ckPct = -1;
  ckIr = -1; ckLdr = -1; ckBuzz = -1; ckFool = -1;
  ckTrend = 99999.0f;
  ckTemp = "\x01"; ckHum = "\x01";
  for (int i = 0; i < 4; i++) ckOzel[i] = "\x01";
  ckCompactFlash = false; ckOzelAlarm0 = false;
  ckCalSub = "\x01"; ckCalVal = "\x01";
  ckWifiBar = -1; ckWarmBar = -1; ckCalBar = -1; ckOtaBar = -1;
  ckWifiSec = -1; ckWarmSec = -1; ckCalStep = -1;
}

void ekranBaslat() {
  if (!tftMux) tftMux = xSemaphoreCreateMutex();
  if (!tftLock(500)) return;
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
  tft.begin(30000000);
  tft.setRotation(1);
  tft.setTextWrap(false);
  tft.cp437(false);

  tft.fillScreen(TC_BG);
  tft.fillRect(0, 0, TFT_W, 3, TC_ACCENT);
  tft.fillRect(0, TFT_H - 3, TFT_W, 3, TC_ACCENT);

  // Ust dairesel spinny + merkez nabiz ikonu
  tftSpinnerInit(160, 62, 24, 18);
  tft.drawLine(146, 62, 152, 62, TC_ACCENT);
  tft.drawLine(152, 62, 156, 52, TC_ACCENT);
  tft.drawLine(156, 52, 162, 72, TC_ACCENT);
  tft.drawLine(162, 72, 166, 62, TC_ACCENT);
  tft.drawLine(166, 62, 174, 62, TC_ACCENT);

  tftTextCenteredFit(10, 96, 300, 26, "HAVA MONITORU", TC_TEXT, F_MD);
  tftTextCenteredFit(14, 128, 292, 20, cfgName + "  -  v" + String(FIRMWARE_VERSION), TC_ACCENT, F_SM);
  tftTextCenteredFit(14, 154, 292, 18, "Deneyap Kart  -  ILI9341 320x240", TC_MUTED, F_XS);

  for (uint8_t step = 0; step < 20; step++) {
    tftSpinnerTick(160, 62, 24, 18, step, TC_ACCENT);
    int pct = ((step + 1) * 100) / 20;
    tftDrawShimmerBar(50, 186, 220, 12, pct, TC_ACCENT, step);
    delay(55);
  }
  delay(150);
  ekranSifirla();
  tftUnlock();
}

static void drawAPModeInternal(int modInt, const String& title, uint16_t accCol, uint8_t animStep) {
  EkranModu mod = (EkranModu)modInt;
  if (ekrMod != mod) {
    ekrMod = mod;
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, mod == EKR_YEDEK_AP ? TC_BAD_DK : TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, accCol);
    tftTextFit(10, 7, title, TC_TEXT, F_SM, 272);
    tftSpinnerInit(302, 15, 9, 6);

    // Sol QR: WiFi otomatik baglan
    tft.fillRoundRect(8, 36, 148, 160, 8, TC_PANEL);
    tft.drawRoundRect(8, 36, 148, 160, 8, TC_PANEL2);
    tftTextCenteredFit(12, 41, 140, 16, "1. WIFI BAGLAN", TC_ACCENT, F_XS);
    String wifiQr = "WIFI:T:WPA;S:" + String(AP_SSID) + ";P:" + String(AP_PASS) + ";;";
    tftDrawQR(27, 60, 110, wifiQr);
    tftTextCenteredFit(12, 175, 140, 16, AP_SSID, TC_MUTED, F_XS);

    // Sag QR: Kontrol panelini ac
    tft.fillRoundRect(164, 36, 148, 160, 8, TC_PANEL);
    tft.drawRoundRect(164, 36, 148, 160, 8, TC_PANEL2);
    tftTextCenteredFit(168, 41, 140, 16, "2. PANELI AC", accCol, F_XS);
    tftDrawQR(183, 60, 110, "http://" + AP_IP.toString());
    tftTextCenteredFit(168, 175, 140, 16, "http://" + AP_IP.toString(), TC_MUTED, F_XS);

    // Alt bilgi seridi
    tft.fillRoundRect(8, 204, 304, 28, 7, TC_PANEL);
    tft.drawRoundRect(8, 204, 304, 28, 7, TC_PANEL2);
    tftTextCenteredFit(14, 206, 292, 24,
                       "Ag: " + String(AP_SSID) + "  Sifre: " + String(AP_PASS),
                       TC_TEXT, F_XS);
  }
  tftSpinnerTick(302, 15, 9, 6, animStep, accCol);
}

void ekranKurulumModu(uint8_t animStep) {
  if (!tftLock(50)) return;
  drawAPModeInternal(EKR_KURULUM, "KURULUM MODU - QR TARA", TC_ACCENT, animStep);
  tftUnlock();
}

void ekranYedekAP(uint8_t animStep) {
  if (!tftLock(50)) return;
  drawAPModeInternal(EKR_YEDEK_AP, "WIFI YOK - YEDEK AP", TC_WARN, animStep);
  tftUnlock();
}

void ekranWifiBaglan(const String& ssid, int sec, int totalSec, uint8_t animStep) {
  if (!tftLock(50)) return;
  if (ekrMod != EKR_WIFI) {
    ekrMod = EKR_WIFI;
    ckWifiBar = -1;
    ckWifiSec = -1;
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, TC_ACCENT);
    tftTextFit(10, 7, "WIFI BAGLANTISI", TC_TEXT, F_SM, 290);

    tft.fillRoundRect(12, 42, 296, 182, 10, TC_PANEL);
    tft.drawRoundRect(12, 42, 296, 182, 10, TC_PANEL2);
    tftSpinnerInit(62, 100, 26, 20);
    tftDrawWifiIcon(53, 93, 3, true);
    tftTextFit(104, 62, "AG BAGLANIYOR", TC_MUTED, F_XS, 190);
    tftTextFit(104, 80, ssid, TC_TEXT, F_MD, 190);
    tftTextCenteredFit(22, 188, 276, 18, "Baglanamazsa QR yedek AP acilir.", TC_MUTED, F_XS);
  }

  tftSpinnerTick(62, 100, 26, 20, animStep, TC_ACCENT);
  int pct = totalSec > 0 ? (sec * 100) / totalSec : 0;
  if (sec != ckWifiSec) {
    ckWifiSec = sec;
    tft.fillRect(104, 110, 192, 22, TC_PANEL);
    tftTextFit(104, 112, "Deneme " + String(sec) + " / " + String(totalSec) + " sn", TC_ACCENT, F_SM, 190);
  }
  tftDrawShimmerBar(26, 152, 268, 14, max(6, pct), TC_ACCENT, animStep);
  tftUnlock();
}

void ekranWifiBaglandi(const String& ip) {
  if (!tftLock()) return;
  ekrMod = EKR_WIFI_OK;
  tft.fillScreen(TC_BG);
  tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
  tft.drawFastHLine(0, 30, TFT_W, TC_OK);
  tftTextFit(10, 7, "WIFI BAGLANDI", TC_OK, F_SM, 290);

  tft.fillRoundRect(12, 42, 296, 182, 10, TC_PANEL);
  tft.drawRoundRect(12, 42, 296, 182, 10, TC_OK);
  tftDrawCheckIcon(62, 112, 24, TC_OK);
  tftTextFit(104, 76, "BAGLANTI BASARILI", TC_TEXT, F_MD, 190);
  tftTextFit(104, 112, "IP: " + ip, TC_ACCENT, F_SM, 190);
  tftDrawShimmerBar(26, 166, 268, 12, 100, TC_OK, 8);
  tftUnlock();
}

void ekranWifiTest(const String& ssid, uint8_t animStep) {
  if (!tftLock(50)) return;
  if (ekrMod != EKR_WIFI_TEST) {
    ekrMod = EKR_WIFI_TEST;
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, TC_WARN);
    tftTextFit(10, 7, "WIFI TEST EDILIYOR", TC_TEXT, F_SM, 290);

    tft.fillRoundRect(12, 42, 296, 182, 10, TC_PANEL);
    tft.drawRoundRect(12, 42, 296, 182, 10, TC_PANEL2);
    tftSpinnerInit(62, 104, 24, 18);
    tftTextFit(104, 68, "TEST AG:", TC_MUTED, F_XS, 190);
    tftTextFit(104, 88, ssid, TC_ACCENT, F_MD, 190);
    tftTextFit(104, 122, "Baglanti denemesi...", TC_TEXT, F_SM, 190);
    tftTextCenteredFit(22, 186, 276, 18, "Test bitince kurulum AP geri gelir.", TC_MUTED, F_XS);
  }
  tftSpinnerTick(62, 104, 24, 18, animStep, TC_WARN);
  tftDrawShimmerBar(26, 156, 268, 10, ((animStep * 8) % 90) + 10, TC_WARN, animStep);
  tftUnlock();
}

void ekranBilgi(const String& baslik, const String& l1, const String& l2, const String& l3) {
  if (!tftLock()) return;
  ekrMod = EKR_BILGI;
  tft.fillScreen(TC_BG);
  tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
  tft.drawFastHLine(0, 30, TFT_W, TC_ACCENT);
  tftTextFit(10, 7, baslik, TC_TEXT, F_SM, 296);

  tft.fillRoundRect(12, 44, 296, 180, 10, TC_PANEL);
  tft.drawRoundRect(12, 44, 296, 180, 10, TC_PANEL2);
  tftDrawCheckIcon(160, 76, 16, TC_ACCENT);
  if (l1.length()) tftTextCenteredFit(22, 106, 276, 22, l1, TC_TEXT, F_SM);
  if (l2.length()) tftTextCenteredFit(22, 140, 276, 20, l2, TC_ACCENT, F_SM);
  if (l3.length()) tftTextCenteredFit(22, 178, 276, 18, l3, TC_MUTED, F_XS);
  tftUnlock();
}

void ekranIsinma(unsigned long kalanMs, unsigned long toplamMs, uint8_t animStep) {
  if (!tftLock(50)) return;
  if (ekrMod != EKR_ISINMA) {
    ekrMod = EKR_ISINMA;
    ckWarmSec = -1;
    ckWarmBar = -1;
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, TC_WARN);
    tftTextFit(10, 7, "SENSOR ISINIYOR", TC_WARN, F_SM, 290);

    tft.fillRoundRect(12, 40, 296, 188, 10, TC_PANEL);
    tft.drawRoundRect(12, 40, 296, 188, 10, TC_PANEL2);
    tftDrawArcSegment(160, 108, 46, 38, 0, 360, TC_PANEL2);
    tftSpinnerInit(160, 108, 52, 49);
    tftTextCenteredFit(22, 166, 276, 18, "MQ-2 isiticisi dengeleniyor - havayi temiz tutun", TC_MUTED, F_XS);
  }

  int kalanSn = (int)((kalanMs + 999UL) / 1000UL);
  int pct = toplamMs > 0 ? (int)(((toplamMs - kalanMs) * 100UL) / toplamMs) : 100;
  pct = constrain(pct, 0, 100);

  tftSpinnerTick(160, 108, 52, 49, animStep, TC_WARN, TC_BG);
  if (pct != ckWarmBar) {
    ckWarmBar = pct;
    int deg = (pct * 360) / 100;
    if (deg > 0) tftDrawArcSegment(160, 108, 46, 38, 0, deg, TC_WARN);
  }
  if (kalanSn != ckWarmSec) {
    ckWarmSec = kalanSn;
    tft.fillCircle(160, 108, 35, TC_PANEL);
    tftTextCenteredFit(126, 86, 68, 44, String(kalanSn) + "s", TC_TEXT, F_LG);
  }
  tftDrawShimmerBar(28, 194, 264, 12, max(5, pct), TC_WARN, animStep);
  tftUnlock();
}

void ekranKalibrasyon(const String& baslik, const String& alt, int adim, int toplam,
                      const String& deger, uint8_t animStep) {
  if (!tftLock(50)) return;
  if (ekrMod != EKR_KALIB) {
    ekrMod = EKR_KALIB;
    ckCalStep = -1;
    ckCalBar = -1;
    ckCalSub = "\x01";
    ckCalVal = "\x01";
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, TC_ACCENT);
    tftTextFit(10, 7, baslik, TC_ACCENT, F_SM, 296);

    tft.fillRoundRect(12, 42, 296, 184, 10, TC_PANEL);
    tft.drawRoundRect(12, 42, 296, 184, 10, TC_PANEL2);
    tftSpinnerInit(56, 98, 22, 17);
    tftTextCenteredFit(24, 186, 272, 18, "Temiz hava baz seviyesi ogreniliyor...", TC_MUTED, F_XS);
  }

  tftSpinnerTick(56, 98, 22, 17, animStep, TC_ACCENT);
  if (alt != ckCalSub) {
    ckCalSub = alt;
    tft.fillRect(90, 56, 208, 24, TC_PANEL);
    tftTextFit(92, 58, alt, TC_TEXT, F_SM, 204);
  }
  if (adim != ckCalStep) {
    ckCalStep = adim;
    tft.fillRect(90, 84, 208, 20, TC_PANEL);
    tftTextFit(92, 86, "Ornek " + String(adim) + " / " + String(toplam), TC_MUTED, F_XS, 204);
  }
  if (deger != ckCalVal) {
    ckCalVal = deger;
    tft.fillRect(90, 108, 208, 24, TC_PANEL);
    tftTextFit(92, 110, deger, TC_ACCENT, F_SM, 204);
  }
  int pct = toplam > 0 ? (adim * 100) / toplam : 0;
  tftDrawShimmerBar(26, 152, 268, 14, max(5, pct), TC_ACCENT, animStep);
  tftUnlock();
}

void ekranKalibrasyonOzet() {
  if (!tftLock()) return;
  ekrMod = EKR_OZET;
  tft.fillScreen(TC_BG);
  bool allOk = (mqOK && dhtOK);
  uint16_t topCol = allOk ? TC_OK : TC_WARN;
  tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
  tft.drawFastHLine(0, 30, TFT_W, topCol);
  tftTextFit(10, 7, allOk ? "KALIBRASYON TAMAM" : "KALIBRASYON UYARISI", topCol, F_SM, 296);

  // Sol panel: sensor durumu ve esikler
  tft.fillRoundRect(8, 38, 178, 192, 8, TC_PANEL);
  tft.drawRoundRect(8, 38, 178, 192, 8, TC_PANEL2);

  if (mqOK) tftDrawCheckIcon(24, 56, 8, TC_OK);
  else tftDrawCrossIcon(24, 56, 8, TC_BAD);
  tftTextFit(38, 49, mqOK ? "MQ-2 / IR / LDR" : "Analog Hata!", mqOK ? TC_TEXT : TC_BAD, F_XS, 142);

  if (dhtOK) tftDrawCheckIcon(24, 84, 8, TC_OK);
  else tftDrawCrossIcon(24, 84, 8, TC_WARN);
  tftTextFit(38, 77, dhtOK ? "DHT22 Tamam" : "DHT22 Hata", dhtOK ? TC_TEXT : TC_WARN, F_XS, 142);

  tft.drawFastHLine(16, 102, 162, TC_PANEL3);
  tftTextFit(16, 112, "Baz AO : " + String(MQ2_BASELINE), TC_ACCENT, F_SM, 162);
  tftTextFit(16, 138, "Uyari: " + String(MQ2_WARN_RAW) + "  Alarm: " + String(MQ2_ALARM_RAW), TC_MUTED, F_XS, 162);
  tftTextFit(16, 166, "WEB PANEL ADRESI", TC_MUTED, F_XS, 162);
  tftTextFit(16, 186, "http://" + mgmtIP(), TC_TEXT, F_SM, 162);

  // Sag panel: Canli panel QR kodu
  tft.fillRoundRect(194, 38, 118, 192, 8, TC_PANEL);
  tft.drawRoundRect(194, 38, 118, 192, 8, TC_ACCENT);
  tftTextCenteredFit(196, 44, 114, 16, "PANELI AC", TC_ACCENT, F_XS);
  tftDrawQR(201, 66, 104, "http://" + mgmtIP() + "/");
  tftTextCenteredFit(196, 180, 114, 18, "QR ile baglan", TC_MUTED, F_XS);
  tftTextCenteredFit(196, 200, 114, 16, mgmtIP(), TC_TEXT, F_XS);
  tftUnlock();
}

// Duzenli ve animasyonlu yeniden baslatma ekrani
void ekranYenidenBaslat(const String& neden) {
  if (!tftLock()) return;
  ekrMod = EKR_REBOOT;
  tft.fillScreen(TC_BG);
  tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
  tft.drawFastHLine(0, 30, TFT_W, TC_WARN);
  tftTextFit(10, 7, "YENIDEN BASLATILIYOR", TC_WARN, F_SM, 296);

  tft.fillRoundRect(12, 42, 296, 184, 10, TC_PANEL);
  tft.drawRoundRect(12, 42, 296, 184, 10, TC_PANEL2);
  tftSpinnerInit(160, 96, 24, 18);

  tftTextCenteredFit(24, 132, 272, 22, neden, TC_TEXT, F_SM);
  tftTextCenteredFit(24, 192, 272, 18, cfgName + "  -  v" + String(FIRMWARE_VERSION), TC_MUTED, F_XS);

  for (uint8_t step = 0; step < 18; step++) {
    tftSpinnerTick(160, 96, 24, 18, step, TC_WARN);
    int pct = ((step + 1) * 100) / 18;
    tftDrawShimmerBar(42, 164, 236, 10, pct, TC_WARN, step);
    tftUnlock();
    delay(80);
    if (!tftLock(100)) return;
  }
  tftUnlock();
}

// Iki asamali dogrulama: uygulamaya girilecek 6 haneli kod (eslesme.ino)
void ekranEslesmeKodu(const String& kod, int kalanSn, int toplamSn, bool tamCiz) {
  if (!tftLock(50)) return;
  if (tamCiz || ekrMod != EKR_ESLESME) {
    ekrMod = EKR_ESLESME;
    tft.fillScreen(TC_BG);
    tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
    tft.drawFastHLine(0, 30, TFT_W, TC_ACCENT);
    tftTextFit(10, 7, "CIHAZ ESLESTIRME", TC_TEXT, F_SM, 296);

    tft.fillRoundRect(12, 42, 296, 184, 10, TC_PANEL);
    tft.drawRoundRect(12, 42, 296, 184, 10, TC_ACCENT);
    tftTextCenteredFit(22, 54, 276, 18, "Uygulamaya bu kodu girin", TC_MUTED, F_SM);
    tftTextCenteredFit(22, 74, 276, 16, "Enter this code in the app", TC_MUTED, F_XS);

    // Kod kutusu: "482 913" bicimi okumayi kolaylastirir
    tft.fillRoundRect(40, 98, 240, 58, 10, TC_BG);
    tft.drawRoundRect(40, 98, 240, 58, 10, TC_PANEL3);
    String goster = kod.length() == 6 ? (kod.substring(0, 3) + " " + kod.substring(3)) : kod;
    tftTextCenteredFit(40, 98, 240, 58, goster, TC_ACCENT, F_LG);
    ckOtaBar = -1;
  }
  if (kalanSn != ckOtaBar) {
    ckOtaBar = kalanSn;
    int pct = toplamSn > 0 ? (kalanSn * 100) / toplamSn : 0;
    tft.fillRect(30, 168, 260, 12, TC_PANEL);
    tftDrawShimmerBar(30, 168, 260, 10, max(2, pct), kalanSn <= 15 ? TC_WARN : TC_ACCENT, (uint8_t)kalanSn);
    tft.fillRect(22, 188, 276, 30, TC_PANEL);
    tftTextCenteredFit(22, 190, 276, 18, "Kalan sure: " + String(kalanSn) + " sn", kalanSn <= 15 ? TC_WARN : TC_TEXT, F_XS);
  }
  tftUnlock();
}

void ekranOtaBasla(const String& dosya) {
  if (!tftLock()) return;
  ekrMod = EKR_OTA;
  ckOtaBar = -1;
  ckSpinStep = 0;
  tft.fillScreen(TC_BG);
  tft.fillRect(0, 0, TFT_W, 30, TC_HEADER);
  tft.drawFastHLine(0, 30, TFT_W, TC_ACCENT);
  tftTextFit(10, 7, "OTA GUNCELLEME", TC_ACCENT, F_SM, 296);

  tft.fillRoundRect(12, 40, 296, 188, 10, TC_PANEL);
  tft.drawRoundRect(12, 40, 296, 188, 10, TC_PANEL2);
  tftTextFit(24, 52, "Dosya: " + dosya, TC_MUTED, F_XS, 272);
  tftDrawArcSegment(72, 114, 32, 25, 0, 360, TC_PANEL2);
  tftTextCenteredFit(44, 100, 56, 28, "%0", TC_ACCENT, F_SM);
  tftTextFit(118, 92, "Yukleniyor...", TC_TEXT, F_MD, 176);
  tftTextFit(118, 122, "WiFi / BLE OTA", TC_MUTED, F_XS, 176);
  tftDrawShimmerBar(26, 158, 268, 12, 4, TC_ACCENT, 0);
  tft.fillRoundRect(26, 180, 268, 34, 7, TC_BAD_DK);
  tftTextCenteredFit(30, 182, 260, 30, "CIHAZIN GUCUNU KESMEYIN!", TC_TEXT, F_XS);
  tftUnlock();
}

void ekranOtaIlerleme(int pct) {
  pct = constrain(pct, 0, 100);
  if (!tftLock(50)) return;
  if (ekrMod != EKR_OTA) { tftUnlock(); return; }
  ckSpinStep = (ckSpinStep + 1) % 16;
  if (pct != ckOtaBar) {
    ckOtaBar = pct;
    int deg = (pct * 360) / 100;
    if (deg > 0) tftDrawArcSegment(72, 114, 32, 25, 0, deg, TC_ACCENT);
    tft.fillCircle(72, 114, 23, TC_PANEL);
    tftTextCenteredFit(44, 100, 56, 28, "%" + String(pct), TC_TEXT, F_SM);
  }
  tftDrawShimmerBar(26, 158, 268, 12, max(4, pct), TC_ACCENT, ckSpinStep);
  tftUnlock();
}

void ekranOtaBitti(bool ok) {
  if (!tftLock()) return;
  tft.fillRoundRect(26, 180, 268, 34, 7, ok ? TC_OK : TC_BAD);
  tftTextCenteredFit(30, 182, 260, 30,
                     ok ? "TAMAMLANDI - YENIDEN BASLIYOR" : "OTA BASARISIZ!",
                     ok ? TC_BLACK : TC_WHITE, F_XS);
  tftUnlock();
}

void ekranOtaHata(const String& msg) {
  if (!tftLock()) return;
  tft.fillRoundRect(26, 180, 268, 34, 7, TC_BAD);
  tftTextCenteredFit(30, 182, 260, 30, "HATA: " + msg, TC_WHITE, F_XS);
  ekrMod = EKR_OTA;   // sonraki yenileme ekranı baştan çizsin, kırmızı kutu kalmasın
  tftUnlock();
}

// Canli 5 sn/0.5 sn fastRing gaz grafigi
static void tftDrawGasSparkline(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t lineCol) {
  FastPt pts[60];
  int take = 0;
  taskENTER_CRITICAL(&fastMux);
  take = min(fastCount, 60);
  int start = (fastIdx - take + FAST_N * 2) % FAST_N;
  for (int i = 0; i < take; i++) pts[i] = fastRing[(start + i) % FAST_N];
  taskEXIT_CRITICAL(&fastMux);

  tft.fillRoundRect(x, y, w, h, 6, TC_BG);
  tft.drawRoundRect(x, y, w, h, 6, TC_PANEL2);

  int lo = max(0, MQ2_BASELINE - 100);
  int hi = max(MQ2_ALARM_RAW + 150, MQ2_BASELINE + 400);
  for (int i = 0; i < take; i++) {
    if (pts[i].ao < lo) lo = pts[i].ao;
    if (pts[i].ao > hi) hi = pts[i].ao;
  }
  int span = max(100, hi - lo);
  int16_t ih = h - 6;
  int16_t iw = w - 6;

  auto mapY = [&](int v) -> int16_t {
    int ry = (int)(((long)(v - lo) * ih) / span);
    ry = constrain(ry, 0, ih);
    return (int16_t)(y + h - 3 - ry);
  };
  int16_t yW = mapY(MQ2_WARN_RAW);
  int16_t yA = mapY(MQ2_ALARM_RAW);
  for (int16_t gx = x + 4; gx < x + w - 4; gx += 6) {
    tft.drawPixel(gx, yW, TC_WARN);
    tft.drawPixel(gx, yA, TC_BAD);
  }

  if (take < 2) {
    tftTextCenteredFit(x + 4, y, w - 8, h, "Veri toplaniyor...", TC_MUTED, F_XS);
    return;
  }

  int16_t px = x + 3;
  int16_t py = mapY(pts[0].ao);
  for (int i = 1; i < take; i++) {
    int16_t nx = (int16_t)(x + 3 + ((int32_t)i * (iw - 1)) / (take - 1));
    int16_t ny = mapY(pts[i].ao);
    tft.drawLine(px, py, nx, ny, lineCol);
    px = nx; py = ny;
  }
}

static void drawRunHeader(bool flashPhase) {
  bool wifiOk = (devMode == MODE_STA && WiFi.status() == WL_CONNECTED);
  int wifiSt = wifiOk ? 1 : 0;
  int rssiB = wifiSignalBars(wifiRssi, wifiOk);
  int bulutSt = (bulutOn && bulutSonBasari > 0 && millis() - bulutSonBasari < 90000UL) ? 1 : (bulutOn ? 2 : 0);

  bool hdrChange = (ekrMod != EKR_CALIS || ckHeaderLvl != level ||
                    (level == 2 && ckHeaderFlash != flashPhase) ||
                    ckHeaderTitle != cfgName || ckHeaderWifi != wifiSt ||
                    ckHeaderRssiB != rssiB || ckHeaderBulut != bulutSt);
  if (!hdrChange) return;

  ckHeaderLvl = level;
  ckHeaderFlash = flashPhase;
  ckHeaderTitle = cfgName;
  ckHeaderWifi = wifiSt;
  ckHeaderRssiB = rssiB;
  ckHeaderBulut = bulutSt;

  uint16_t hbg = (level == 2) ? (flashPhase ? TC_BAD : TC_BAD_DK) : TC_HEADER;
  uint16_t lineCol = tftStatusColor(level);
  tft.fillRect(0, 0, TFT_W, 28, hbg);
  tft.drawFastHLine(0, 28, TFT_W, lineCol);

  tftTextFit(8, 7, cfgName, TC_TEXT, F_SM, 168);
  tftDrawWifiIcon(184, 7, rssiB, wifiOk);
  tftDrawCloudIcon(210, 8, bulutSt);

  String stTxt = (level == 2) ? "GAZ!" : (level == 1 ? "UYARI" : "TEMIZ");
  uint16_t pillBg = (level == 2 && flashPhase) ? TC_WHITE : lineCol;
  uint16_t pillFg = (level == 2 && flashPhase) ? TC_BAD : TC_BLACK;
  tft.fillRoundRect(240, 4, 74, 20, 6, pillBg);
  tftTextCenteredFit(242, 4, 70, 20, stTxt, pillFg, F_XS);
}

static void drawRunFooter(const String& leftTxt) {
  String rTxt = "v" + String(FIRMWARE_VERSION);
  if (ekrMod != EKR_CALIS) {
    tft.fillRect(0, 216, TFT_W, 24, TC_HEADER);
    tft.drawFastHLine(0, 216, TFT_W, TC_PANEL2);
    ckFooterL = "\x01";
    ckFooterR = "\x01";
  }
  if (leftTxt != ckFooterL) {
    ckFooterL = leftTxt;
    tft.fillRect(0, 218, 252, 22, TC_HEADER);
    tftTextFit(8, 222, leftTxt, level == 2 ? TC_WARN : TC_TEXT, F_XS, 240);
  }
  if (rTxt != ckFooterR) {
    ckFooterR = rTxt;
    tft.fillRect(252, 218, 68, 22, TC_HEADER);
    tftTextRightFit(TFT_W - 8, 222, rTxt, TC_MUTED, F_XS, 60);
  }
}

static void drawKlasikChrome() {
  tft.fillRect(0, 29, TFT_W, 187, TC_BG);
  // Sol ust Hero: 240 derece Tehlike Indeksi kadrani
  tft.fillRoundRect(6, 33, 180, 99, 9, TC_PANEL);
  tft.drawRoundRect(6, 33, 180, 99, 9, TC_PANEL2);
  tftTextFit(14, 39, "TEHLIKE ENDEKSI", TC_MUTED, F_XS, 164);
  tftDrawArcSegment(54, 92, 34, 28, 240, 480, TC_PANEL2);

  // Sag ust 1: Sicaklik
  tft.fillRoundRect(192, 33, 122, 47, 9, TC_PANEL);
  tft.drawRoundRect(192, 33, 122, 47, 9, TC_PANEL2);
  tftDrawTempIcon(200, 38, TC_TEMP);
  tftTextFit(212, 38, "SICAKLIK", TC_MUTED, F_XS, 94);

  // Sag ust 2: Nem
  tft.fillRoundRect(192, 85, 122, 47, 9, TC_PANEL);
  tft.drawRoundRect(192, 85, 122, 47, 9, TC_PANEL2);
  tftDrawHumIcon(200, 90, TC_HUM);
  tftTextFit(212, 90, "NEM", TC_MUTED, F_XS, 94);

  // Alt genis kart: Canli gaz grafigi + AO/IR/LDR/Ses (D0 yok!)
  tft.fillRoundRect(6, 137, 308, 75, 9, TC_PANEL);
  tft.drawRoundRect(6, 137, 308, 75, 9, TC_PANEL2);
  tftTextFit(14, 142, "HAVA GRAFIGI", TC_MUTED, F_XS, 180);
}

static void updateKlasikValues() {
  uint16_t stCol = tftStatusColor(level);
  bool diChg = (dangerIdx != ckDi || level != ckLvl || abs(gasTrend - ckTrend) >= 2.0f ||
                MQ2_BASELINE != ckBase || mqOK != ckMqOk);
  if (diChg) {
    // 240 derece yay kadrani (240..480 = 240 derece saat yonunde)
    int16_t deg = (constrain(dangerIdx, 0, 100) * 240) / 100;
    tftDrawArcSegment(54, 92, 34, 28, 240, 480, TC_PANEL2);
    if (deg > 0) tftDrawArcSegment(54, 92, 34, 28, 240, 240 + deg, stCol);
    tft.fillCircle(54, 92, 26, TC_PANEL);
    tftTextCenteredFit(26, 78, 56, 26, String(dangerIdx), stCol, F_MD);
    tftTextCenteredFit(34, 112, 40, 14, "/100", TC_MUTED, F_XS);

    tft.fillRect(94, 56, 86, 68, TC_PANEL);
    String word = dangerIdx >= 60 ? "TEHLIKE" : (dangerIdx >= 30 ? "DIKKAT" : "TEMIZ");
    tftTextFit(96, 60, word, stCol, F_SM, 84);
    tftTextFit(96, 84, "Baz: " + String(MQ2_BASELINE), TC_TEXT, F_XS, 84);

    if (!mqOK) {
      tftTextFit(96, 102, "Sensor hata!", TC_BAD, F_XS, 84);
    } else {
      int trI = (int)roundf(gasTrend);
      char tb[18];
      snprintf(tb, sizeof(tb), "%+d/dk", trI);
      tftTextFit(96, 102, tb, TC_MUTED, F_XS, 84);
    }
  }

  String tStr = isnan(dhtTempC) ? "--.-" : String(dhtTempC, 1);
  if (tStr != ckTemp || dhtOK != ckDhtOk) {
    ckTemp = tStr;
    tft.fillRect(198, 54, 110, 22, TC_PANEL);
    tftDrawTempValue(200, 56, tStr, dhtOK ? TC_TEMP : TC_BAD, F_MD, false);
  }

  String hStr = isnan(dhtHum) ? "--" : ("%" + String((int)dhtHum));
  if (hStr != ckHum || dhtOK != ckDhtOk) {
    ckHum = hStr;
    tft.fillRect(198, 106, 110, 22, TC_PANEL);
    tftTextFit(200, 108, hStr, dhtOK ? TC_HUM : TC_BAD, F_MD, 62);
    int hp = isnan(dhtHum) ? 0 : (int)dhtHum;
    tftDrawShimmerBar(264, 113, 42, 8, hp, TC_HUM, 0);
  }

  bool rightChg = (lastAO != ckAo || lastIR != ckIr || lastLDR != ckLdr ||
                   lastPct != ckPct || (int)buzzerEnabled != ckBuzz || (int)flashFool != ckFool);
  if (rightChg) {
    tft.fillRect(212, 141, 98, 67, TC_PANEL);
    char b1[20], b2[20], b3[20];
    snprintf(b1, sizeof(b1), "AO: %d", lastAO);
    snprintf(b2, sizeof(b2), "IR: %d", lastIR);
    snprintf(b3, sizeof(b3), "LDR: %d", lastLDR);
    tftTextFit(214, 142, b1, TC_ACCENT, F_XS, 94);
    tftTextFit(214, 158, b2, TC_TEXT, F_XS, 94);
    tftTextFit(214, 174, b3, TC_TEXT, F_XS, 94);

    tftDrawBuzzerIcon(214, 191, buzzerEnabled);
    if (flashFool) {
      tftTextFit(234, 191, "Kandir!", TC_WARN, F_XS, 74);
    } else {
      tftTextFit(234, 191, buzzerEnabled ? "Acik" : "Sessiz", buzzerEnabled ? TC_WARN : TC_MUTED, F_XS, 74);
    }
  }

  unsigned long now = millis();
  if (ekrSonGrafikMs == 0 || now - ekrSonGrafikMs >= 1500) {
    ekrSonGrafikMs = now;
    tftDrawGasSparkline(14, 157, 192, 48, stCol);
  }

  ckDi = dangerIdx; ckLvl = level; ckTrend = gasTrend;
  ckAo = lastAO; ckBase = MQ2_BASELINE; ckPct = lastPct;
  ckIr = lastIR; ckLdr = lastLDR;
  ckBuzz = buzzerEnabled; ckFool = flashFool;
  ckDhtOk = dhtOK; ckMqOk = mqOK;
}

static void drawKompaktChrome() {
  tft.fillRect(0, 29, TFT_W, 187, TC_BG);
  const int16_t xs[3] = {6, 111, 216};
  const char* lbls[3] = {"SICAKLIK", "NEM", "TEHLIKE"};
  const uint16_t cols[3] = {TC_TEMP, TC_HUM, TC_ACCENT};
  for (int i = 0; i < 3; i++) {
    tft.fillRoundRect(xs[i], 33, 98, 86, 9, TC_PANEL);
    tft.drawRoundRect(xs[i], 33, 98, 86, 9, TC_PANEL2);
    tft.fillRect(xs[i] + 10, 34, 78, 3, cols[i]);
    tftTextCenteredFit(xs[i] + 4, 41, 90, 14, lbls[i], TC_MUTED, F_XS);
  }
  tft.fillRoundRect(6, 173, 308, 38, 9, TC_PANEL);
  tft.drawRoundRect(6, 173, 308, 38, 9, TC_PANEL2);
}

static void updateKompaktValues(bool flashPhase) {
  uint16_t stCol = tftStatusColor(level);
  String tStr = isnan(dhtTempC) ? "--.-" : String(dhtTempC, 1);
  if (tStr != ckTemp || dhtOK != ckDhtOk) {
    ckTemp = tStr;
    tft.fillRect(10, 58, 90, 56, TC_PANEL);
    tftDrawTempValue(10, 62, tStr, dhtOK ? TC_TEMP : TC_BAD, F_MD, true, 90, 32);
    tftTextCenteredFit(12, 97, 86, 14, dhtOK ? "Santigrat" : "Sensor Hata", TC_MUTED, F_XS);
  }

  String hStr = isnan(dhtHum) ? "--" : ("%" + String((int)dhtHum));
  if (hStr != ckHum || dhtOK != ckDhtOk) {
    ckHum = hStr;
    tft.fillRect(115, 58, 90, 56, TC_PANEL);
    tftTextCenteredFit(117, 62, 86, 32, hStr, dhtOK ? TC_HUM : TC_BAD, F_MD);
    int hp = isnan(dhtHum) ? 0 : (int)dhtHum;
    tftDrawShimmerBar(125, 100, 70, 8, hp, TC_HUM, 0);
  }

  if (dangerIdx != ckDi || level != ckLvl) {
    tft.fillRect(220, 56, 90, 58, TC_PANEL);
    tftTextCenteredFit(222, 58, 86, 36, String(dangerIdx), stCol, F_LG);
    tftTextCenteredFit(224, 98, 82, 14, "/ 100", TC_MUTED, F_XS);
  }

  if (level != ckLvl || (level == 2 && flashPhase != ckCompactFlash)) {
    ckCompactFlash = flashPhase;
    uint16_t bFill = (level == 2) ? (flashPhase ? TC_BAD : TC_BAD_DK) : (level == 1 ? TC_WARN : TC_PANEL);
    uint16_t bText = (level == 2) ? TC_WHITE : (level == 1 ? TC_BLACK : TC_OK);
    String bMsg = (level == 2) ? "!! TEHLIKE: GAZ !!" : (level == 1 ? "DIKKAT: UYARI" : "ORTAM TEMIZ");
    tft.fillRoundRect(6, 125, 308, 42, 9, bFill);
    tft.drawRoundRect(6, 125, 308, 42, 9, stCol);
    tftTextCenteredFit(12, 125, 296, 42, bMsg, bText, F_MD);
  }

  if (lastAO != ckAo || lastPct != ckPct || lastIR != ckIr || lastLDR != ckLdr || level != ckLvl) {
    tft.fillRect(14, 176, 292, 18, TC_PANEL);
    char buf[44];
    snprintf(buf, sizeof(buf), "AO:%d (%%%d)  IR:%d  LDR:%d", lastAO, lastPct, lastIR, lastLDR);
    tftTextFit(14, 178, buf, TC_TEXT, F_XS, 292);
    tftDrawShimmerBar(14, 196, 292, 10, lastPct, stCol, 0);
  }

  ckDi = dangerIdx; ckLvl = level;
  ckAo = lastAO; ckPct = lastPct; ckIr = lastIR; ckLdr = lastLDR;
  ckDhtOk = dhtOK;
}

static void drawOzelChrome() {
  tft.fillRect(0, 29, TFT_W, 187, TC_BG);
  for (int i = 0; i < 4; i++) {
    int16_t y = 34 + i * 45;
    tft.fillRoundRect(6, y, 308, 40, 9, TC_PANEL);
    tft.drawRoundRect(6, y, 308, 40, 9, TC_PANEL2);
  }
}

static void updateOzelValues(bool flashPhase) {
  String rows[4] = {
    expandLcdRow(cfgLcd0),
    expandLcdRow(cfgLcd1),
    expandLcdRow(cfgLcd2),
    expandLcdRow(cfgLcd3)
  };
  if (level == 2 && flashPhase) rows[0] = "!! " + levelName(level) + " !!";

  for (int i = 0; i < 4; i++) {
    String fitted = tftFitText(rows[i], F_SM, 276);
    bool alarm0 = (i == 0 && level == 2);
    bool alarm0Chg = (i == 0 && (alarm0 != ckOzelAlarm0 || (alarm0 && flashPhase != ckCompactFlash)));
    if (fitted != ckOzel[i] || alarm0Chg) {
      ckOzel[i] = fitted;
      if (i == 0) { ckOzelAlarm0 = alarm0; ckCompactFlash = flashPhase; }
      int16_t y = 34 + i * 45;
      uint16_t bg = (alarm0 && flashPhase) ? TC_BAD_DK : TC_PANEL;
      uint16_t fg = (alarm0 && flashPhase) ? TC_WHITE : (i == 0 ? TC_ACCENT : TC_TEXT);
      uint16_t pip = alarm0 ? TC_BAD : (i == 0 ? TC_ACCENT : TC_PANEL3);
      tft.fillRoundRect(6, y, 308, 40, 9, bg);
      tft.drawRoundRect(6, y, 308, 40, 9, alarm0 ? TC_BAD : TC_PANEL2);
      tft.fillRoundRect(12, y + 10, 4, 20, 2, pip);
      tftTextFit(22, y + 12, rows[i], fg, F_SM, 282);
    }
  }
}

void ekranGuncelle() {
  if (!tftLock(50)) return;
  unsigned long now = millis();

  int pages = 1;
  if (cfgUi == 1) pages = (devMode == MODE_STA) ? 4 : 3;
  else if (cfgUi == 0) pages = updateAvail ? 3 : 2;
  if (now - lastInfoMs > INFO_ROTATE_MS) {
    lastInfoMs = now;
    infoPage = (infoPage + 1) % pages;
  }
  if (infoPage >= pages) infoPage = 0;

  bool flashPhase = (level == 2 && ((now / 500) % 2 == 0));
  bool modeReset = (ekrMod != EKR_CALIS || ekrCalisUi != cfgUi);
  if (modeReset) {
    ekranSifirla();
    drawRunHeader(flashPhase);
    if (cfgUi == 2) drawOzelChrome();
    else if (cfgUi == 1) drawKompaktChrome();
    else drawKlasikChrome();
  } else {
    drawRunHeader(flashPhase);
  }

  String footerLeft;
  if (level == 2) footerLeft = "IP: " + mgmtIP();
  else if (cfgUi == 1) footerLeft = compactRow3(infoPage);
  else footerLeft = row3Text();
  drawRunFooter(footerLeft);

  ekrMod = EKR_CALIS;
  ekrCalisUi = cfgUi;

  if (cfgUi == 2) updateOzelValues(flashPhase);
  else if (cfgUi == 1) updateKompaktValues(flashPhase);
  else updateKlasikValues();

  tftUnlock();
}
