**🇬🇧 English** | [🇹🇷 Türkçe](README.tr.md)

# Android app – source code

> To use the app, go to [**0_Android_Indir**](../0_Android_Indir).

| Path | Description |
|---|---|
| `src/.../MainActivity.java` | WebView-based app: network scan, local dashboard, cloud dashboard |
| `assets/baglan.html` | Start screen (device picker) |
| `res/` | Icons and strings |
| `AndroidManifest.xml` | Permissions: internet, network/Wi-Fi state, notifications and vibration |
| `build.ps1` | Build without Gradle: aapt2 → javac → d8 → zipalign → apksigner |

## Building

You need JDK 17 and the Android SDK (build-tools 34, platform android-34). The script expects them in `C:\Users\<user>\android-build`.

```powershell
.\build.ps1
```

The script writes the APK to `..\0_Android_Indir\HavaMonitor-Android.apk`.

The signing key (`keystore/`) is private and is not in the repository. Always sign with the same key, otherwise updates cannot be installed over the previous version.
