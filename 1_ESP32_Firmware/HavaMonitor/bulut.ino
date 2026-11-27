// ============================== BULUT (Google Firebase) ==============================
// Cihazı internetten erişilebilir yapar. Evdeki modem dışarıdan gelen bağlantıya
// izin vermediği için cihaz Firebase Realtime Database'e kendisi bağlanır:
//
//   /cihazlar/<id>   : 30 sn'de bir bilgi kaydı (ad, sürüm, durum, son görülme)
//   /tunel/<id>/q    : buluttaki panelin istekleri (ör. GET /api/status)
//   /tunel/<id>/r    : cihazın yanıtları
//
// Cihaz kuyruktaki isteği kendi web sunucusuna (127.0.0.1) yapar ve yanıtı geri
// yazar. Böylece buluttaki panel yerel panelin AYNISIDIR; ayrı kod gerekmez.
// Yalnızca güvenli olan adresler (aşağıdaki liste) buluttan çağrılabilir.
//
// Ayarlar kod değiştirmeden http://<cihaz-ip>/bulut sayfasından girilir.
// Bulut işleri ayrı bir görevde (core 0) çalışır; sensör/LCD/web yavaşlamaz.

static const char* BULUT_NS = "bulut";
String bulutApiKey = "", bulutDbUrl = "", bulutEmail = "", bulutPass = "";
bool bulutOn = false;
String bulutId = "";
volatile bool bulutReload = false;
TaskHandle_t bulutTaskH = nullptr;

// Durum metni (bulut görevi yazar, web sayfası okur)
static char bulutDurumBuf[96] = "kapalı";
static portMUX_TYPE bulutMux = portMUX_INITIALIZER_UNLOCKED;
volatile unsigned long bulutSonBasari = 0;

void bulutDurum(const String& s) {
  taskENTER_CRITICAL(&bulutMux);
  strncpy(bulutDurumBuf, s.c_str(), sizeof(bulutDurumBuf) - 1);
  bulutDurumBuf[sizeof(bulutDurumBuf) - 1] = 0;
  taskEXIT_CRITICAL(&bulutMux);
  Serial.printf("[BULUT] %s\n", s.c_str());
}

String bulutDurumOku() {
  char b[96];
  taskENTER_CRITICAL(&bulutMux);
  memcpy(b, bulutDurumBuf, sizeof(b));
  taskEXIT_CRITICAL(&bulutMux);
  return String(b);
}

String bulutCihazId() {
  uint64_t mac = ESP.getEfuseMac();
  char b[20];
  snprintf(b, sizeof(b), "hava-%02x%02x%02x", (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  return String(b);
}

String bulutNormDb(String u) {
  u.trim();
  if (u.length() && !u.startsWith("https://")) {
    if (u.startsWith("http://")) u = u.substring(7);
    u = "https://" + u;
  }
  while (u.endsWith("/")) u.remove(u.length() - 1);
  return u;
}

void bulutYukle() {
  // Kayıt yoksa bulut_ayar.h içindeki (kurulumun yazdığı) bilgiler kullanılır
  bool varsayilanVar = strlen(BULUT_API_KEY) > 0 && strlen(BULUT_SIFRE) > 0;
  prefs.begin(BULUT_NS, true);
  bulutOn = prefs.getBool("on", varsayilanVar);
  bulutApiKey = prefs.getString("key", BULUT_API_KEY);
  bulutDbUrl = bulutNormDb(prefs.getString("db", BULUT_DB_URL));
  bulutEmail = prefs.getString("mail", BULUT_EMAIL);
  bulutPass = prefs.getString("pass", BULUT_SIFRE);
  prefs.end();
  bulutId = bulutCihazId();
}

bool bulutHazir() {
  return bulutOn && bulutApiKey.length() > 10 && bulutDbUrl.length() > 10 && bulutEmail.length() > 3 && bulutPass.length() > 0;
}

// ---------------------------------------------------------------- HTTPS yardımcıları
static WiFiClientSecure* bSec = nullptr;
static HTTPClient bHttp;
static String bToken = "", bRefresh = "";
static unsigned long bTokenAt = 0, bTokenLife = 3600;

void bulutTlsHazirla(WiFiClientSecure& c) {
  c.setInsecure();   // Google sertifikaları sık değişir; bağlantı yine de şifrelidir
  c.setTimeout(12);
  c.setHandshakeTimeout(15);
}

void bulutDbKapat() {
  bHttp.end();
  if (bSec) bSec->stop();
}

// Kimlik sunucusuna (googleapis) tek seferlik istek
bool bulutAuthPost(const String& url, const String& body, const char* ctype, String& resp, int& code) {
  bulutDbKapat();   // aynı anda tek TLS bağlantısı: bellek dostu
  WiFiClientSecure c;
  bulutTlsHazirla(c);
  HTTPClient h;
  if (!h.begin(c, url)) { code = -1; return false; }
  h.addHeader("Content-Type", ctype);
  h.setTimeout(15000);
  code = h.POST(body);
  resp = (code > 0) ? h.getString() : "";
  h.end();
  c.stop();
  return code == 200;
}

bool bulutGiris() {
  String resp; int code;
  JsonDocument d;
  // 1) Yenileme anahtarı varsa onu kullan
  if (bRefresh.length()) {
    String body = "grant_type=refresh_token&refresh_token=" + bRefresh;
    if (bulutAuthPost("https://securetoken.googleapis.com/v1/token?key=" + bulutApiKey, body,
                      "application/x-www-form-urlencoded", resp, code)) {
      if (!deserializeJson(d, resp)) {
        bToken = d["id_token"].as<String>();
        bRefresh = d["refresh_token"].as<String>();
        bTokenLife = d["expires_in"].as<String>().toInt();
        if (bTokenLife < 300) bTokenLife = 3600;
        bTokenAt = millis();
        return bToken.length() > 20;
      }
    }
  }
  // 2) E-posta + şifre ile giriş
  JsonDocument q;
  q["email"] = bulutEmail;
  q["password"] = bulutPass;
  q["returnSecureToken"] = true;
  String body; serializeJson(q, body);
  if (!bulutAuthPost("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=" + bulutApiKey,
                     body, "application/json", resp, code)) {
    String why = "giriş başarısız (" + String(code) + ")";
    if (resp.indexOf("INVALID_LOGIN_CREDENTIALS") >= 0 || resp.indexOf("INVALID_PASSWORD") >= 0 || resp.indexOf("EMAIL_NOT_FOUND") >= 0)
      why = "e-posta veya şifre yanlış";
    else if (resp.indexOf("API_KEY_INVALID") >= 0 || resp.indexOf("API key not valid") >= 0)
      why = "API anahtarı geçersiz";
    else if (code < 0)
      why = "internete çıkılamadı";
    bulutDurum(why);
    return false;
  }
  if (deserializeJson(d, resp)) { bulutDurum("giriş yanıtı okunamadı"); return false; }
  bToken = d["idToken"].as<String>();
  bRefresh = d["refreshToken"].as<String>();
  bTokenLife = d["expiresIn"].as<String>().toInt();
  if (bTokenLife < 300) bTokenLife = 3600;
  bTokenAt = millis();
  return bToken.length() > 20;
}

// Realtime Database REST isteği (bağlantı açık tutulur)
int bulutDb(const char* method, const String& path, const String& body, String* resp) {
  if (!bSec) { bSec = new WiFiClientSecure(); bulutTlsHazirla(*bSec); }
  String url = bulutDbUrl + path + ".json?auth=" + bToken;
  bHttp.setReuse(true);
  bHttp.setTimeout(15000);
  if (!bHttp.begin(*bSec, url)) return -1;
  int code;
  if (body.length()) bHttp.addHeader("Content-Type", "application/json");
  if (!strcmp(method, "GET")) code = bHttp.GET();
  else code = bHttp.sendRequest(method, (uint8_t*)body.c_str(), body.length());
  if (resp) *resp = (code > 0) ? bHttp.getString() : "";
  else if (code > 0) bHttp.getString();   // yanıtı tüket ki bağlantı yeniden kullanılsın
  if (code <= 0) bulutDbKapat();
  return code;
}

// ---------------------------------------------------------------- yerel istek tekrarı
// Buluttan çağrılabilecek adresler. Fabrika ayarı, WiFi tarama/test ve .bin
// yükleme bilerek YOK: bunlar cihazı uzaktan erişilemez hale getirebilir.
bool bulutIzinli(const String& m, const String& p) {
  String yol = p; int qi = yol.indexOf('?'); if (qi >= 0) yol = yol.substring(0, qi);
  if (m == "GET") return yol == "/api/status" || yol == "/api/history" || yol == "/api/ranges" ||
                        yol == "/api/lcd" || yol == "/api/bulut-cfg";
  if (m == "POST") return yol == "/api/lcd" || yol == "/api/buzzer" || yol == "/api/calibrate" ||
                         yol == "/api/check-update" || yol == "/save" || yol == "/reboot";
  return false;
}

void bulutYerel(const String& m, const String& p, const String& b, const String& ct,
                int& code, String& tip, String& govde) {
  WiFiClient c;
  HTTPClient h;
  h.setTimeout(15000);
  if (!h.begin(c, "http://127.0.0.1" + p)) { code = 502; tip = "text/plain"; govde = "yerel hata"; return; }
  const char* keys[] = {"Content-Type"};
  h.collectHeaders(keys, 1);
  if (m == "POST") {
    h.addHeader("Content-Type", ct.length() ? ct : String("application/x-www-form-urlencoded"));
    code = h.POST(b);
  } else {
    code = h.GET();
  }
  if (code > 0) {
    tip = h.header("Content-Type");
    int len = h.getSize();
    if (len > 30000) { code = 413; govde = "yanıt çok büyük"; }
    else govde = h.getString();
  } else {
    code = 502; tip = "text/plain"; govde = "cihaz içi istek başarısız";
  }
  h.end();
}

bool bulutYanitYaz(const String& key, int code, const String& tip, const String& govde) {
  JsonDocument o;
  JsonObject r = o["r/" + key].to<JsonObject>();
  r["c"] = code;
  r["t"] = tip.length() ? tip : String("text/plain");
  r["b"] = govde;
  o["q/" + key] = nullptr;
  String body; serializeJson(o, body);
  int c = bulutDb("PATCH", "/tunel/" + bulutId, body, nullptr);
  return c == 200;
}

// ---------------------------------------------------------------- ana görev
void bulutBilgiGonder() {
  JsonDocument o;
  o["ad"] = cfgName;
  o["fw"] = FIRMWARE_VERSION;
  o["ip"] = staIP;
  o["durum"] = levelName(level);
  o["di"] = dangerIdx;
  if (!isnan(dhtTempC)) o["sicaklik"] = round(dhtTempC * 10) / 10.0;
  if (!isnan(dhtHum)) o["nem"] = (int)dhtHum;
  o["son"][".sv"] = "timestamp";
  String body; serializeJson(o, body);
  int c = bulutDb("PATCH", "/cihazlar/" + bulutId, body, nullptr);
  if (c == 200) bulutSonBasari = millis();
  else if (c == 401) bToken = "";
}

void bulutTask(void*) {
  unsigned long sonBilgi = 0, sonIstek = 0;
  bool temizlendi = false;
  for (;;) {
    if (bulutReload) {
      bulutReload = false;
      bToken = ""; bRefresh = ""; temizlendi = false; sonBilgi = 0;
      bulutDbKapat();
    }
    if (!bulutHazir()) { bulutDurum(bulutOn ? "ayarlar eksik" : "kapalı"); vTaskDelay(pdMS_TO_TICKS(3000)); continue; }
    if (devMode != MODE_STA || WiFi.status() != WL_CONNECTED) { bulutDurum("WiFi bekleniyor"); vTaskDelay(pdMS_TO_TICKS(3000)); continue; }
    if (otaBusy || calibrating) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }

    // Oturum (1 saatlik anahtar, 5 dk kala yenilenir)
    if (!bToken.length() || millis() - bTokenAt > (bTokenLife - 300) * 1000UL) {
      bulutDurum("bağlanıyor...");
      if (!bulutGiris()) { vTaskDelay(pdMS_TO_TICKS(20000)); continue; }
    }
    if (!temizlendi) {   // açılışta eski istek/yanıtları temizle
      if (bulutDb("DELETE", "/tunel/" + bulutId, "", nullptr) == 200) temizlendi = true;
    }

    unsigned long now = millis();
    if (sonBilgi == 0 || now - sonBilgi >= 30000UL) {
      sonBilgi = now;
      bulutBilgiGonder();
    }

    // İstek kuyruğu
    String resp;
    int c = bulutDb("GET", "/tunel/" + bulutId + "/q", "", &resp);
    if (c == 401) { bToken = ""; continue; }
    if (c != 200) {
      bulutDurum("veritabanı hatası (" + String(c) + ")");
      vTaskDelay(pdMS_TO_TICKS(5000));
      continue;
    }
    bulutSonBasari = millis();
    bulutDurum("bağlı");
    resp.trim();
    if (resp.length() > 4 && resp != "null") {
      JsonDocument d;
      if (!deserializeJson(d, resp)) {
        int n = 0;
        for (JsonPair kv : d.as<JsonObject>()) {
          if (++n > 6) break;   // bir turda en çok 6 istek
          String key = kv.key().c_str();
          String m = kv.value()["m"] | "GET";
          String p = kv.value()["p"] | "/";
          String b = kv.value()["b"] | "";
          String ct = kv.value()["ct"] | "";
          m.toUpperCase();
          if (!p.startsWith("/")) p = "/" + p;
          if (!bulutIzinli(m, p)) { bulutYanitYaz(key, 403, "text/plain", "Bu işlem yalnızca yerel ağda yapılabilir."); continue; }
          String yol = p; int qi = yol.indexOf('?'); if (qi >= 0) yol = yol.substring(0, qi);
          if (yol == "/save" || yol == "/reboot") {
            // Cihaz yeniden başlayacağı için yanıtı ÖNCE yaz
            bulutYanitYaz(key, 200, "text/plain", "Cihaz yeniden başlatılıyor");
            int k; String t, g;
            bulutYerel(m, p, b, ct, k, t, g);
            continue;
          }
          int k; String t, g;
          bulutYerel(m, p, b, ct, k, t, g);
          bulutYanitYaz(key, k, t, g);
        }
        sonIstek = millis();
      }
    }
    // Panel açıkken hızlı, kapalıyken seyrek kontrol
    bool aktif = sonIstek && millis() - sonIstek < 30000UL;
    vTaskDelay(pdMS_TO_TICKS(aktif ? 300 : 3000));
  }
}

void bulutBaslat() {
  bulutYukle();
  if (bulutTaskH) return;
  xTaskCreatePinnedToCore(bulutTask, "bulut", 16384, NULL, 1, &bulutTaskH, 0);
}

// ---------------------------------------------------------------- web sayfaları
String bulutJsonStr(const String& s) { String o = "\""; o += escJson(s); o += "\""; return o; }

// Buluttaki panel, yerel panelin şablonunu bu değerlerle doldurur
void handleBulutCfg() {
  String j = "{";
  j += "\"DEV\":" + bulutJsonStr(cfgName);
  j += ",\"FW\":" + bulutJsonStr(FIRMWARE_VERSION);
  j += ",\"BLE\":" + bulutJsonStr(bleName);
  j += ",\"IP\":" + bulutJsonStr(mgmtIP());
  j += ",\"NAMEV\":" + bulutJsonStr(cfgName);
  j += ",\"SSIDV\":" + bulutJsonStr(cfgSsid);
  j += ",\"WARNV\":\"" + String(cfgWarnDelta) + "\"";
  j += ",\"ALARMV\":\"" + String(cfgAlarmDelta) + "\"";
  j += ",\"WARMUPV\":\"" + String(cfgWarmupSec) + "\"";
  j += ",\"UPDV\":" + bulutJsonStr(cfgUpdateUrl);
  j += ",\"BUZZC\":\"" + String(buzzerEnabled ? "checked" : "") + "\"";
  for (int i = 0; i < 3; i++) {
    j += ",\"UI" + String(i) + "S\":\"" + String(cfgUi == i ? "selected" : "") + "\"";
    j += ",\"UI" + String(i) + "C\":\"" + String(cfgUi == i ? "checked" : "") + "\"";
  }
  j += ",\"IRWARNV\":\"" + String(cfgIrWarnD) + "\"";
  j += ",\"IRALARMV\":\"" + String(cfgIrAlarmD) + "\"";
  j += ",\"LDRWARNV\":\"" + String(cfgLdrWarnD) + "\"";
  j += ",\"LDRALARMV\":\"" + String(cfgLdrAlarmD) + "\"";
  j += ",\"LCD0\":" + bulutJsonStr(cfgLcd0);
  j += ",\"LCD1\":" + bulutJsonStr(cfgLcd1);
  j += ",\"LCD2\":" + bulutJsonStr(cfgLcd2);
  j += ",\"LCD3\":" + bulutJsonStr(cfgLcd3);
  j += ",\"MQHOST\":" + bulutJsonStr(cfgMqttHost);
  j += ",\"MQPORT\":\"" + String(cfgMqttPort) + "\"";
  j += ",\"MQUSER\":" + bulutJsonStr(cfgMqttUser);
  j += ",\"HADISC\":\"" + String(cfgHaDisc ? "checked" : "") + "\"";
  j += "}";
  server.send(200, "application/json", j);
}

void handleBulutPage() {
  bool kayit = server.hasArg("ok");
  unsigned long ago = bulutSonBasari ? (millis() - bulutSonBasari) / 1000 : 0;
  String h = F("<!DOCTYPE html><html lang='tr'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Bulut bağlantısı</title>"
    "<style>body{margin:0;font:15px/1.5 system-ui,sans-serif;background:#05080f;color:#e2e8f0;padding:20px}"
    ".c{max-width:560px;margin:0 auto;background:#0d1424;border:1px solid #1e2a44;border-radius:16px;padding:20px}"
    "h1{font-size:20px;margin:0 0 4px}p{color:#94a3b8;margin:4px 0 14px}label{display:block;margin:12px 0 4px;color:#94a3b8;font-size:13px}"
    "input[type=text],input[type=password]{width:100%;box-sizing:border-box;padding:11px;border-radius:10px;border:1px solid #1e2a44;background:#070b14;color:#e2e8f0;font-size:14px}"
    ".b{display:inline-block;margin-top:16px;padding:11px 18px;border-radius:10px;border:1px solid #38e8ff;background:#38e8ff;color:#041820;font-weight:600;text-decoration:none;cursor:pointer;font-size:14px}"
    ".g{background:transparent;color:#e2e8f0}.r{display:flex;justify-content:space-between;border-bottom:1px solid #1e2a44;padding:8px 0}"
    ".ok{color:#34d399}.mono{font-family:ui-monospace,monospace}</style></head><body><div class='c'>"
    "<h1>Bulut bağlantısı</h1><p>Cihazın internetten izlenebilmesi için Firebase bilgileri. "
    "Bu bilgiler kurulum betiğinin oluşturduğu <b>CIHAZ_BILGILERI.txt</b> dosyasında yazar.</p>");
  if (kayit) h += F("<p class='ok'>Kaydedildi. Bağlantı birkaç saniye içinde kurulur.</p>");
  h += "<div class='r'><span>Durum</span><b>" + escHtml(bulutDurumOku()) + "</b></div>";
  h += "<div class='r'><span>Son başarılı iletişim</span><span>" + String(bulutSonBasari ? (String(ago) + " sn önce") : String("-")) + "</span></div>";
  h += "<div class='r'><span>Cihaz kimliği</span><span class='mono'>" + bulutId + "</span></div>";
  h += F("<form method='POST' action='/bulut'>"
    "<label><input type='checkbox' name='on' value='1' ");
  h += bulutOn ? "checked" : "";
  h += F("> Bulut bağlantısı açık</label>"
    "<label>API anahtarı (apiKey)</label><input type='text' name='key' autocomplete='off' value='");
  h += escHtml(bulutApiKey);
  h += F("'><label>Veritabanı adresi (databaseURL)</label><input type='text' name='db' autocomplete='off' placeholder='https://...firebaseio.com' value='");
  h += escHtml(bulutDbUrl);
  h += F("'><label>Cihaz e-postası</label><input type='text' name='mail' autocomplete='off' value='");
  h += escHtml(bulutEmail);
  h += F("'><label>Cihaz şifresi</label><input type='password' name='pass' autocomplete='new-password' placeholder='");
  h += bulutPass.length() ? "(kayıtlı - değiştirmek için yazın)" : "";
  h += F("'><button class='b' type='submit'>Kaydet</button> <a class='b g' href='/'>Panele dön</a></form></div></body></html>");
  server.send(200, "text/html", h);
}

void handleBulutSave() {
  String key = server.arg("key"); key.trim();
  String db = bulutNormDb(server.arg("db"));
  String mail = server.arg("mail"); mail.trim();
  String pass = server.arg("pass");
  prefs.begin(BULUT_NS, false);
  prefs.putBool("on", server.hasArg("on"));
  prefs.putString("key", key.substring(0, 80));
  prefs.putString("db", db.substring(0, 160));
  prefs.putString("mail", mail.substring(0, 96));
  if (pass.length()) prefs.putString("pass", pass.substring(0, 96));
  prefs.end();
  bulutYukle();
  bulutReload = true;
  server.sendHeader("Location", "/bulut?ok=1", true);
  server.send(303, "text/plain", "");
}

void bulutRoutes() {
  bulutYukle();
  server.on("/bulut", HTTP_GET, handleBulutPage);
  server.on("/bulut", HTTP_POST, handleBulutSave);
  server.on("/api/bulut-cfg", HTTP_GET, handleBulutCfg);
}
