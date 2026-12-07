**🇬🇧 English** | [🇹🇷 Türkçe](README.tr.md)

# Linux app – source code

> To use the app, go to [**0_Linux_Indir**](../0_Linux_Indir).

| File | Description |
|---|---|
| `hava-monitor.py` | The app. It uses only the Python 3 standard library: network scan, device monitoring, danger alerts and a local web UI. |
| `kur.sh` / `kaldir.sh` | Per-user install and uninstall. They add an applications-menu entry, an icon and the `hava-monitor` command. |
| `hava-monitor.svg` | App icon. |
| `BENIOKU.txt` | Short instructions shipped in the package. |
| `build.ps1` | Builds `..\0_Linux_Indir\HavaMonitor-Linux.tar.gz` on Windows, converting line endings to LF. |
| `build-appimage.sh` | Builds both `..\0_Linux_Indir\HavaMonitor-Linux.tar.gz` and `..\0_Linux_Indir\HavaMonitor-Linux.AppImage` on Linux. |

## How it works

`hava-monitor` serves a small web UI on `127.0.0.1` (random port) and opens it as an app window in Chromium, Chrome, Brave, Edge or Vivaldi, or in your default browser.

- The UI accepts commands only from the local machine. Requests from other sites are rejected.
- The selected device is polled every 4 seconds.
- When its danger level changes, the app sends a desktop notification (`notify-send`), plays a sound and shows a banner, even if the browser window is closed.
