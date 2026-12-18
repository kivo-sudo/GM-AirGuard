// Bulut paneline özel İngilizce çeviriler. i18n-olustur.ps1, cihazın çeviri betiğini
// (1_ESP32_Firmware/HavaMonitor/dil_eslesme.h -> I18N_JS) alıp bu satırları onun
// sözlüğüne (M bölümü) ve kurallarına (R bölümü) ekler; sonuç public/i18n.js olur.
// Satırların sonundaki virgül gerekli.
//@M
'Bulut':'Cloud','Bulut paneli':'Cloud dashboard','bağlanıyor':'connecting','bağlı':'connected','‹ Cihazlar':'‹ Devices','Çıkış':'Sign out','Yükleniyor…':'Loading…',
'Giriş yap':'Sign in','Kurulumda belirlediğiniz e-posta ve şifre ile girin.':'Sign in with the e-mail and password you set during setup.',
'E-posta':'E-mail','Şifre':'Password','Şifreyi göster':'Show password','Göster':'Show','Gizle':'Hide','Giriş':'Sign in',
'Uygulamayı indir (Android / Windows / Linux)':'Download the app (Android / Windows / Linux)','Cihazlarım':'My devices','Henüz cihaz görünmüyor':'No devices yet',
'Cihazın yerel panelinde':"On the device's local dashboard, open",'Hızlı İşlemler → Bulut bağlantısı':'Quick actions → Cloud connection','sayfasını açıp':'and enter the details from',
'dosyasındaki bilgileri girin. Cihaz birkaç saniye içinde burada belirir.':'. The device appears here within a few seconds.',
'Cihaza bağlanılıyor…':'Connecting to the device…','Cihaz paneli':'Device dashboard',
'E-posta veya şifre yanlış.':'Wrong e-mail or password.','E-posta adresi geçersiz.':'Invalid e-mail address.',
'Çok fazla deneme yapıldı. Biraz bekleyip tekrar deneyin.':'Too many attempts. Wait a little and try again.','İnternet bağlantısı yok.':'No internet connection.',
'Bu hesabın erişim izni yok':'This account has no access','hesabı cihazları görmeye yetkili değil. Hesap sahibi bilgisayarındaki':'is not allowed to see the devices. The account owner should add this account with',
'ile bu hesabı eklemeli ya da kurulumda belirlenen hesapla giriş yapın.':'on their computer, or you can sign in with the account set during setup.',
'Cihaz listesi okunamadı':'Could not read the device list','Çevrim dışı':'Offline','Tehlike':'Danger','Son görülme':'Last seen',
'cihaz yanıt vermiyor':'device not responding','Cihaz yanıt vermedi':'The device did not respond','cihaz yanıt vermedi.':'the device did not respond.','cihaz seçili değil':'no device selected',
'Kaydedildi. Cihaz yeniden başlıyor; ısınma ve kalibrasyon yaklaşık 1 dakika sürer. Panel hazır olunca kendiliğinden yenilenecek.':'Saved. The device is restarting; warm-up and calibration take about 1 minute. The dashboard will refresh by itself when ready.',
'Tekrar dene':'Try again','Cihaza ulaşılamadı':'Could not reach the device','Kaydedilemedi':'Could not save',
'Ortam güvenli.':'The room is safe.','DİKKAT: Hava kirleniyor':'WARNING: The air is getting dirty',
'Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.':'Gas or smoke level is rising. Ventilate the room and check the source.',
'TEHLİKE: Gaz algılandı!':'DANGER: Gas detected!',
'Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil':'Leave the room now and open the windows. Do not touch electrical switches or light a flame. Emergency',
'Doğalgaz arıza':'Natural gas emergency','Gördüm':'Got it','Tehlike geçti':'Danger is over','🚨 TEHLİKE':'🚨 DANGER','⚠️ DİKKAT':'⚠️ WARNING',
'Bu işlem güvenlik nedeniyle yalnızca cihazla aynı Wi-Fi ağındayken yapılabilir (yerel panelden).':'For security, this can only be done on the same Wi-Fi network as the device (from the local dashboard).',
'yalnızca yerel':'local only',
'WiFi ağını değiştiriyorsunuz. Yeni ağ bilgileri yanlışsa cihaz internete bağlanamaz ve bulut panelinden erişilemez. Devam edilsin mi?':'You are changing the Wi-Fi network. If the new details are wrong, the device cannot reach the internet and the cloud dashboard cannot reach it. Continue?',
//@R
[/^(\d+) cihaz$/,'$1 devices'],[/^(\d+) dk önce$/,'$1 min ago'],[/^(\d+) saat önce$/,'$1 h ago'],[/^(\d+) gün önce$/,'$1 d ago'],[/^([\d.]+) sn$/,'$1 s'],
[/^Giriş yapılamadı \((.+)\)$/,'Sign-in failed ($1)'],[/^Cihaz ayarları okunamadı \((.+)\)$/,'Could not read device settings ($1)'],
[/^Cihaz şu an çevrim dışı görünüyor \(son görülme: (.+)\)\. Yine de bağlanmaya çalışılıyor…$/,function(a,b){return 'The device looks offline (last seen: '+tr1(b)+'). Trying to connect anyway…';}],
[/^(🚨 TEHLİKE|⚠️ DİKKAT) – (.*)$/,function(a,b,c){return M[b]+' – '+c;}],
