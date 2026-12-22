// ============================== İKİ AŞAMALI DOĞRULAMA (EŞLEŞTİRME) ==============================
// Uygulama ya da tarayıcı cihaza ilk kez bağlandığında panel yerine "kod girin" sayfası gelir.
// Kod 6 hanelidir, yalnız cihazın TFT ekranında görünür ve 2 dakika geçerlidir.
// Doğru kod girilince cihaz 32 haneli bir anahtar (token) üretir; tarayıcı bunu
// "gmauth" çerezinde saklar, uygulamalar isterse "X-GM-Auth" başlığıyla gönderir.
// Son ESL_TOKEN_N eşleşme NVS'de tutulur; fabrika ayarları hepsini siler.
//
// Açık kalan uçlar: /api/status (uygulamaların ağda cihaz bulması için), /i18n.js,
// /api/pair/*, captive portal yönlendirmeleri. İlk kurulum modunda (cihazın kendi
// GasMon-Setup ağı, ekranda QR) doğrulama istenmez.
// NOT: CiftPulsar OTA kütüphanesinin kendi uçları (POST /update, BLE) kütüphaneye aittir
// ve bu kontrolün dışındadır.

static const char* ESL_NS = "eslesme";
static const int ESL_TOKEN_N = 8;
static const unsigned long ESL_KOD_SURE_MS = 120000UL;   // kod 2 dk geçerli
static const int ESL_MAX_DENEME = 5;                      // 5 yanlışta kod iptal
static const unsigned long ESL_KILIT_MS = 60000UL;       // ...ve 1 dk yeni kod yok

static Preferences eslPrefs;           // bulut görevinin "prefs" nesnesiyle çakışmasın
static String eslToken[ESL_TOKEN_N];
static int eslSira = 0;
static String eslIcToken;              // bulut vekili (127.0.0.1) için, her açılışta yeni
static String eslKod;
static unsigned long eslKodBitis = 0;
static int eslHatali = 0;
static unsigned long eslKilitBitis = 0;
static unsigned long eslSonBaslat = 0;
static bool eslEkranda = false;
static int eslEkranSn = -1;

static String eslRastgeleHex(int bayt) {
  static const char* H = "0123456789abcdef";
  String s;
  s.reserve(bayt * 2);
  for (int i = 0; i < bayt; i += 4) {
    uint32_t r = esp_random();
    for (int k = 0; k < 4 && i + k < bayt; k++) {
      uint8_t b = (r >> (k * 8)) & 0xFF;
      s += H[b >> 4];
      s += H[b & 0x0F];
    }
  }
  return s;
}

void eslesmeYukle() {
  eslPrefs.begin(ESL_NS, true);
  for (int i = 0; i < ESL_TOKEN_N; i++) eslToken[i] = eslPrefs.getString(("t" + String(i)).c_str(), "");
  eslSira = eslPrefs.getInt("i", 0);
  eslPrefs.end();
  if (eslSira < 0 || eslSira >= ESL_TOKEN_N) eslSira = 0;
  eslIcToken = eslRastgeleHex(16);
}

void eslesmeSil() {
  eslPrefs.begin(ESL_NS, false);
  eslPrefs.clear();
  eslPrefs.end();
  for (int i = 0; i < ESL_TOKEN_N; i++) eslToken[i] = "";
  eslSira = 0;
}

static String eslYeniToken() {
  String t = eslRastgeleHex(16);
  eslToken[eslSira] = t;
  eslPrefs.begin(ESL_NS, false);
  eslPrefs.putString(("t" + String(eslSira)).c_str(), t);
  eslSira = (eslSira + 1) % ESL_TOKEN_N;
  eslPrefs.putInt("i", eslSira);
  eslPrefs.end();
  return t;
}

// Sabit süreli karşılaştırma (zamanlamadan anahtar tahmin edilmesin)
static bool eslEsit(const String& a, const String& b) {
  if (a.length() != b.length() || !a.length()) return false;
  uint8_t f = 0;
  for (size_t i = 0; i < a.length(); i++) f |= (uint8_t)(a[i] ^ b[i]);
  return f == 0;
}

static String eslIstekTokeni() {
  String t = server.header("X-GM-Auth");
  t.trim();
  if (t.length()) return t;
  String c = server.header("Cookie");
  int p = c.indexOf("gmauth=");
  if (p < 0) return "";
  int e = c.indexOf(';', p);
  t = c.substring(p + 7, e < 0 ? c.length() : e);
  t.trim();
  return t;
}

bool eslYetkili() {
  if (devMode == MODE_SETUP) return true;
  String t = eslIstekTokeni();
  if (t.length() != 32) return false;
  if (eslEsit(t, eslIcToken)) return true;
  bool ok = false;
  for (int i = 0; i < ESL_TOKEN_N; i++) if (eslEsit(t, eslToken[i])) ok = true;
  return ok;
}

// Bulut vekilinin yerel isteklerine eklenecek başlık değeri
String eslesmeIcToken() { return eslIcToken; }

// Korunan her işleyicinin başında: yetki yoksa yanıtı kendisi verir ve false döner.
bool yetkiGerekli() {
  // Uygulama kodu kendi ekranında doğruladıysa paneli http://cihaz/?gmauth=<anahtar>
  // ile açar: anahtar çereze yazılır ve adres çubuğundan silinir.
  if (devMode != MODE_SETUP && server.method() == HTTP_GET && server.hasArg("gmauth")) {
    String t = server.arg("gmauth");
    t.trim();
    bool gecerli = false;
    for (int i = 0; i < ESL_TOKEN_N; i++) if (eslEsit(t, eslToken[i])) gecerli = true;
    if (gecerli) {
      String yer = server.uri();
      String dil = server.arg("lang");
      if (dil == "en" || dil == "tr") yer += "?lang=" + dil;
      String tema = server.arg("theme");   // uygulamadaki açık/koyu seçimi de panele geçsin
      if (tema == "light" || tema == "dark" || tema == "auto") yer += String(yer.indexOf('?') < 0 ? "?" : "&") + "theme=" + tema;
      server.sendHeader("Set-Cookie", "gmauth=" + t + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Lax");
      server.sendHeader("Cache-Control", "no-store");
      server.sendHeader("Location", yer, true);
      server.send(302, "text/plain", "");
      return false;
    }
  }
  if (eslYetkili()) return true;
  server.sendHeader("Cache-Control", "no-store");
  bool api = server.uri().startsWith("/api/") || server.method() != HTTP_GET;
  if (api) server.send(401, "application/json", "{\"ok\":false,\"auth\":false}");
  else server.send_P(200, "text/html; charset=utf-8", ESL_HTML);
  return false;
}

static bool eslKodAktif() {
  return eslKod.length() && (long)(eslKodBitis - millis()) > 0;
}

static void eslKodIptal() {
  eslKod = "";
  eslKodBitis = 0;
}

void handlePairStart() {
  unsigned long now = millis();
  if (eslKilitBitis && (long)(eslKilitBitis - now) > 0) {
    server.send(429, "application/json",
      "{\"ok\":false,\"err\":\"locked\",\"wait\":" + String((eslKilitBitis - now) / 1000 + 1) + "}");
    return;
  }
  eslKilitBitis = 0;
  // Çok sık basılırsa yeni kod üretme, var olanı kullan
  if (!(eslKodAktif() && now - eslSonBaslat < 5000)) {
    char b[8];
    snprintf(b, sizeof(b), "%06lu", (unsigned long)(esp_random() % 1000000UL));
    eslKod = b;   // yanlış deneme sayısı sıfırlanmaz: yeni kod isteyerek kilit aşılamasın
    eslSonBaslat = now;
  }
  eslKodBitis = now + ESL_KOD_SURE_MS;
  Serial.println("[ESL] Eslestirme kodu ekranda");
  server.send(200, "application/json", "{\"ok\":true,\"ttl\":" + String(ESL_KOD_SURE_MS / 1000) + "}");
}

void handlePairVerify() {
  String k = server.arg("kod");
  k.trim();
  k.replace(" ", "");
  if (!eslKodAktif()) {
    eslKodIptal();
    server.send(200, "application/json", "{\"ok\":false,\"err\":\"expired\"}");
    return;
  }
  if (!eslEsit(k, eslKod)) {
    eslHatali++;
    if (eslHatali >= ESL_MAX_DENEME) {
      eslKodIptal();
      eslKilitBitis = millis() + ESL_KILIT_MS;
      eslHatali = 0;
      server.send(200, "application/json",
        "{\"ok\":false,\"err\":\"locked\",\"wait\":" + String(ESL_KILIT_MS / 1000) + "}");
    } else {
      server.send(200, "application/json",
        "{\"ok\":false,\"err\":\"wrong\",\"left\":" + String(ESL_MAX_DENEME - eslHatali) + "}");
    }
    return;
  }
  eslKodIptal();
  eslHatali = 0;
  String t = eslYeniToken();
  Serial.println("[ESL] Yeni cihaz eslesti");
  server.sendHeader("Set-Cookie", "gmauth=" + t + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Lax");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true,\"token\":\"" + t + "\"}");
}

void handlePairCheck() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json",
    String("{\"auth\":") + (eslYetkili() ? "true" : "false") +
    ",\"required\":" + (devMode == MODE_SETUP ? "false" : "true") + "}");
}

// Bu cihazdan çıkış: yalnız bu tarayıcının/uygulamanın anahtarını siler
void handlePairLogout() {
  String t = eslIstekTokeni();
  for (int i = 0; i < ESL_TOKEN_N; i++) {
    if (eslEsit(t, eslToken[i])) {
      eslToken[i] = "";
      eslPrefs.begin(ESL_NS, false);
      eslPrefs.putString(("t" + String(i)).c_str(), "");
      eslPrefs.end();
    }
  }
  server.sendHeader("Set-Cookie", "gmauth=; Path=/; Max-Age=0");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleI18n() {
  server.sendHeader("Cache-Control", "max-age=3600");
  server.send_P(200, "application/javascript; charset=utf-8", I18N_JS);
}

void eslesmeRoutes() {
  server.on("/api/pair/start", HTTP_POST, handlePairStart);
  server.on("/api/pair/verify", HTTP_POST, handlePairVerify);
  server.on("/api/pair/check", HTTP_GET, handlePairCheck);
  server.on("/api/pair/logout", HTTP_POST, handlePairLogout);
  server.on("/i18n.js", HTTP_GET, handleI18n);
}

void eslesmeBasliklar() {
  const char* basliklar[] = {"Cookie", "X-GM-Auth"};
  server.collectHeaders(basliklar, 2);
}

// loop() TFT yenilemesinden önce çağırır. Kod ekrandaysa true döner (normal ekran çizilmez).
bool eslesmeEkrani() {
  if (eslKodAktif()) {
    int kalan = (int)((eslKodBitis - millis()) / 1000) + 1;
    ekranEslesmeKodu(eslKod, kalan, (int)(ESL_KOD_SURE_MS / 1000), !eslEkranda);
    eslEkranda = true;
    eslEkranSn = kalan;
    return true;
  }
  if (eslEkranda) {
    eslEkranda = false;
    eslEkranSn = -1;
    eslKodIptal();
    ekranSifirla();   // normal ekran baştan çizilsin
  }
  return false;
}
