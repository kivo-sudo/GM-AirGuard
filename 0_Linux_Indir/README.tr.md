[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

# <img src="../docs/logolar/linux-tux.svg" alt="Linux" height="42" align="center"> &nbsp;Linux için indir

### ⌨️ En kolayı: tek komutla kurun (x86_64 / ARM / Raspberry Pi)

```bash
curl -fsSL https://hava-monitor.web.app/kur.sh | sh
```

`curl` yoksa: `wget -qO- https://hava-monitor.web.app/kur.sh | sh`. Aşağıdaki Seçenek 2'nin aynısını sizin yerinize yapar.

### ⬇️ Seçenek 1 (Taşınabilir, x86_64): [HavaMonitor-Linux.AppImage](https://github.com/kivo-sudo/HAVA-internet-control-system/raw/main/0_Linux_Indir/HavaMonitor-Linux.AppImage)

```bash
chmod +x HavaMonitor-Linux.AppImage
./HavaMonitor-Linux.AppImage
```

İsterseniz `--izle 192.168.1.50` veya `--surum` seçeneklerini doğrudan AppImage'a verebilirsiniz.

### ⬇️ Seçenek 2 (Menü kurulumu, x86_64 / ARM / Raspberry Pi): [HavaMonitor-Linux.tar.gz](https://github.com/kivo-sudo/HAVA-internet-control-system/raw/main/0_Linux_Indir/HavaMonitor-Linux.tar.gz)

## Kurulum (1 dakika, yönetici izni gerekmez)

```bash
tar xzf HavaMonitor-Linux.tar.gz
bash hava-monitor/kur.sh
```

Ardından uygulama menüsünden **GM AirGuard**'ı açın ya da terminalde `hava-monitor` yazın.

Uygulama:
- yerel ağdaki cihazı bulur ve panelini açar;
- evden uzaktayken bulut panelini açar;
- **tehlikede uyarır.** Hava kirlendiğinde veya gaz algılandığında masaüstü bildirimi gönderir, yanıp sönen kırmızı/turuncu şerit gösterir ve sesli uyarı verir. Bildirimde ne yapılması gerektiği de yazar.

## Terminalden izleme (ekransız, ör. Raspberry Pi)

```bash
hava-monitor --izle 192.168.1.50
```

## Kaldırma (`tar.gz` kurulumu)

```bash
bash ~/.local/share/hava-monitor/kaldir.sh
```

| | |
|---|---|
| Gerekenler | Python 3 (Ubuntu, Debian, Fedora, Mint, Raspberry Pi OS'ta hazır gelir) |
| İsteğe bağlı | Masaüstü bildirimleri için `libnotify-bin` |
| Boyut | AppImage: ~1.2 MB · tar.gz: ~163 KB |

Kaynak kod: [`5_Linux_Kaynak_Kod`](../5_Linux_Kaynak_Kod/README.tr.md)
