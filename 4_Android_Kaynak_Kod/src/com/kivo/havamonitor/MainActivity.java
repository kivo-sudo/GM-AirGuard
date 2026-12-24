package com.kivo.havamonitor;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.content.res.AssetFileDescriptor;
import android.graphics.Color;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.view.View;
import android.view.Window;
import android.webkit.CookieManager;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.URL;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * GM AirGuard - Android istemcisi.
 * Yerel ağdaki ESP32 hava kalitesi cihazını bulur (assets/baglan.html), iki aşamalı
 * doğrulamayla eşleşir (kod cihazın ekranında görünür) ve cihazın web panelini
 * tam ekran WebView içinde açar. Dil (Türkçe / İngilizce) ilk açılışta seçilir.
 */
public class MainActivity extends Activity {

    private static final String PICKER = "file:///android_asset/baglan.html";
    private static final int FILE_REQ = 41;
    /** İnternetten bağlanılan bulut paneli (kullanıcıya gösterilmez). */
    private static final String BULUT = "https://hava-monitor.web.app";
    /** Cihaz paneli bu adresten Montserrat ister; uygulama kendi içinden verir. */
    private static final String FONT_YOLU = "/gm-font/montserrat.ttf";

    private WebView web;
    private SharedPreferences prefs;
    private ValueCallback<Uri[]> fileCb;
    private volatile String deviceHost;
    private volatile boolean scanning;
    private boolean autoTried;

    // ---------------------------------------------------------------- dil
    /** "tr" veya "en"; ilk açılışta seçilene kadar "tr" gibi davranır. */
    String dil() {
        String d = prefs.getString("lang", "");
        return "en".equals(d) ? "en" : "tr";
    }

    String t(String tr, String en) {
        return "en".equals(dil()) ? en : tr;
    }

    // ---------------------------------------------------------------- buton sesleri
    // assets/sesler/<ad>.wav (Epidemic Sound). Dosya yoksa sessiz kalınır.
    private static final String[] SESLER = {"tik", "onay", "basari", "hata"};
    private SoundPool sesHavuzu;
    private final Map<String, Integer> sesId = new HashMap<>();

    private void sesleriYukle() {
        try {
            if (Build.VERSION.SDK_INT >= 21) {
                sesHavuzu = new SoundPool.Builder().setMaxStreams(3)
                        .setAudioAttributes(new AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_ASSISTANCE_SONIFICATION)
                                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
                        .build();
            }
            if (sesHavuzu == null) return;
            for (String ad : SESLER) {
                try {
                    AssetFileDescriptor fd = getAssets().openFd("sesler/" + ad + ".wav");
                    sesId.put(ad, sesHavuzu.load(fd, 1));
                } catch (Exception yok) { /* bu ses henüz eklenmedi */ }
            }
        } catch (Exception ignored) { }
    }

    void sesCal(String ad) {
        if (sesHavuzu == null || !prefs.getBoolean("ses", true)) return;
        Integer id = sesId.get(ad);
        if (id == null) id = sesId.get("tik");
        if (id != null) sesHavuzu.play(id, 0.8f, 0.8f, 1, 0, 1f);
    }

    // ---------------------------------------------------------------- tehlike uyarısı
    private static final String KANAL_GUNCEL = "guncelleme";
    private static final String SURUM_ADRESI = "https://hava-monitor.web.app/surum.json";
    private static final String INDIR_ADRESI = "https://hava-monitor.web.app/indir/";
    /** Daha yeni sürüm yayınlandıysa numarası, yoksa "" */
    volatile String yeniSurum = "";
    String baslik(int sev) { return Uyari.baslik(this, sev); }
    String metin(int sev) { return Uyari.metin(this, sev); }
    private volatile Thread izleyici;      // yerel cihaz durumunu izleyen iş parçacığı
    private volatile int yerelSeviye = 0;  // yerel cihazın son bilinen tehlike seviyesi

    static int seviye(String durum) {
        if (durum == null) return 0;
        String d = durum.toUpperCase(java.util.Locale.ROOT);
        if (d.equals("ALARM")) return 2;
        if (d.equals("UYARI") || d.equals("WARN")) return 1;
        return 0;
    }

    private void kanalHazirla() {
        Uyari.kanalHazirla(this);
        if (Build.VERSION.SDK_INT >= 33
                && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"}, 7);
        }
    }

    /** Telefonun bildirim alanına tehlike uyarısı gönderir (seviye 0 = tehlike geçti). */
    void telefonBildirimi(int sev, String baslik, String metin) { Uyari.goster(this, sev, baslik, metin); }

    /** Yerel cihaz panelinin üstüne renkli uyarı şeridi ekler / kaldırır. */
    private void seritGoster(int sev, String baslik, String metin) {
        js("(function(s,b,m,g){var e=document.getElementById('havaSerit');"
            + "if(!e){if(!document.body)return;e=document.createElement('div');e.id='havaSerit';e.setAttribute('data-gm-raw','1');document.body.appendChild(e);"
            + "var st=document.createElement('style');st.textContent='#havaSerit{position:fixed;left:0;right:0;top:0;z-index:2147483647;display:flex;gap:10px;align-items:center;padding:12px 14px;color:#fff;font:600 13px/1.35 Montserrat,system-ui,sans-serif;box-shadow:0 4px 18px rgba(0,0,0,.4)}"
            + "#havaSerit b{display:block;font-size:16px;font-weight:800}#havaSerit.u{background:#b45309}#havaSerit.a{background:#b91c1c;animation:hvS 1s steps(2,start) infinite}"
            + "@keyframes hvS{50%{background:#7f1d1d}}#havaSerit button{margin-left:auto;flex:none;border:2px solid #fff;background:none;color:#fff;font:800 13px Montserrat,system-ui;padding:8px 12px;border-radius:8px}';"
            + "document.head.appendChild(st);}"
            + "if(!s){e.style.display='none';return;}e.style.display='flex';e.className=s>1?'a':'u';"
            + "e.innerHTML='<span style=\"font-size:24px\">'+(s>1?'\\u{1F6A8}':'\\u26A0\\uFE0F')+'</span><div><b></b><span></span></div><button></button>';"
            + "e.querySelector('b').textContent=b;e.querySelector('div span').textContent=m;e.querySelector('button').textContent=g;"
            + "e.querySelector('button').onclick=function(){e.style.display='none'};})("
            + sev + "," + JSONObject.quote(baslik) + "," + JSONObject.quote(metin) + "," + JSONObject.quote(t("Gördüm", "Got it")) + ")");
    }

    /** Yerel ağdaki cihazın durumunu 4 sn'de bir kontrol eder; seviye değişince uyarır. */
    private void izlemeyiBaslat(final String host) {
        izlemeyiDurdur();
        yerelSeviye = 0;
        Thread th = new Thread(new Runnable() {
            @Override public void run() {
                int onceki = -1;
                while (izleyici == Thread.currentThread()) {
                    String j = probe(host, 3000);
                    if (j != null) {
                        try {
                            JSONObject o = new JSONObject(j);
                            int sev = seviye(o.optString("durum", o.optString("status")));
                            String ad = o.optString("name", t("Cihaz", "Device"));
                            yerelSeviye = sev;
                            if (onceki != -1 && sev != onceki || onceki == -1 && sev > 0) {
                                // Arka plan servisi çalışıyorsa bildirimi o verir; burada yalnız şerit gösterilir
                                if (!IzlemeServisi.calisiyor && (sev > 0 || onceki > 0))
                                    telefonBildirimi(sev, (sev == 0 ? t("Tehlike geçti · ", "Danger over · ") : "") + baslik(sev) + " – " + ad, metin(sev));
                                seritGoster(sev, baslik(sev) + " – " + ad, metin(sev));
                            }
                            onceki = sev;
                        } catch (Exception ignored) { }
                    }
                    try { Thread.sleep(4000); } catch (InterruptedException e) { return; }
                }
            }
        }, "tehlike-izleyici");
        izleyici = th;
        th.start();
    }

    private void izlemeyiDurdur() {
        Thread th = izleyici;
        izleyici = null;
        if (th != null) th.interrupt();
    }

    /** Cihaz ve bulut paneline dokunma sesi ekler. */
    private static final String SES_BETIGI =
        "(function(){if(window.__gmSes||!window.Hava)return;window.__gmSes=1;"
        + "document.addEventListener('click',function(e){var t=e.target&&e.target.closest&&e.target.closest("
        + "'button,a,.tab,.btn,.ibtn,.acc-dot,[role=button],input[type=checkbox],input[type=radio],label.switch,label.radcard,select,summary');"
        + "if(t)Hava.ses('tik');},true);})();";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        prefs = getSharedPreferences("hava", MODE_PRIVATE);
        kanalHazirla();
        sesleriYukle();

        Window w = getWindow();
        w.setStatusBarColor(Color.parseColor("#0D0D0F"));
        w.setNavigationBarColor(Color.parseColor("#0D0D0F"));

        web = new WebView(this);
        web.setBackgroundColor(Color.parseColor("#0D0D0F"));
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setLoadWithOverviewMode(true);
        s.setUseWideViewPort(true);
        s.setBuiltInZoomControls(false);
        s.setMediaPlaybackRequiresUserGesture(true);
        s.setCacheMode(WebSettings.LOAD_NO_CACHE);
        CookieManager.getInstance().setAcceptCookie(true);   // eşleşme anahtarı (gmauth) çerezde

        web.addJavascriptInterface(new Bridge(), "Hava");

        web.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest req) {
                return handleUrl(req.getUrl());
            }

            @SuppressWarnings("deprecation")
            @Override
            public boolean shouldOverrideUrlLoading(WebView v, String url) {
                return handleUrl(Uri.parse(url));
            }

            /** Cihaz paneli Montserrat'ı /gm-font/ adresinden ister: uygulamanın içinden verilir. */
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest req) {
                Uri u = req.getUrl();
                if (u != null && FONT_YOLU.equals(u.getPath())) {
                    try {
                        InputStream in = getAssets().open("fonts/Montserrat.ttf");
                        return new WebResourceResponse("font/ttf", null, in);
                    } catch (Exception ignored) { }
                }
                return super.shouldInterceptRequest(v, req);
            }

            @Override
            public void onPageFinished(WebView v, String url) {
                if (url == null || url.startsWith("file:")) return;
                v.evaluateJavascript(SES_BETIGI, null);
                // Sayfa yenilense de tehlike şeridi kaybolmasın
                if (izleyici != null && yerelSeviye > 0)
                    seritGoster(yerelSeviye, baslik(yerelSeviye), metin(yerelSeviye));
            }

            @Override
            public void onReceivedError(WebView v, WebResourceRequest req, WebResourceError err) {
                if (Build.VERSION.SDK_INT >= 23 && req.isForMainFrame()
                        && !req.getUrl().toString().startsWith("file:")) {
                    showPicker(hataMesaji(req.getUrl().getHost()));
                }
            }

            @SuppressWarnings("deprecation")
            @Override
            public void onReceivedError(WebView v, int code, String desc, String failingUrl) {
                if (Build.VERSION.SDK_INT < 23 && failingUrl != null && !failingUrl.startsWith("file:")) {
                    showPicker(hataMesaji(Uri.parse(failingUrl).getHost()));
                }
            }
        });

        web.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onShowFileChooser(WebView v, ValueCallback<Uri[]> cb, FileChooserParams p) {
                if (fileCb != null) fileCb.onReceiveValue(null);
                fileCb = cb;
                Intent i = new Intent(Intent.ACTION_GET_CONTENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                try {
                    startActivityForResult(Intent.createChooser(i, t("Dosya seç", "Choose file")), FILE_REQ);
                } catch (ActivityNotFoundException e) {
                    fileCb = null;
                    return false;
                }
                return true;
            }
        });

        setContentView(web);
        if (savedInstanceState != null) {
            deviceHost = savedInstanceState.getString("deviceHost");
            autoTried = true;
            web.restoreState(savedInstanceState);
            // Cihaz paneli açıkken uygulama yeniden kurulduysa tehlike izlemesi de sürsün
            if (deviceHost != null && savedInstanceState.getBoolean("izleniyor")) izlemeyiBaslat(deviceHost);
        }
        else web.loadUrl(PICKER);
        guncellemeDenetle();
        IzlemeServisi.guncelle(this);
    }

    @Override
    protected void onResume() {
        super.onResume();
        IzlemeServisi.mantik.goruldu();   // uygulama açıldı: uyarı görüldü, yinelenmesin
    }

    /** Pil tasarrufu arka plan takibini uyutmasın: Android'in kendi izin penceresi bir kez sorulur. */
    void pilIzniIste() {
        if (Build.VERSION.SDK_INT < 23 || !IzlemeServisi.acik(this) || prefs.getBoolean("pilSoruldu", false)) return;
        try {
            PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
            if (pm.isIgnoringBatteryOptimizations(getPackageName())) return;
            prefs.edit().putBoolean("pilSoruldu", true).apply();
            startActivity(new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, Uri.parse("package:" + getPackageName())));
        } catch (Exception ignored) { }
    }

    /** İzlenecek cihaz değişti: servisi başlat/durdur ve gerekiyorsa pil iznini sor. */
    void takibiGuncelle() {
        runOnUiThread(new Runnable() {
            @Override public void run() {
                IzlemeServisi.guncelle(MainActivity.this);
                if (IzlemeServisi.hedefVar(MainActivity.this)) pilIzniIste();
            }
        });
    }

    // ---------------------------------------------------------------- tema
    /** "auto" (telefonun ayarı), "dark" (karanlık) veya "light" (aydınlık) */
    String tema() {
        String t = prefs.getString("tema", "auto");
        return "dark".equals(t) || "light".equals(t) ? t : "auto";
    }

    boolean aydinlik() {
        String t = tema();
        if (!"auto".equals(t)) return "light".equals(t);
        int gece = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        return gece != Configuration.UI_MODE_NIGHT_YES;
    }

    /** Panel adresine eklenen dil ve tema parametreleri */
    String panelParametre() { return "lang=" + dil() + "&theme=" + (aydinlik() ? "light" : "dark"); }

    // ---------------------------------------------------------------- yeni sürüm bildirimi
    static int[] surumSayi(String v) {
        String[] p = v.trim().split("\\.");
        int[] r = new int[3];
        for (int i = 0; i < 3 && i < p.length; i++) {
            try { r[i] = Integer.parseInt(p[i].replaceAll("[^0-9]", "")); } catch (Exception ignored) { }
        }
        return r;
    }

    static boolean dahaYeni(String a, String b) {
        int[] x = surumSayi(a), y = surumSayi(b);
        for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
        return false;
    }

    /** Açılışta hava-monitor.web.app/surum.json okunur; yeni sürüm varsa bildirim ve şerit gösterilir. */
    void guncellemeDenetle() {
        new Thread(new Runnable() {
            @Override public void run() {
                try {
                    HttpURLConnection c = (HttpURLConnection) new URL(SURUM_ADRESI + "?t=" + System.currentTimeMillis()).openConnection();
                    c.setConnectTimeout(6000); c.setReadTimeout(6000);
                    BufferedReader r = new BufferedReader(new InputStreamReader(c.getInputStream(), "UTF-8"));
                    StringBuilder sb = new StringBuilder(); String l;
                    while ((l = r.readLine()) != null) sb.append(l);
                    r.close();
                    JSONObject j = new JSONObject(sb.toString());
                    String v = j.optString("android", j.optString("surum", ""));
                    String bu = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
                    if (v.length() == 0 || !dahaYeni(v, bu)) return;
                    yeniSurum = v;
                    runOnUiThread(new Runnable() {
                        @Override public void run() {
                            guncellemeBildirimi(yeniSurum);
                            js("window.gmGuncel&&gmGuncel('" + yeniSurum.replaceAll("[^0-9.]", "") + "')");
                        }
                    });
                } catch (Exception ignored) { }
            }
        }).start();
    }

    void guncellemeBildirimi(String v) {
        try {
            NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
            if (Build.VERSION.SDK_INT >= 26) {
                nm.createNotificationChannel(new NotificationChannel(KANAL_GUNCEL, t("Güncellemeler", "Updates"), NotificationManager.IMPORTANCE_DEFAULT));
            }
            Intent ac = new Intent(Intent.ACTION_VIEW, Uri.parse(INDIR_ADRESI));
            PendingIntent pi = PendingIntent.getActivity(this, 2, ac,
                    PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0));
            Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, KANAL_GUNCEL) : new Notification.Builder(this);
            String metin = "GM AirGuard v" + v + t(" indirilebilir. İndirmek için dokunun.", " is available. Tap to download.");
            b.setSmallIcon(android.R.drawable.stat_sys_download_done)
             .setContentTitle(t("Yeni sürüm var, indir", "New version available, download it"))
             .setContentText(metin).setStyle(new Notification.BigTextStyle().bigText(metin))
             .setContentIntent(pi).setAutoCancel(true).setColor(Color.rgb(255, 90, 54));
            nm.notify(1002, b.build());
        } catch (Exception ignored) { }
    }

    /** Cihaz dışındaki bağlantılar (ör. OTA portalı) harici tarayıcıda açılır. */
    private boolean handleUrl(Uri u) {
        String scheme = u.getScheme();
        if ("file".equals(scheme)) return false;
        String host = u.getHost();
        if (deviceHost != null && host != null && hostOnly(deviceHost).equalsIgnoreCase(host)) return false;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, u));
        } catch (Exception ignored) { }
        return true;
    }

    /** Bulut adresi hata mesajında da görünmesin. */
    private String hataMesaji(String host) {
        if (host != null && host.equalsIgnoreCase(Uri.parse(BULUT).getHost()))
            return t("İnternet üzerinden bağlanılamadı. İnternet bağlantınızı kontrol edin.",
                     "Could not connect over the internet. Check your internet connection.");
        return t("Cihaza ulaşılamadı: ", "Could not reach the device: ") + host;
    }

    private static String hostOnly(String h) {
        int c = h.indexOf(':');
        return c > 0 ? h.substring(0, c) : h;
    }

    private void showPicker(final String msg) {
        runOnUiThread(new Runnable() {
            @Override public void run() {
                deviceHost = null;
                izlemeyiDurdur();
                String url = PICKER + "?manual=1";
                if (msg != null) url += "&msg=" + Uri.encode(msg);
                web.loadUrl(url);
            }
        });
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        if (req == FILE_REQ && fileCb != null) {
            Uri[] r = null;
            if (res == RESULT_OK && data != null && data.getData() != null) r = new Uri[]{data.getData()};
            fileCb.onReceiveValue(r);
            fileCb = null;
            return;
        }
        super.onActivityResult(req, res, data);
    }

    @Override
    protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putString("deviceHost", deviceHost);
        out.putBoolean("izleniyor", izleyici != null);
        web.saveState(out);
    }

    @Override
    protected void onPause() {
        super.onPause();
        try { CookieManager.getInstance().flush(); } catch (Exception ignored) { }
    }

    @Override
    public void onBackPressed() {
        String cur = web.getUrl();
        boolean onDevice = cur != null && !cur.startsWith("file:");
        if (onDevice) {
            if (web.canGoBack()) {
                String prev = web.copyBackForwardList().getItemAtIndex(
                        web.copyBackForwardList().getCurrentIndex() - 1).getUrl();
                if (prev != null && !prev.startsWith("file:")) { web.goBack(); return; }
            }
            showPicker(null);
            return;
        }
        // Başlangıç ekranında açık bir alt ekran (ayarlar / kod) varsa önce onu kapat
        web.evaluateJavascript("(window.geriTusu&&geriTusu())?'1':'0'", new ValueCallback<String>() {
            @Override public void onReceiveValue(String r) {
                if (!"\"1\"".equals(r)) MainActivity.super.onBackPressed();
            }
        });
    }

    private void js(final String code) {
        runOnUiThread(new Runnable() {
            @Override public void run() { web.evaluateJavascript(code, null); }
        });
    }

    /** /api/status yanıtı cihaza aitse JSON metnini döndürür, değilse null. */
    static String probe(String host, int timeout) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL("http://" + host + "/api/status").openConnection();
            c.setConnectTimeout(timeout);
            c.setReadTimeout(timeout + 1500);
            c.setUseCaches(false);
            if (c.getResponseCode() != 200) return null;
            String j = oku(c.getInputStream());
            if (!j.contains("\"mdns\"") || !j.contains("\"fw\"")) return null;
            new JSONObject(j); // geçerli JSON mu
            return j;
        } catch (Exception e) {
            return null;
        } finally {
            if (c != null) c.disconnect();
        }
    }

    static String oku(InputStream in) throws Exception {
        BufferedReader br = new BufferedReader(new InputStreamReader(in, "UTF-8"));
        StringBuilder sb = new StringBuilder();
        String line;
        while ((line = br.readLine()) != null) sb.append(line);
        br.close();
        return sb.toString();
    }

    /** Cihazın eşleştirme uçlarına istek. Yanıt: {kod, gövde}; bağlantı yoksa kod -1. */
    String[] istek(String host, String yol, String govde) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL("http://" + host + yol).openConnection();
            c.setConnectTimeout(4000);
            c.setReadTimeout(6000);
            c.setUseCaches(false);
            String tok = prefs.getString("tok:" + host, "");
            if (tok.length() > 0) c.setRequestProperty("X-GM-Auth", tok);
            if (govde != null) {
                c.setRequestMethod("POST");
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded");
                OutputStream os = c.getOutputStream();
                os.write(govde.getBytes("UTF-8"));
                os.close();
            }
            int k = c.getResponseCode();
            String j = "";
            try { j = oku(k < 400 ? c.getInputStream() : c.getErrorStream()); } catch (Exception ignored) { }
            return new String[]{String.valueOf(k), j};
        } catch (Exception e) {
            return new String[]{"-1", ""};
        } finally {
            if (c != null) c.disconnect();
        }
    }

    static List<String> localPrefixes() {
        List<String> out = new ArrayList<>();
        try {
            for (NetworkInterface ni : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!ni.isUp() || ni.isLoopback()) continue;
                for (InetAddress a : Collections.list(ni.getInetAddresses())) {
                    if (!(a instanceof Inet4Address)) continue;
                    byte[] b = a.getAddress();
                    int b0 = b[0] & 255, b1 = b[1] & 255, b2 = b[2] & 255;
                    boolean priv = b0 == 10 || (b0 == 172 && b1 >= 16 && b1 <= 31) || (b0 == 192 && b1 == 168);
                    if (!priv) continue;
                    String p = b0 + "." + b1 + "." + b2 + ".";
                    if (!out.contains(p)) out.add(p);
                }
            }
        } catch (Exception ignored) { }
        return out;
    }

    class Bridge {
        // ---------------- dil ve ayarlar
        /** Seçilmiş dil; ilk açılışta "" (dil seçme ekranı gösterilir). */
        @JavascriptInterface
        public String lang() { return prefs.getString("lang", ""); }

        @JavascriptInterface
        public void setLang(String l) {
            if (!"tr".equals(l) && !"en".equals(l)) return;
            prefs.edit().putString("lang", l).apply();
            runOnUiThread(new Runnable() { @Override public void run() { kanalHazirla(); } });
        }

        @JavascriptInterface
        public boolean sesAcik() { return prefs.getBoolean("ses", true); }

        @JavascriptInterface
        public String tema() { return MainActivity.this.tema(); }

        @JavascriptInterface
        public void setTema(String t) {
            if (!"auto".equals(t) && !"dark".equals(t) && !"light".equals(t)) return;
            prefs.edit().putString("tema", t).apply();
        }

        @JavascriptInterface
        public boolean temaAydinlik() { return aydinlik(); }

        /** Yeni sürüm varsa numarası, yoksa "" */
        @JavascriptInterface
        public String yeniSurum() { return yeniSurum; }

        @JavascriptInterface
        public void indir() {
            try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(INDIR_ADRESI))); } catch (Exception ignored) { }
        }

        @JavascriptInterface
        public void setSes(boolean acik) { prefs.edit().putBoolean("ses", acik).apply(); }

        @JavascriptInterface
        public void ses(String ad) { sesCal(ad); }

        @JavascriptInterface
        public String surum() {
            try { return getPackageManager().getPackageInfo(getPackageName(), 0).versionName; }
            catch (Exception e) { return ""; }
        }

        /** Bütün cihaz eşleşmelerini unutur: sonraki bağlantıda yine kod istenir. */
        @JavascriptInterface
        public void eslesmeleriUnut() {
            SharedPreferences.Editor e = prefs.edit();
            for (String k : prefs.getAll().keySet()) if (k.startsWith("tok:")) e.remove(k);
            e.remove("takipHost");
            e.apply();
            IzlemeServisi.mantik.yereliUnut();
            takibiGuncelle();
            runOnUiThread(new Runnable() {
                @Override public void run() {
                    try { CookieManager.getInstance().removeAllCookies(null); } catch (Exception ignored) { }
                }
            });
        }

        // ---------------- cihaz bulma
        @JavascriptInterface
        public String lastHost() {
            return prefs.getString("host", "");
        }

        @JavascriptInterface
        public boolean shouldAuto() {
            if (autoTried) return false;
            autoTried = true;
            return true;
        }

        @JavascriptInterface
        public void probeHost(final String host) {
            new Thread(new Runnable() {
                @Override public void run() {
                    String j = probe(host, 3000);
                    js("onProbe(" + JSONObject.quote(host) + "," + (j == null ? "null" : JSONObject.quote(j)) + ")");
                }
            }).start();
        }

        @JavascriptInterface
        public void scan() {
            if (scanning) return;
            scanning = true;
            new Thread(new Runnable() {
                @Override public void run() {
                    final List<String> prefixes = localPrefixes();
                    final List<String> hosts = new ArrayList<>();
                    String last = prefs.getString("host", "");
                    if (last.length() > 0) hosts.add(last);
                    for (String h : new String[]{"192.168.4.1", "hava-n2111-01.local", "gasmon.local"})
                        if (!hosts.contains(h)) hosts.add(h);
                    for (String p : prefixes)
                        for (int i = 1; i < 255; i++) { String h = p + i; if (!hosts.contains(h)) hosts.add(h); }

                    final int total = hosts.size();
                    final AtomicInteger done = new AtomicInteger();
                    final AtomicInteger found = new AtomicInteger();
                    ExecutorService pool = Executors.newFixedThreadPool(48);
                    for (final String h : hosts) {
                        pool.execute(new Runnable() {
                            @Override public void run() {
                                String j = probe(h, h.endsWith(".local") ? 2500 : 900);
                                if (j != null) {
                                    found.incrementAndGet();
                                    js("onFound(" + JSONObject.quote(h) + "," + JSONObject.quote(j) + ")");
                                }
                                int n = done.incrementAndGet();
                                if (n % 8 == 0 || n == total) js("onProgress(" + n + "," + total + ")");
                            }
                        });
                    }
                    pool.shutdown();
                    try { pool.awaitTermination(60, TimeUnit.SECONDS); } catch (InterruptedException ignored) { }
                    scanning = false;
                    js("onScanDone(" + found.get() + "," + prefixes.size() + ")");
                }
            }).start();
        }

        // ---------------- iki aşamalı doğrulama
        /**
         * Bu uygulama cihazla eşleşmiş mi? onPairCheck(host, durum):
         * "ok" = eşleşmiş ya da cihaz kod istemiyor, "need" = kod gerekli, "err" = cihaza ulaşılamadı.
         */
        @JavascriptInterface
        public void pairCheck(final String host) {
            new Thread(new Runnable() {
                @Override public void run() {
                    String[] r = istek(host, "/api/pair/check", null);
                    String durum;
                    int k = Integer.parseInt(r[0]);
                    if (k == 404) durum = "ok";              // eski firmware: doğrulama yok
                    else if (k != 200) durum = "err";
                    else {
                        try {
                            JSONObject o = new JSONObject(r[1]);
                            durum = (o.optBoolean("auth") || !o.optBoolean("required", true)) ? "ok" : "need";
                        } catch (Exception e) { durum = "err"; }
                    }
                    js("onPairCheck(" + JSONObject.quote(host) + "," + JSONObject.quote(durum) + ")");
                }
            }).start();
        }

        /** Cihazdan ekranında yeni kod göstermesini ister. onPairStart(host, json|null) */
        @JavascriptInterface
        public void pairStart(final String host) {
            new Thread(new Runnable() {
                @Override public void run() {
                    String[] r = istek(host, "/api/pair/start", "");
                    String j = "-1".equals(r[0]) || r[1].length() == 0 ? null : r[1];
                    js("onPairStart(" + JSONObject.quote(host) + "," + (j == null ? "null" : JSONObject.quote(j)) + ")");
                }
            }).start();
        }

        /** Kodu cihaza gönderir; doğruysa anahtar saklanır. onPairVerify(host, json|null) */
        @JavascriptInterface
        public void pairVerify(final String host, final String kod) {
            new Thread(new Runnable() {
                @Override public void run() {
                    String temiz = kod == null ? "" : kod.replaceAll("[^0-9]", "");
                    String[] r = istek(host, "/api/pair/verify", "kod=" + temiz);
                    String j = "-1".equals(r[0]) || r[1].length() == 0 ? null : r[1];
                    if (j != null) {
                        try {
                            JSONObject o = new JSONObject(j);
                            if (o.optBoolean("ok") && o.optString("token").length() == 32)
                                prefs.edit().putString("tok:" + host, o.optString("token")).apply();
                        } catch (Exception ignored) { }
                    }
                    js("onPairVerify(" + JSONObject.quote(host) + "," + (j == null ? "null" : JSONObject.quote(j)) + ")");
                }
            }).start();
        }

        // ---------------- paneli açma
        /** Uygulamaya gömülü bulut (Firebase) panelini açar; o sitenin içindeki gezinme uygulamada kalır. */
        @JavascriptInterface
        public void openCloud() {
            runOnUiThread(new Runnable() {
                @Override public void run() {
                    deviceHost = Uri.parse(BULUT).getHost();
                    izlemeyiDurdur();   // bulutta uyarıyı panel (app.js) bildirir
                    // Bulut dosyaları telefonda saklansın (değişmişse sunucu yenisini verir)
                    web.getSettings().setCacheMode(WebSettings.LOAD_DEFAULT);
                    web.loadUrl(BULUT + "/?" + panelParametre());
                }
            });
        }

        @JavascriptInterface
        public void open(final String host) {
            prefs.edit().putString("host", host).putString("takipHost", host).apply();
            final String tok = prefs.getString("tok:" + host, "");
            runOnUiThread(new Runnable() {
                @Override public void run() {
                    deviceHost = host;
                    String url = "http://" + host + "/?" + panelParametre();
                    if (tok.length() == 32) url += "&gmauth=" + tok;
                    web.getSettings().setCacheMode(WebSettings.LOAD_NO_CACHE);   // yerel panel hep cihazdan
                    web.loadUrl(url);
                    izlemeyiBaslat(host);
                    takibiGuncelle();
                }
            });
        }

        /** Bulut panelinin (app.js) tehlike bildirimi: telefonun bildirim alanına gönderir. */
        @JavascriptInterface
        public void bildir(int sev, String baslik, String metin) {
            int s = Math.max(0, Math.min(2, sev));
            IzlemeServisi.mantik.panelUyardi(s, String.valueOf(baslik), SystemClock.elapsedRealtime());
            telefonBildirimi(s, baslik, metin);
        }

        // ---------------- arka planda takip
        @JavascriptInterface
        public boolean arkaplanAcik() { return IzlemeServisi.acik(MainActivity.this); }

        @JavascriptInterface
        public void setArkaplan(boolean acik) {
            // Yeniden açılınca pil izni daha önce reddedildiyse bir kez daha sorulur
            prefs.edit().putBoolean("arkaplan", acik).putBoolean("pilSoruldu", false).apply();
            takibiGuncelle();
        }

        /**
         * Bulut paneli giriş yapınca oturumunu verir, çıkış yapınca "" gönderir.
         * Böylece uygulama kapalıyken de cihaz internetten izlenir. Şifre alınmaz.
         */
        @JavascriptInterface
        public void bulutTakip(String j) {
            SharedPreferences.Editor e = prefs.edit();
            try {
                JSONObject o = new JSONObject(j == null || j.length() == 0 ? "{}" : j);
                Uri db = Uri.parse(o.optString("db"));
                String h = db.getHost() == null ? "" : db.getHost();
                if (o.optString("rt").length() > 20 && "https".equals(db.getScheme())
                        && (h.endsWith(".firebasedatabase.app") || h.endsWith(".firebaseio.com")))
                    e.putString("bulutRt", o.optString("rt")).putString("bulutKey", o.optString("key")).putString("bulutDb", "https://" + h);
                else e.remove("bulutRt").remove("bulutKey").remove("bulutDb");
            } catch (Exception x) { return; }
            e.apply();
            takibiGuncelle();
        }
    }

    @Override
    protected void onDestroy() {
        izlemeyiDurdur();
        if (sesHavuzu != null) { sesHavuzu.release(); sesHavuzu = null; }
        if (web != null) {
            web.setVisibility(View.GONE);
            web.destroy();
        }
        super.onDestroy();
    }
}
