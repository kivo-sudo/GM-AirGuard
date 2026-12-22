package com.kivo.havamonitor;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;
import android.os.SystemClock;

import org.json.JSONObject;

import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.util.Iterator;

/**
 * Uygulama kapalıyken de cihazı izler ve tehlikede telefonu uyarır.
 *   - Aynı Wi-Fi'da: cihazın /api/status adresi (5 sn'de bir)
 *   - Dışarıda: bulut paneline giriş yapıldıysa Firebase'deki cihaz kaydı (20 sn'de bir)
 * Android, sürekli çalışan servisler için kalıcı ve sessiz bir bildirim gösterilmesini ister.
 */
public class IzlemeServisi extends Service {
    static final String KANAL_IZLEME = "izleme";
    static final String DURDUR = "com.kivo.havamonitor.DURDUR";
    static final String GORULDU = "com.kivo.havamonitor.GORULDU";
    private static final int KALICI = 2001;

    static volatile boolean calisiyor;
    static final TakipMantigi mantik = new TakipMantigi();

    private SharedPreferences prefs;
    private volatile Thread is;
    private PowerManager.WakeLock uyanik;
    private WifiManager.WifiLock wifi;
    private String sonYazi = "";

    // ---------------------------------------------------------------- açma / kapama
    static SharedPreferences ayar(Context c) { return c.getSharedPreferences("hava", MODE_PRIVATE); }

    static boolean acik(Context c) { return ayar(c).getBoolean("arkaplan", true); }

    static boolean hedefVar(Context c) {
        SharedPreferences p = ayar(c);
        return p.getString("takipHost", "").length() > 0 || p.getString("bulutRt", "").length() > 0;
    }

    /** Açıksa ve izlenecek cihaz varsa servisi başlatır, yoksa durdurur. */
    static void guncelle(Context c) {
        Intent i = new Intent(c, IzlemeServisi.class);
        try {
            if (!acik(c) || !hedefVar(c)) { c.stopService(i); return; }
            if (Build.VERSION.SDK_INT >= 26) c.startForegroundService(i); else c.startService(i);
        } catch (Exception ignored) { }   // Android arka planda başlatmaya izin vermedi: uygulama açılınca başlar
    }

    /** Telefon yeniden başlayınca ve uygulama güncellenince takip sürsün. */
    public static class Baslatici extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent i) {
            String a = i == null ? null : i.getAction();
            if (Intent.ACTION_BOOT_COMPLETED.equals(a) || Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) guncelle(c);
        }
    }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override
    public void onCreate() {
        super.onCreate();
        prefs = ayar(this);
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
            NotificationChannel k = new NotificationChannel(KANAL_IZLEME, t("Arka planda takip", "Background monitoring"), NotificationManager.IMPORTANCE_LOW);
            k.setShowBadge(false);
            nm.createNotificationChannel(k);
        }
        Uyari.kanalHazirla(this);
    }

    @Override
    public int onStartCommand(Intent i, int flags, int id) {
        String a = i == null ? null : i.getAction();
        try { startForeground(KALICI, kalici(sonYazi.length() > 0 ? sonYazi : t("Takip başlıyor…", "Starting…"))); }
        catch (Exception e) { stopSelf(); return START_NOT_STICKY; }
        if (DURDUR.equals(a)) prefs.edit().putBoolean("arkaplan", false).apply();
        if (GORULDU.equals(a)) mantik.goruldu();
        if (!acik(this) || !hedefVar(this)) { stopSelf(); return START_NOT_STICKY; }
        if (is == null) baslat();
        return START_STICKY;
    }

    private void baslat() {
        try {
            uyanik = ((PowerManager) getSystemService(POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "hava:izleme");
            uyanik.setReferenceCounted(false);
            uyanik.acquire();
            wifi = ((WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE)).createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "hava:izleme");
            wifi.setReferenceCounted(false);
            wifi.acquire();
        } catch (Exception ignored) { }
        Thread th = new Thread(new Runnable() { @Override public void run() { dongu(); } }, "arkaplan-izleme");
        is = th;
        calisiyor = true;
        th.start();
    }

    @Override
    public void onDestroy() {
        calisiyor = false;
        Thread th = is; is = null;
        if (th != null) th.interrupt();
        try { if (uyanik != null) uyanik.release(); } catch (Exception ignored) { }
        try { if (wifi != null) wifi.release(); } catch (Exception ignored) { }
        super.onDestroy();
    }

    // ---------------------------------------------------------------- izleme döngüsü
    private void dongu() {
        long yerelSira = 0, bulutSira = 0;
        int yerelHata = 0;
        boolean yerelVar = false, bulutVar = false;
        String yerelAd = "";
        while (is == Thread.currentThread()) {
            long s = SystemClock.elapsedRealtime();
            String host = prefs.getString("takipHost", "");
            if (host.length() == 0) yerelVar = false;
            else if (s >= yerelSira) {
                String j = MainActivity.probe(host, 3000);
                if (j != null) try {
                    JSONObject o = new JSONObject(j);
                    yerelAd = o.optString("name", t("Cihaz", "Device"));
                    bildir(mantik.yerel(yerelAd, MainActivity.seviye(o.optString("durum", o.optString("status"))), SystemClock.elapsedRealtime()));
                } catch (Exception e) { j = null; }
                if (j != null) { yerelVar = true; yerelHata = 0; }
                else if (++yerelHata >= 3) yerelVar = false;
                // Evden uzaktayken pili boşa harcamamak için seyrek dene
                yerelSira = SystemClock.elapsedRealtime() + (yerelHata >= 6 ? 30000 : 5000);
            }
            if (prefs.getString("bulutRt", "").length() == 0) bulutVar = false;
            else if (s >= bulutSira) {
                bulutVar = bulutBak();
                bulutSira = SystemClock.elapsedRealtime() + 20000;
            }
            if (is != Thread.currentThread()) return;
            yaz(yerelVar, bulutVar, yerelAd);
            try { Thread.sleep(1000); } catch (InterruptedException e) { return; }
        }
    }

    private void yaz(boolean yerelVar, boolean bulutVar, String ad) {
        int sev = mantik.enYuksek();
        String y;
        if (!yerelVar && !bulutVar) {
            y = prefs.getString("bulutRt", "").length() > 0 || prefs.getString("takipHost", "").length() == 0
                ? t("Cihaza ulaşılamıyor. İnternet bağlantısını kontrol edin.", "Cannot reach the device. Check the internet connection.")
                : t("Cihaza ulaşılamıyor. Evden uzakta uyarı için uygulamada \"İnternetten bağlan\" ile giriş yapın.",
                    "Cannot reach the device. For alerts away from home, sign in with \"Connect over the internet\".");
        } else y = Uyari.baslik(this, sev) + " · " + (yerelVar ? ad : t("internetten izleniyor", "monitored over the internet"));
        if (y.equals(sonYazi)) return;
        sonYazi = y;
        try { ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(KALICI, kalici(y)); } catch (Exception ignored) { }
    }

    private void bildir(TakipMantigi.Uyari u) {
        if (u == null || is != Thread.currentThread()) return;
        String b = (u.sev == 0 ? t("Tehlike geçti · ", "Danger over · ") : "") + Uyari.baslik(this, u.sev) + " – " + u.ad;
        Uyari.goster(this, u.sev, b, Uyari.metin(this, u.sev));
    }

    // ---------------------------------------------------------------- bulut (Firebase)
    private String jeton = "";
    private long jetonBitis;

    /** Bulut kaydındaki cihazlara bakar. En az bir cihaz çevrim içiyse true. */
    private boolean bulutBak() {
        try {
            if (jeton.length() == 0 || SystemClock.elapsedRealtime() > jetonBitis) if (!jetonAl()) return false;
            HttpURLConnection c = (HttpURLConnection) new URL(prefs.getString("bulutDb", "") + "/cihazlar.json?auth=" + jeton).openConnection();
            try {
                c.setConnectTimeout(8000); c.setReadTimeout(8000); c.setUseCaches(false);
                int k = c.getResponseCode();
                if (k == 401) jeton = "";
                if (k != 200) return false;
                long sunucu = c.getDate() > 0 ? c.getDate() : System.currentTimeMillis();
                String j = MainActivity.oku(c.getInputStream());
                if (j.length() < 3 || "null".equals(j)) return false;
                JSONObject o = new JSONObject(j);
                boolean var = false;
                for (Iterator<String> it = o.keys(); it.hasNext(); ) {
                    String id = it.next();
                    JSONObject d = o.optJSONObject(id);
                    if (d == null) continue;
                    long yas = sunucu - d.optLong("son", 0);
                    if (yas <= TakipMantigi.BULUT_TAZE) var = true;
                    bildir(mantik.bulut(id, d.optString("ad", id), MainActivity.seviye(d.optString("durum")), yas, SystemClock.elapsedRealtime()));
                }
                return var;
            } finally { c.disconnect(); }
        } catch (Exception e) { return false; }
    }

    private boolean jetonAl() throws Exception {
        String rt = prefs.getString("bulutRt", "");
        HttpURLConnection c = (HttpURLConnection) new URL("https://securetoken.googleapis.com/v1/token?key="
                + URLEncoder.encode(prefs.getString("bulutKey", ""), "UTF-8")).openConnection();
        try {
            c.setConnectTimeout(8000); c.setReadTimeout(8000);
            c.setRequestMethod("POST"); c.setDoOutput(true);
            c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded");
            OutputStream os = c.getOutputStream();
            os.write(("grant_type=refresh_token&refresh_token=" + URLEncoder.encode(rt, "UTF-8")).getBytes("UTF-8"));
            os.close();
            if (c.getResponseCode() != 200) return false;
            JSONObject o = new JSONObject(MainActivity.oku(c.getInputStream()));
            jeton = o.optString("id_token");
            jetonBitis = SystemClock.elapsedRealtime() + Math.max(60, o.optLong("expires_in", 3600) - 300) * 1000;
            return jeton.length() > 20;
        } finally { c.disconnect(); }
    }

    // ---------------------------------------------------------------- kalıcı bildirim
    private String t(String tr, String en) { return Uyari.t(this, tr, en); }

    private Notification kalici(String yazi) {
        int bayrak = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
        PendingIntent ac = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP), bayrak);
        PendingIntent dur = PendingIntent.getService(this, 5, new Intent(this, IzlemeServisi.class).setAction(DURDUR), bayrak);
        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, KANAL_IZLEME) : new Notification.Builder(this);
        b.setSmallIcon(android.R.drawable.ic_menu_view)
         .setContentTitle(t("GM AirGuard arka planda izliyor", "GM AirGuard is monitoring"))
         .setContentText(yazi).setStyle(new Notification.BigTextStyle().bigText(yazi))
         .setContentIntent(ac).setOngoing(true).setShowWhen(false).setColor(Color.rgb(255, 90, 54))
         .addAction(new Notification.Action.Builder(0, t("Takibi durdur", "Stop monitoring"), dur).build());
        if (Build.VERSION.SDK_INT < 26) b.setPriority(Notification.PRIORITY_LOW);
        return b.build();
    }
}
