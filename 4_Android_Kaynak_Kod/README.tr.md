[🇬🇧 English](README.md) | **🇹🇷 Türkçe**

# Android uygulaması – kaynak kod

> Uygulamayı kullanmak için: [**0_Android_Indir**](../0_Android_Indir/README.tr.md)

| Yol | Açıklama |
|---|---|
| `src/.../MainActivity.java` | WebView tabanlı uygulama: ağ taraması, yerel panel, bulut paneli |
| `assets/baglan.html` | Başlangıç (cihaz seçme) ekranı |
| `res/` | Simge ve metinler |
| `AndroidManifest.xml` | İzinler: internet, ağ/Wi-Fi durumu, bildirim ve titreşim |
| `build.ps1` | Gradle'sız derleme: aapt2 → javac → d8 → zipalign → apksigner |

## Derleme

Gerekenler: JDK 17 ve Android SDK (build-tools 34, platform android-34). Betikte bunların yeri `C:\Users\<kullanıcı>\android-build` olarak geçer.

```powershell
.\build.ps1
```

Betik APK'yı `..\0_Android_Indir\HavaMonitor-Android.apk` olarak üretir.

İmza anahtarı (`keystore/`) gizlidir ve depoya eklenmez. Güncellemelerin eski sürümün üstüne kurulabilmesi için hep aynı anahtar kullanılmalıdır.
