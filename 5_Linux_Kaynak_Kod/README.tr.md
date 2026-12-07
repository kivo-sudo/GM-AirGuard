[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

# Linux uygulaması – kaynak kod

> Uygulamayı kullanmak için: [**0_Linux_Indir**](../0_Linux_Indir/README.tr.md)

| Dosya | Açıklama |
|---|---|
| `hava-monitor.py` | Uygulama. Yalnızca Python 3 standart kütüphanesini kullanır: ağ taraması, cihaz izleme, tehlike uyarısı ve yerel web arayüzü. |
| `kur.sh` / `kaldir.sh` | Kullanıcıya özel kurma ve kaldırma. Uygulama menüsüne kısayol, simge ve `hava-monitor` komutu ekler. |
| `hava-monitor.svg` | Uygulama simgesi. |
| `BENIOKU.txt` | Paketin içindeki kısa anlatım. |
| `build.ps1` | Windows'ta `..\0_Linux_Indir\HavaMonitor-Linux.tar.gz` paketini üretir; satır sonlarını LF'ye çevirir. |
| `build-appimage.sh` | Linux'ta hem `..\0_Linux_Indir\HavaMonitor-Linux.tar.gz` paketini hem `..\0_Linux_Indir\HavaMonitor-Linux.AppImage` dosyasını üretir. |

## Nasıl çalışır

`hava-monitor`, `127.0.0.1` üzerinde (rastgele bir port) küçük bir web arayüzü sunar. Bu arayüzü Chromium, Chrome, Brave, Edge veya Vivaldi'de uygulama penceresi olarak, bunlar yoksa varsayılan tarayıcıda açar.

- Arayüz yalnızca bu bilgisayardan gelen komutları kabul eder; başka sitelerden gelen istekleri reddeder.
- Seçilen cihaz 4 saniyede bir kontrol edilir.
- Tehlike seviyesi değişince uygulama masaüstü bildirimi (`notify-send`) gönderir, ses çalar ve şerit gösterir. Tarayıcı penceresi kapalı olsa bile bildirimler gelir.
