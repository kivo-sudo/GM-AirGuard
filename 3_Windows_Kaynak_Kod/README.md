**🇬🇧 English** | [🇹🇷 Türkçe](README.tr.md)

# Windows app – source code

> To use the app, go to [**0_Windows_Indir**](../0_Windows_Indir).

| File | Description |
|---|---|
| `HavaMonitor.cs` | The app (WinForms). It finds the device on the local network and opens the local or cloud dashboard. |
| `Kurulum.cs` | The setup wizard. It carries the app inside it, installs it, creates shortcuts and adds an uninstall entry. |
| `build.ps1` | Build script. |
| `icon.ico`, `github.png` | Icons. |

## Building

```powershell
.\build.ps1
```

The .NET Framework 4 compiler (`csc.exe`) ships with Windows, so nothing needs to be downloaded. The script produces:

- `cikti\HavaMonitor.exe`: the portable app.
- `..\0_Windows_Indir\HavaMonitor-Windows-Kurulum.exe`: the setup wizard.

## Setup wizard options

| Command | Effect |
|---|---|
| `HavaMonitor-Windows-Kurulum.exe /sessiz` | Installs without asking any questions. |
| `Kaldir.exe /kaldir` | Uninstalls. You can also uninstall from **Settings → Apps**. |
