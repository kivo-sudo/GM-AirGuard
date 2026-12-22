package com.kivo.havamonitor;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.os.Build;
import android.os.Vibrator;

/** Tehlike bildirimi ve metinleri: uygulama ekranı da arka plan servisi de bunu kullanır. */
class Uyari {
    static final String KANAL = "tehlike";

    static String t(Context c, String tr, String en) {
        return "en".equals(IzlemeServisi.ayar(c).getString("lang", "")) ? en : tr;
    }

    static String baslik(Context c, int sev) {
        switch (sev) {
            case 2: return t(c, "TEHLİKE: Gaz algılandı!", "DANGER: Gas detected!");
            case 1: return t(c, "DİKKAT: Hava kirleniyor", "CAUTION: Air is getting polluted");
            default: return t(c, "Hava temiz", "Air is clean");
        }
    }

    static String metin(Context c, int sev) {
        switch (sev) {
            case 2: return t(c, "Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187",
                             "Leave the room now and open the windows. Do not touch light switches or light a flame. Emergency: 112 · Gas emergency: 187");
            case 1: return t(c, "Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
                             "Gas or smoke level is rising. Ventilate the room and check the source.");
            default: return t(c, "Ortam güvenli.", "The room is safe.");
        }
    }

    static void kanalHazirla(Context c) {
        if (Build.VERSION.SDK_INT < 26) return;
        NotificationChannel k = new NotificationChannel(KANAL, t(c, "Tehlike uyarıları", "Danger alerts"), NotificationManager.IMPORTANCE_HIGH);
        k.setDescription(t(c, "Hava kirlendiğinde veya gaz algılandığında uyarır", "Alerts when the air gets polluted or gas is detected"));
        k.enableVibration(true);
        k.setVibrationPattern(new long[]{0, 400, 150, 400, 150, 400});
        k.enableLights(true);
        k.setLightColor(Color.RED);
        ((NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE)).createNotificationChannel(k);
    }

    /** Telefonun bildirim alanına tehlike uyarısı gönderir (seviye 0 = tehlike geçti). */
    static void goster(Context c, int sev, String baslik, String metin) {
        try {
            NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
            int bayrak = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
            Intent ac = new Intent(c, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
            PendingIntent pi = PendingIntent.getActivity(c, 0, ac, bayrak);
            Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(c, KANAL) : new Notification.Builder(c);
            b.setSmallIcon(sev > 0 ? android.R.drawable.ic_dialog_alert : android.R.drawable.ic_dialog_info)
             .setContentTitle(baslik).setContentText(metin)
             .setStyle(new Notification.BigTextStyle().bigText(metin))
             .setContentIntent(pi).setAutoCancel(true)
             .setColor(sev >= 2 ? Color.rgb(185, 28, 28) : (sev == 1 ? Color.rgb(180, 83, 9) : Color.rgb(255, 90, 54)));
            // Bildirim silinince TEHLİKE uyarısı yinelenmesin
            if (sev > 0 && IzlemeServisi.calisiyor)
                b.setDeleteIntent(PendingIntent.getService(c, 6, new Intent(c, IzlemeServisi.class).setAction(IzlemeServisi.GORULDU), bayrak));
            if (Build.VERSION.SDK_INT < 26) {
                b.setPriority(sev > 0 ? Notification.PRIORITY_MAX : Notification.PRIORITY_DEFAULT);
                if (sev > 0) b.setDefaults(Notification.DEFAULT_ALL);
            }
            if (sev >= 2) b.setCategory(Notification.CATEGORY_ALARM);
            nm.notify(1001, b.build());
            if (sev > 0) {
                Vibrator v = (Vibrator) c.getSystemService(Context.VIBRATOR_SERVICE);
                if (v != null && v.hasVibrator()) v.vibrate(sev >= 2 ? new long[]{0, 400, 150, 400, 150, 400} : new long[]{0, 250, 120, 250}, -1);
            }
        } catch (Exception ignored) { }
    }
}
