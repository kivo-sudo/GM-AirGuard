package com.kivo.havamonitor;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Vibrator;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.URL;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * Hava Monitörü - Android istemcisi.
 * Yerel ağdaki ESP32 hava kalitesi cihazını bulur (assets/baglan.html) ve
 * cihazın kendi web panelini tam ekran WebView içinde açar.
 */
public class MainActivity extends Activity {

    private static final String PICKER = "file:///android_asset/baglan.html";
    private static final int FILE_REQ = 41;
    /** İnternetten bağlanılan bulut paneli (kullanıcıya gösterilmez). */
    private static final String BULUT = "https://hava-monitor.web.app";

    private WebView web;
    private SharedPreferences prefs;
    private ValueCallback<Uri[]> fileCb;
    private volatile String deviceHost;
    private volatile boolean scanning;
    private boolean autoTried;

    // ---------------------------------------------------------------- tehlike uyarısı
    private static final String KANAL = "tehlike";
    static final String[] BASLIK = {
        "Hava temiz",
        "DİKKAT: Hava kirleniyor",
        "TEHLİKE: Gaz algılandı!"
    };
    static final String[] METIN = {
        "Ortam güvenli.",
        "Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
        "Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187"
    };
    private volatile Thread izleyici;      // yerel cihaz durumunu izleyen iş parçacığı
    private volatile int yerelSeviye = 0;  // yerel cihazın son bilinen tehlike seviyesi

    static int seviye(String durum) {
        if (durum == null) return 0;
        String d = durum.toUpperCase();
        if (d.equals("ALARM")) return 2;
        if (d.equals("UYARI") || d.equals("WARN")) return 1;
        return 0;
    }

    private void kanalHazirla() {
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel k = new NotificationChannel(KANAL, "Tehlike uyarıları", NotificationManager.IMPORTANCE_HIGH);
            k.setDescription("Hava kirlendiğinde veya gaz algılandığında uyarır");
            k.enableVibration(true);
            k.setVibrationPattern(new long[]{0, 400, 150, 400, 150, 400});
            k.enableLights(true);
            k.setLightColor(Color.RED);
            ((NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE)).createNotificationChannel(k);
        }
        if (Build.VERSION.SDK_INT >= 33
                && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"}, 7);
        }
    }

    /** Telefonun bildirim alanına tehlike uyarısı gönderir (seviye 0 = tehlike geçti). */
    void telefonBildirimi(int sev, String baslik, String metin) {
        try {
            NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
            Intent ac = new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
            PendingIntent pi = PendingIntent.getActivity(this, 0, ac,
                    PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0));
            Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, KANAL) : new Notification.Builder(this);
            b.setSmallIcon(sev > 0 ? android.R.drawable.ic_dialog_alert : android.R.drawable.ic_dialog_info)
             .setContentTitle(baslik).setContentText(metin)
             .setStyle(new Notification.BigTextStyle().bigText(metin))
             .setContentIntent(pi).setAutoCancel(true)
             .setColor(sev >= 2 ? Color.rgb(185, 28, 28) : (sev == 1 ? Color.rgb(180, 83, 9) : Color.rgb(13, 148, 136)));
            if (Build.VERSION.SDK_INT < 26) {
                b.setPriority(sev > 0 ? Notification.PRIORITY_MAX : Notification.PRIORITY_DEFAULT);
                if (sev > 0) b.setDefaults(Notification.DEFAULT_ALL);
            }
            if (sev >= 2) b.setCategory(Notification.CATEGORY_ALARM);
            nm.notify(1001, b.build());
            if (sev > 0) {
                Vibrator v = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
                if (v != null && v.hasVibrator()) v.vibrate(sev >= 2 ? new long[]{0, 400, 150, 400, 150, 400} : new long[]{0, 250, 120, 250}, -1);
            }
        } catch (Exception ignored) { }
    }

    /** Yerel cihaz panelinin üstüne renkli uyarı şeridi ekler / kaldırır. */
    private void seritGoster(int sev, String baslik, String metin) {
        js("(function(s,b,m){var e=document.getElementById('havaSerit');"
            + "if(!e){if(!document.body)return;e=document.createElement('div');e.id='havaSerit';document.body.appendChild(e);"
            + "var st=document.createElement('style');st.textContent='#havaSerit{position:fixed;left:0;right:0;top:0;z-index:2147483647;display:flex;gap:10px;align-items:center;padding:12px 14px;color:#fff;font:600 13px/1.35 system-ui,sans-serif;box-shadow:0 4px 18px rgba(0,0,0,.4)}"
            + "#havaSerit b{display:block;font-size:16px;font-weight:800}#havaSerit.u{background:#b45309}#havaSerit.a{background:#b91c1c;animation:hvS 1s steps(2,start) infinite}"
            + "@keyframes hvS{50%{background:#7f1d1d}}#havaSerit button{margin-left:auto;flex:none;border:2px solid #fff;background:none;color:#fff;font:800 13px system-ui;padding:8px 12px;border-radius:8px}';"
            + "document.head.appendChild(st);}"
            + "if(!s){e.style.display='none';return;}e.style.display='flex';e.className=s>1?'a':'u';"
            + "e.innerHTML='<span style=\"font-size:24px\">'+(s>1?'\\u{1F6A8}':'\\u26A0\\uFE0F')+'</span><div><b></b><span></span></div><button>Gördüm</button>';"
            + "e.querySelector('b').textContent=b;e.querySelector('div span').textContent=m;"
            + "e.querySelector('button').onclick=function(){e.style.display='none'};})("
            + sev + "," + JSONObject.quote(baslik) + "," + JSONObject.quote(metin) + ")");
    }

    /** Yerel ağdaki cihazın durumunu 4 sn'de bir kontrol eder; seviye değişince uyarır. */
    private void izlemeyiBaslat(final String host) {
        izlemeyiDurdur();
        yerelSeviye = 0;
        Thread t = new Thread(new Runnable() {
            @Override public void run() {
                int onceki = -1;
                while (izleyici == Thread.currentThread()) {
                    String j = probe(host, 3000);
                    if (j != null) {
                        try {
                            JSONObject o = new JSONObject(j);
                            int sev = seviye(o.optString("durum", o.optString("status")));
                            String ad = o.optString("name", "Cihaz");
                            yerelSeviye = sev;
                            if (onceki != -1 && sev != onceki || onceki == -1 && sev > 0) {
                                if (sev > 0 || onceki > 0)
                                    telefonBildirimi(sev, (sev == 0 ? "Tehlike geçti · " : "") + BASLIK[sev] + " – " + ad, METIN[sev]);
                                seritGoster(sev, BASLIK[sev] + " – " + ad, METIN[sev]);
                            }
                            onceki = sev;
                        } catch (Exception ignored) { }
                    }
                    try { Thread.sleep(4000); } catch (InterruptedException e) { return; }
                }
            }
        }, "tehlike-izleyici");
        izleyici = t;
        t.start();
    }

    private void izlemeyiDurdur() {
        Thread t = izleyici;
        izleyici = null;
        if (t != null) t.interrupt();
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        prefs = getSharedPreferences("hava", MODE_PRIVATE);
        kanalHazirla();

        Window w = getWindow();
        w.setStatusBarColor(Color.parseColor("#090A0C"));
        w.setNavigationBarColor(Color.parseColor("#090A0C"));

        web = new WebView(this);
        web.setBackgroundColor(Color.parseColor("#090A0C"));
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setLoadWithOverviewMode(true);
        s.setUseWideViewPort(true);
        s.setBuiltInZoomControls(false);
        s.setMediaPlaybackRequiresUserGesture(true);
        s.setCacheMode(WebSettings.LOAD_NO_CACHE);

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

            @Override
            public void onPageFinished(WebView v, String url) {
                // Sayfa yenilense de tehlike şeridi kaybolmasın
                if (izleyici != null && yerelSeviye > 0 && url != null && !url.startsWith("file:"))
                    seritGoster(yerelSeviye, BASLIK[yerelSeviye], METIN[yerelSeviye]);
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
                    startActivityForResult(Intent.createChooser(i, "Dosya seç"), FILE_REQ);
                } catch (ActivityNotFoundException e) {
                    fileCb = null;
                    return false;
                }
                return true;
            }
        });

        setContentView(web);
        if (savedInstanceState != null) {
            deviceHost = prefs.getString("host", null);
            autoTried = true;
            web.restoreState(savedInstanceState);
        }
        else web.loadUrl(PICKER);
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
    private static String hataMesaji(String host) {
        if (host != null && host.equalsIgnoreCase(Uri.parse(BULUT).getHost()))
            return "İnternet üzerinden bağlanılamadı. İnternet bağlantınızı kontrol edin.";
        return "Cihaza ulaşılamadı: " + host;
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
        web.saveState(out);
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
        super.onBackPressed();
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
            BufferedReader br = new BufferedReader(new InputStreamReader(c.getInputStream(), "UTF-8"));
            StringBuilder sb = new StringBuilder();
            String line;
            while ((line = br.readLine()) != null) sb.append(line);
            br.close();
            String j = sb.toString();
            if (!j.contains("\"mdns\"") || !j.contains("\"fw\"")) return null;
            new JSONObject(j); // geçerli JSON mu
            return j;
        } catch (Exception e) {
            return null;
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

        /** Uygulamaya gömülü bulut (Firebase) panelini açar; o sitenin içindeki gezinme uygulamada kalır. */
        @JavascriptInterface
        public void openCloud() {
            runOnUiThread(new Runnable() {
                @Override public void run() {
                    deviceHost = Uri.parse(BULUT).getHost();
                    izlemeyiDurdur();   // bulutta uyarıyı panel (app.js) bildirir
                    web.loadUrl(BULUT);
                }
            });
        }

        @JavascriptInterface
        public void open(final String host) {
            prefs.edit().putString("host", host).apply();
            runOnUiThread(new Runnable() {
                @Override public void run() {
                    deviceHost = host;
                    web.loadUrl("http://" + host + "/");
                    izlemeyiBaslat(host);
                }
            });
        }

        /** Bulut panelinin (app.js) tehlike bildirimi: telefonun bildirim alanına gönderir. */
        @JavascriptInterface
        public void bildir(int sev, String baslik, String metin) {
            telefonBildirimi(Math.max(0, Math.min(2, sev)), baslik, metin);
        }
    }

    @Override
    protected void onDestroy() {
        izlemeyiDurdur();
        if (web != null) {
            web.setVisibility(View.GONE);
            web.destroy();
        }
        super.onDestroy();
    }
}
