[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

# <img src="../docs/logolar/linux-tux.svg" alt="Linux" height="42" align="center"> &nbsp;Linux için indir

### ⬇️ [HavaMonitor-Linux.tar.gz](https://github.com/kivo-sudo/HAVA-internet-control-system/raw/main/0_Linux_Indir/HavaMonitor-Linux.tar.gz)

## Kurulum (1 dakika, yönetici izni gerekmez)

```bash
tar xzf HavaMonitor-Linux.tar.gz
bash hava-monitor/kur.sh
```

Ardından uygulama menüsünden **Hava Monitörü**'nü açın ya da terminalde `hava-monitor` yazın.

Uygulama:
- yerel ağdaki cihazı bulur ve panelini açar;
- evden uzaktayken bulut panelini açar;
- **tehlikede uyarır.** Hava kirlendiğinde veya gaz algılandığında masaüstü bildirimi gönderir, yanıp sönen kırmızı/turuncu şerit gösterir ve sesli uyarı verir. Bildirimde ne yapılması gerektiği de yazar.

## Terminalden izleme (ekransız, ör. Raspberry Pi)

```bash
hava-monitor --izle 192.168.1.50
```

## Kaldırma

```bash
bash ~/.local/share/hava-monitor/kaldir.sh
```

| | |
|---|---|
| Gerekenler | Python 3 (Ubuntu, Debian, Fedora, Mint, Raspberry Pi OS'ta hazır gelir) |
| İsteğe bağlı | Masaüstü bildirimleri için `libnotify-bin` |
| Boyut | ~11 KB |

Kaynak kod: [`5_Linux_Kaynak_Kod`](../5_Linux_Kaynak_Kod/README.tr.md)
