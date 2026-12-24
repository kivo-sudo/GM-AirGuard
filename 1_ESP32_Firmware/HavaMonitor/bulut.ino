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
  bool ayni = strncmp(bulutDurumBuf, s.c_str(), sizeof(bulutDurumBuf) - 1) == 0;
  strncpy(bulutDurumBuf, s.c_str(), sizeof(bulutDurumBuf) - 1);
  bulutDurumBuf[sizeof(bulutDurumBuf) - 1] = 0;
  taskEXIT_CRITICAL(&bulutMux);
  if (!ayni) Serial.printf("[BULUT] %s\n", s.c_str());   // yalnızca durum değişince yaz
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

static bool bGirisRed = false;   // sunucu bilgileri reddetti (şifre/anahtar): sık deneme

bool bulutGiris() {
  String resp; int code;
  bGirisRed = false;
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
    bGirisRed = code >= 400 && code < 500;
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
int bulutDbTek(const char* method, const String& path, const String& body, String* resp) {
  if (!bSec) { bSec = new WiFiClientSecure(); bulutTlsHazirla(*bSec); }
  bool yama = !strcmp(method, "PATCH");
  // print=silent: sunucu yazdığımız veriyi (geçmişte 30 KB'a kadar) geri göndermesin
  String url = bulutDbUrl + path + ".json?" + (yama ? "print=silent&" : "") + "auth=" + bToken;
  bHttp.setReuse(true);
  bHttp.setTimeout(15000);
  if (!bHttp.begin(*bSec, url)) return -1;
  int code;
  if (body.length()) bHttp.addHeader("Content-Type", "application/json");
  if (!strcmp(method, "GET")) code = bHttp.GET();
  else code = bHttp.sendRequest(method, (uint8_t*)body.c_str(), body.length());
  if (resp) *resp = "";
  if (code > 0 && code != 204) {   // 204: gövde yok (getString bağlantı kapanana dek beklerdi)
    String g = bHttp.getString();  // yanıtı tüket ki bağlantı yeniden kullanılsın
    if (resp) *resp = g;
  }
  if (code <= 0) bulutDbKapat();
  // ŞART: begin() eski başlıkları silmez. end() çağrılmazsa bu isteğin Content-Length'i
  // sonraki GET'e sızar; Firebase olmayan gövdeyi bekler ve istek 15 sn'de zaman aşımına
  // uğrar. setReuse(true) olduğu için end() bağlantıyı kapatmaz.
  else bHttp.end();
  return code == 204 ? 200 : code;
}

// Açık tutulan bağlantıyı sunucu ya da modem kapatmış olabilir: o zaman beklemeden
// yeni bağlantıyla bir kez daha dene. Zaman aşımında ve yeni bağlantı zaten kurulamadıysa
// tekrar yok (boşuna 15 sn daha beklenmesin).
int bulutDb(const char* method, const String& path, const String& body, String* resp) {
  bool acikti = bSec && bSec->connected();
  int code = bulutDbTek(method, path, body, resp);
  if (code <= 0 && acikti && code != HTTPC_ERROR_READ_TIMEOUT && code != HTTPC_ERROR_CONNECTION_REFUSED)
    code = bulutDbTek(method, path, body, resp);
  return code;
}

// Üst üste hatada bekleme: 1, 2, 4, en çok 8 sn. Kısa kesintide çabuk toparlanır; uzun
// kesintiden sonra da tehlike bildirimi gecikmesin diye üst sınır düşük.
static uint8_t bHata = 0;
void bulutHataBekle() {
  uint32_t ms = 1000UL << bHata;
  if (bHata < 3) bHata++;
  vTaskDelay(pdMS_TO_TICKS(ms));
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
  // Bulut kullanıcısı Firebase ile zaten giriş yaptı: cihazın iç anahtarıyla
  // iki aşamalı doğrulamadan geçer (eslesme.ino)
  h.addHeader("X-GM-Auth", eslesmeIcToken());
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

// Aynı turdaki küçük yanıtlar tek yazmada gönderilir: panel açılırken gelen 3-4 istek
// için 3-4 ayrı gidiş-dönüş beklenmez. Büyük yanıtlar (geçmiş) belleği şişirmesin diye
// toplam bu sınırı geçince hemen yollanır.
static const size_t BULUT_TOPLU_EN_COK = 8000;
static JsonDocument bYanit;
static size_t bYanitBoy = 0;

bool bulutYanitGonder() {
  if (bYanit.isNull()) return true;
  String body; serializeJson(bYanit, body);
  bYanit.clear(); bYanitBoy = 0;   // gönderirken bellekte iki kopya durmasın
  return bulutDb("PATCH", "/tunel/" + bulutId, body, nullptr) == 200;
}

void bulutYanitEkle(const String& key, int code, const String& tip, const String& govde) {
  if (bYanitBoy && bYanitBoy + govde.length() > BULUT_TOPLU_EN_COK) bulutYanitGonder();
  JsonObject r = bYanit["r/" + key].to<JsonObject>();
  r["c"] = code;
  r["t"] = tip.length() ? tip : String("text/plain");
  r["b"] = govde;
  bYanit["q/" + key] = nullptr;
  bYanitBoy += govde.length() + 80;
}

// ---------------------------------------------------------------- ana görev
bool bulutBilgiGonder() {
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
  return c == 200;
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
      if (!bulutGiris()) {
        if (bGirisRed) vTaskDelay(pdMS_TO_TICKS(20000));
        else bulutHataBekle();
        continue;
      }
    }
    if (!temizlendi) {   // açılışta eski istek/yanıtları temizle
      if (bulutDb("DELETE", "/tunel/" + bulutId, "", nullptr) == 200) temizlendi = true;
    }

    unsigned long now = millis();
    // Tehlike seviyesi değişince 30 sn beklemeden hemen bildir (uygulamalar anında uyarsın)
    static int sonSeviye = -1;
    bool seviyeDegisti = (level != sonSeviye);
    if (sonBilgi == 0 || seviyeDegisti || now - sonBilgi >= 30000UL) {
      sonBilgi = now;
      sonSeviye = level;
      if (!bulutBilgiGonder()) sonSeviye = -1;   // gitmediyse 30 sn bekleme, sonraki turda yeniden dene
    }

    // İstek kuyruğu
    String resp;
    int c = bulutDb("GET", "/tunel/" + bulutId + "/q", "", &resp);
    if (c == 401) { bToken = ""; bulutDurum("yetki yok (401)"); vTaskDelay(pdMS_TO_TICKS(5000)); continue; }
    if (c != 200) {
      bulutDurum("veritabanı hatası (" + String(c) + ")");
      bulutHataBekle();
      continue;
    }
    bHata = 0;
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
          if (!bulutIzinli(m, p)) { bulutYanitEkle(key, 403, "text/plain", "Bu işlem yalnızca yerel ağda yapılabilir."); continue; }
          String yol = p; int qi = yol.indexOf('?'); if (qi >= 0) yol = yol.substring(0, qi);
          if (yol == "/save" || yol == "/reboot") {
            // Cihaz yeniden başlayacağı için yanıtı ÖNCE yaz
            bulutYanitEkle(key, 200, "text/plain", "Cihaz yeniden başlatılıyor");
            bulutYanitGonder();
            int k; String t, g;
            bulutYerel(m, p, b, ct, k, t, g);
            continue;
          }
          int k; String t, g;
          bulutYerel(m, p, b, ct, k, t, g);
          bulutYanitEkle(key, k, t, g);
        }
        bulutYanitGonder();
        sonIstek = millis();
      }
    }
    // Panel açıkken hızlı, kapalıyken saniyede bir kontrol (ayda yaklaşık 0,9 GB; ücretsiz sınır 10 GB)
    bool aktif = sonIstek && millis() - sonIstek < 60000UL;
    if (sonIstek && !aktif) {
      // Panel kapatılırken yolda olan yanıtlar sahipsiz kalır: kullanım bitince temizle
      sonIstek = 0;
      bulutDb("DELETE", "/tunel/" + bulutId + "/r", "", nullptr);
    }
    vTaskDelay(pdMS_TO_TICKS(aktif ? 150 : 1000));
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
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<meta name='theme-color' content='#090a0c'><title>Bulut bağlantısı</title><script src='/i18n.js'></script>"
    "<style>:root{--bg:#090a0c;--s1:#111317;--s2:#171a20;--ln:rgba(255,255,255,.12);--txt:#f2f4f7;--mut:#8e96a6;--acc:#ff5a36;--af:#ffffff;--ok:#22c55e}"
    "*{box-sizing:border-box}body{margin:0;font:14.5px/1.5 system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;background:var(--bg);color:var(--txt);padding:max(18px,env(safe-area-inset-top)) 16px max(28px,env(safe-area-inset-bottom))}"
    ".c{max-width:560px;margin:0 auto;background:var(--s1);border:1px solid var(--ln);border-radius:16px;padding:20px}"
    "h1{font-size:19px;font-weight:750;letter-spacing:-.015em;margin:0 0 6px}p{color:var(--mut);margin:4px 0 14px;font-size:13.5px}"
    "label{display:block;margin:12px 0 5px;color:var(--mut);font-size:12px;font-weight:650}"
    "input[type=text],input[type=password]{width:100%;padding:10px 12px;border-radius:10px;border:1px solid var(--ln);background:var(--s2);color:var(--txt);font-size:14px;min-height:42px;outline:none}"
    "input:focus{border-color:var(--acc);box-shadow:0 0 0 3px rgba(255,90,54,.18)}"
    ".sw{display:flex;align-items:center;gap:10px;cursor:pointer;font-size:13.5px;color:var(--txt);font-weight:650;margin:14px 0 4px;user-select:none}"
    ".sw input{position:absolute;opacity:0;width:1px;height:1px}.sw .tr{width:42px;height:24px;border-radius:999px;background:#1e222b;border:1px solid var(--ln);position:relative;transition:.18s;flex:none}"
    ".sw .tr::after{content:'';position:absolute;top:2px;left:2px;width:18px;height:18px;border-radius:50%;background:var(--mut);transition:.18s}"
    ".sw input:checked+.tr{background:var(--acc);border-color:var(--acc)}.sw input:checked+.tr::after{left:20px;background:var(--af)}"
    ".act{display:flex;gap:8px;flex-wrap:wrap;margin-top:16px;padding-top:12px;border-top:1px solid var(--ln)}"
    ".b{display:inline-flex;align-items:center;justify-content:center;min-height:42px;padding:10px 16px;border-radius:10px;border:1px solid transparent;background:var(--acc);color:var(--af);font-weight:750;text-decoration:none;cursor:pointer;font-size:13.5px;font-family:inherit}"
    ".g{background:var(--s2);color:var(--txt);border-color:var(--ln)}"
    ".r{display:flex;justify-content:space-between;align-items:center;gap:12px;border-top:1px solid var(--ln);padding:9px 0;font-size:13.5px}.r:first-of-type{border-top:0}"
    ".r span:first-child{color:var(--mut)}.r b,.r span:last-child{font-variant-numeric:tabular-nums;text-align:right;word-break:break-word}"
    ".ok{padding:10px 12px;border-radius:10px;background:rgba(34,197,94,.12);border:1px solid rgba(34,197,94,.35);color:var(--ok);font-size:13px;font-weight:600;margin-bottom:12px}"
    ".mono{font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12.5px}@media(max-width:639px){input[type=text],input[type=password]{font-size:16px}}</style></head><body><div class='c'>"
    "<h1>Bulut bağlantısı</h1><p>Cihazın internetten izlenebilmesi için Firebase bilgileri. "
    "Bu bilgiler kurulum betiğinin oluşturduğu <b>CIHAZ_BILGILERI.txt</b> dosyasında yazar.</p>");
  if (kayit) h += F("<div class='ok'>Kaydedildi. Bağlantı birkaç saniye içinde kurulur.</div>");
  h += "<div class='r'><span>Durum</span><b>" + escHtml(bulutDurumOku()) + "</b></div>";
  h += "<div class='r'><span>Son başarılı iletişim</span><span>" + String(bulutSonBasari ? (String(ago) + " sn önce") : String("-")) + "</span></div>";
  h += "<div class='r'><span>Cihaz kimliği</span><span class='mono'>" + bulutId + "</span></div>";
  h += F("<form method='POST' action='/bulut'>"
    "<label class='sw'><input type='checkbox' name='on' value='1' ");
  h += bulutOn ? "checked" : "";
  h += F("><span class='tr'></span><span>Bulut bağlantısı açık</span></label>"
    "<label>API anahtarı (apiKey)</label><input type='text' name='key' autocomplete='off' value='");
  h += escHtml(bulutApiKey);
  h += F("'><label>Veritabanı adresi (databaseURL)</label><input type='text' name='db' autocomplete='off' placeholder='https://...firebaseio.com' value='");
  h += escHtml(bulutDbUrl);
  h += F("'><label>Cihaz e-postası</label><input type='text' name='mail' autocomplete='off' value='");
  h += escHtml(bulutEmail);
  h += F("'><label>Cihaz şifresi</label><input type='password' name='pass' autocomplete='new-password' placeholder='");
  h += bulutPass.length() ? "(kayıtlı - değiştirmek için yazın)" : "";
  h += F("'><div class='act'><button class='b' type='submit'>Kaydet</button><a class='b g' href='/'>Panele dön</a></div></form></div></body></html>");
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
  server.on("/bulut", HTTP_GET, []() { if (yetkiGerekli()) handleBulutPage(); });
  server.on("/bulut", HTTP_POST, []() { if (yetkiGerekli()) handleBulutSave(); });
  server.on("/api/bulut-cfg", HTTP_GET, []() { if (yetkiGerekli()) handleBulutCfg(); });
}
