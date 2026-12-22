package com.kivo.havamonitor;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Arka plan takibinin karar kısmı: hangi durumda uyarı verileceğine bakar.
 * Android'e bağlı değildir, bilgisayarda da sınanabilir.
 */
class TakipMantigi {
    static final String YEREL = "yerel";
    static final long YEREL_TAZE = 20000;      // yerelden bu kadar yeni bilgi varsa buluta bakılmaz
    static final long BULUT_TAZE = 90000;      // daha eski bulut kaydı = cihaz çevrim dışı
    static final long TEKRAR = 60000;          // TEHLİKE görülene kadar bu aralıkla yinelenir
    static final long PANEL_TAZE = 60000;      // panelin az önce verdiği uyarı yinelenmez

    static class Uyari {
        final int sev; final String ad; final String kimlik;
        Uyari(int sev, String ad, String kimlik) { this.sev = sev; this.ad = ad; this.kimlik = kimlik; }
    }

    private static class Kayit { int sev; String ad = ""; long sonUyari; boolean goruldu; }

    private final Map<String, Kayit> kayitlar = new HashMap<>();
    private final List<Object[]> panelUyarilari = new ArrayList<>();
    private long yerelZaman = -YEREL_TAZE * 2;

    synchronized Uyari yerel(String ad, int sev, long t) {
        yerelZaman = t;
        Kayit onceki = kayitlar.get(YEREL);
        if (onceki != null && !onceki.ad.equals(ad)) kayitlar.remove(YEREL);
        // Aynı cihaz az önce buluttan izleniyorduysa aynı uyarıyı baştan verme
        if (kayitlar.get(YEREL) == null)
            for (Map.Entry<String, Kayit> e : kayitlar.entrySet())
                if (e.getValue().ad.equals(ad)) { kayitlar.put(YEREL, e.getValue()); break; }
        return karar(YEREL, ad, sev, t);
    }

    /** yasMs: bulut kaydının yaşı (sunucu saatine göre). */
    synchronized Uyari bulut(String id, String ad, int sev, long yasMs, long t) {
        if (yasMs > BULUT_TAZE) return null;                 // çevrim dışı: "tehlike geçti" deme
        Kayit y = kayitlar.get(YEREL);
        if (y != null && y.ad.equals(ad)) {
            if (t - yerelZaman <= YEREL_TAZE) return null;   // aynı cihaz zaten yerelden izleniyor
            kayitlar.put(id, y);                             // iki yol aynı kaydı paylaşır
        }
        return karar(id, ad, sev, t);
    }

    private Uyari karar(String id, String ad, int sev, long t) {
        Kayit k = kayitlar.get(id);
        if (k == null) { k = new Kayit(); kayitlar.put(id, k); }
        int eski = k.sev;
        k.sev = sev; k.ad = ad;
        if (sev > eski) {
            k.goruldu = false; k.sonUyari = t;
            return panelVerdi(sev, ad, t) ? null : new Uyari(sev, ad, id);
        }
        if (sev == 0 && eski > 0) return panelVerdi(0, ad, t) ? null : new Uyari(0, ad, id);
        if (sev >= 2 && !k.goruldu && t - k.sonUyari >= TEKRAR) { k.sonUyari = t; return new Uyari(sev, ad, id); }
        return null;
    }

    private boolean panelVerdi(int sev, String ad, long t) {
        for (Object[] p : panelUyarilari)
            if ((Integer) p[0] == sev && ((String) p[1]).endsWith("– " + ad) && t - (Long) p[2] <= PANEL_TAZE) return true;
        return false;
    }

    /** Açık bulut paneli uyarıyı kendisi verdi. */
    synchronized void panelUyardi(int sev, String baslik, long t) {
        panelUyarilari.add(new Object[]{sev, baslik, t});
        if (panelUyarilari.size() > 20) panelUyarilari.remove(0);
    }

    /** Kullanıcı uyarıyı gördü: TEHLİKE bildirimi artık yinelenmez. */
    synchronized void goruldu() { for (Kayit k : kayitlar.values()) k.goruldu = true; }

    synchronized int enYuksek() { int m = 0; for (Kayit k : kayitlar.values()) m = Math.max(m, k.sev); return m; }

    synchronized void yereliUnut() { kayitlar.remove(YEREL); }
}
