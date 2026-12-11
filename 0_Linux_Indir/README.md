**🇬🇧 English** | [🇹🇷 Türkçe](README.tr.md)

# <img src="../docs/logolar/linux-tux.svg" alt="Linux" height="42" align="center"> &nbsp;Download for Linux

### ⌨️ Easiest: install with one command (x86_64 / ARM / Raspberry Pi)

```bash
curl -fsSL https://hava-monitor.web.app/kur.sh | sh
```

No `curl`? Use `wget -qO- https://hava-monitor.web.app/kur.sh | sh`. It does Option 2 below for you.

### ⬇️ Option 1 (Portable, x86_64): [HavaMonitor-Linux.AppImage](https://github.com/kivo-sudo/HAVA-internet-control-system/raw/main/0_Linux_Indir/HavaMonitor-Linux.AppImage)

```bash
chmod +x HavaMonitor-Linux.AppImage
./HavaMonitor-Linux.AppImage
```

You can also pass `--izle 192.168.1.50` or `--surum` directly to the AppImage.

### ⬇️ Option 2 (Menu installer, x86_64 / ARM / Raspberry Pi): [HavaMonitor-Linux.tar.gz](https://github.com/kivo-sudo/HAVA-internet-control-system/raw/main/0_Linux_Indir/HavaMonitor-Linux.tar.gz)

## Installation (1 minute, no admin rights needed)

```bash
tar xzf HavaMonitor-Linux.tar.gz
bash hava-monitor/kur.sh
```

Then open **GM AirGuard** from your applications menu, or type `hava-monitor` in a terminal.

The app:
- finds the device on your local network and opens its dashboard;
- opens the cloud dashboard when you are away from home;
- **warns you about danger.** When the air gets polluted or gas is detected, you get a desktop notification and a flashing red/orange banner with an alarm sound. The notification tells you what to do.

## Headless monitoring (e.g. Raspberry Pi)

```bash
hava-monitor --izle 192.168.1.50
```

## Uninstalling (`tar.gz` install)

```bash
bash ~/.local/share/hava-monitor/kaldir.sh
```

| | |
|---|---|
| Requires | Python 3 (preinstalled on Ubuntu, Debian, Fedora, Mint, Raspberry Pi OS) |
| Optional | `libnotify-bin` for desktop notifications |
| Size | AppImage: ~1.2 MB · tar.gz: ~163 KB |

> The app's interface is in Turkish.

Source code: [`5_Linux_Kaynak_Kod`](../5_Linux_Kaynak_Kod)
