[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

# Windows uygulaması – kaynak kod

> Uygulamayı kullanmak için: [**0_Windows_Indir**](../0_Windows_Indir/README.tr.md)

| Dosya | Açıklama |
|---|---|
| `HavaMonitor.cs` | Uygulama (WinForms). Cihazı yerel ağda bulur, yerel paneli veya bulut panelini açar. |
| `Kurulum.cs` | Kurulum sihirbazı. Uygulamayı içinde taşır; kurar, kısayol oluşturur, kaldırma kaydı ekler. |
| `build.ps1` | Derleme betiği. |
| `icon.ico`, `github.png` | Simgeler. |

## Derleme

```powershell
.\build.ps1
```

.NET Framework 4 derleyicisi (`csc.exe`) Windows'ta hazır gelir; ek bir indirme gerekmez. Betik şu dosyaları üretir:

- `cikti\HavaMonitor.exe`: taşınabilir uygulama.
- `..\0_Windows_Indir\HavaMonitor-Windows-Kurulum.exe`: kurulum sihirbazı.

## Kurulum sihirbazı parametreleri

| Komut | Etki |
|---|---|
| `HavaMonitor-Windows-Kurulum.exe /sessiz` | Soru sormadan kurar. |
| `Kaldir.exe /kaldir` | Kaldırır. Kaldırma, "Ayarlar → Uygulamalar"dan da yapılabilir. |
