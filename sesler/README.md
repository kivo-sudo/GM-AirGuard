# Buton sesleri

Üç uygulama (Android, Windows, Linux) dokunuş seslerini bu klasörden alır.
Bir dosya yoksa o ses çalınmaz, uygulama sessiz çalışır.

| Dosya | Ne zaman çalar | Epidemic Sound efekti | Kimlik (ID) |
|---|---|---|---|
| `tik.wav` | Her düğmeye dokunuş | **Eklendi.** Ekibin verdiği ElevenLabs sesi "Mobile button tap, quick and responsive" (sessizliği kırpıldı, mono, 0,18 sn) | — |
| `onay.wav` | Dil seçimi, ayar onayı | User Interface, Click, UI Buttons, Confirm, Menu (0,64 sn) | `998fe887-42ea-4d38-9fd2-f430d8475bb1` |
| `basari.wav` | Kod doğru, cihaz eşleşti | User Interface, Misc, Completions, Melodic, Success (1,2 sn) | `aaa20ea0-8cdc-4c8f-991b-c58a94c0d130` |
| `hata.wav` | Kod yanlış, cihaza ulaşılamadı | User Interface, Beep, Error, Fail, Tonal, Negative (0,45 sn) | `08ab470d-94e4-4d1b-bcbf-69749d71284f` |

Dosyalar **WAV** biçiminde olmalı: Windows'un yerleşik ses çalarının okuyabildiği tek biçim WAV.

## Eklemek

1. Epidemic Sound'dan yukarıdaki efektleri WAV olarak indirin. Ses efektlerini indirme izni olan bir abonelik gerekir.
2. Tablodaki adlarla bu klasöre koyun.
3. Uygulamaları yeniden derleyin:
   - Android: `4_Android_Kaynak_Kod\build.ps1`
   - Windows: `3_Windows_Kaynak_Kod\build.ps1`
   - Linux: `5_Linux_Kaynak_Kod\build.ps1`

Derleme betikleri sesleri buradan alıp uygulamanın içine koyar.
