// Dil desteği (Türkçe / İngilizce) ve iki aşamalı doğrulama sayfası.
// webpages.h ile aynı nedenle başlık dosyasında: Arduino önişlemcisi .ino içindeki
// uzun ham dizgileri bozuyor.
//
// I18N_JS (/i18n.js): panel sayfaları Türkçe yazılı kalır; dil İngilizce seçiliyse bu
// betik ekrandaki metinleri, sonradan JS ile değişenler dahil (MutationObserver),
// canvas grafik yazılarını ve onay pencerelerini sözlükle çevirir.
// Dil sırası: adres çubuğundaki ?lang=en|tr  >  bu tarayıcıda saklanan seçim  >  tr.
// Uygulamalar paneli ?lang=... ile açar; panelde "Görünüm" kartına dil seçici eklenir.
#pragma once

static const char I18N_JS[] = R"JS((function(){
var W=window,D=document,K='gm-lang',l=null;
try{l=new URLSearchParams(location.search).get('lang');}catch(e){}
try{if(l==='en'||l==='tr')localStorage.setItem(K,l);else l=localStorage.getItem(K);}catch(e){}
if(l!=='en'&&l!=='tr')l='tr';
try{var th=new URLSearchParams(location.search).get('theme');if(th==='dark'||th==='light'||th==='auto')localStorage.setItem('gm-theme',th);}catch(e){}
W.GM_LANG=l;D.documentElement.lang=l;D.documentElement.setAttribute('translate','no');D.documentElement.classList.add('notranslate');
W.gmSetLang=function(x){try{localStorage.setItem(K,x);}catch(e){}var u=new URL(location.href);u.searchParams.set('lang',x);location.replace(u.toString());};
function picker(){var c=D.getElementById('card-view');if(!c||D.getElementById('gmLangSeg'))return;
var lb=D.createElement('label');lb.textContent=l==='en'?'Language':'Dil';var sg=D.createElement('div');sg.className='seg';sg.id='gmLangSeg';
[['tr','Türkçe'],['en','English']].forEach(function(p){var b=D.createElement('button');b.type='button';b.setAttribute('data-gm-raw','1');b.textContent=p[1];if(p[0]===l)b.className='on';b.onclick=function(){if(p[0]!==l)W.gmSetLang(p[0]);};sg.appendChild(b);});
var ref=c.querySelector('.mut');if(ref&&ref.nextSibling){c.insertBefore(sg,ref.nextSibling);c.insertBefore(lb,sg);}else{c.appendChild(lb);c.appendChild(sg);}}
if(D.readyState==='loading')D.addEventListener('DOMContentLoaded',picker);else picker();
if(l!=='en')return;
var M={
'Karanlık':'Dark','Aydınlık':'Light','Karanlık mod':'Dark mode','Aydınlık mod':'Light mode',
'Hava Monitörü':'Air Monitor','canlı':'live','Özet':'Summary','Grafikler':'Charts','Ekran':'Display','Ayarlar':'Settings','Sessiz':'Muted','Sesli':'Sound on','Açık':'Light','Koyu':'Dark','Tema':'Theme','Sesli uyarı':'Sound alarm','Tema değiştir':'Toggle theme','Mobil menü':'Mobile menu',
'Tehlike Endeksi':'Danger Index','ölçülüyor':'measuring','Hava temiz':'Air is clean','Gaz, sıcaklık, nem ve ışık bileşik skoru.':'Combined score of gas, temperature, humidity and light.',
'Hava':'Air','Sıcaklık':'Temperature','Nem':'Humidity','Ortam Işığı':'Ambient light','Canlı Eğilim':'Live trend','Grafikler & Geçmiş':'Charts & History','Dokunun veya gezdirin':'Tap or hover',
'Min':'Min','Ort':'Avg','Maks':'Max','Son':'Last','Sıcaklık & Konfor':'Temperature & Comfort','Çiy noktası':'Dew point','Hava kalitesi':'Air quality','Hızlı İşlemler':'Quick actions',
'Havayı yeniden öğren':'Re-learn clean air','Yeniden başlat':'Restart','Kurulum sihirbazı':'Setup wizard','Bulut bağlantısı':'Cloud connection','Sistem Durumu':'System status',
'Genel durum':'Overall status','Sinyal':'Signal','Adres':'Address','Açık kalma':'Uptime','Sürüm':'Version','Teknik detaylar & eşikler':'Technical details & thresholds',
'Ham hava değeri':'Raw air value','Gaz eşiği (dijital)':'Gas threshold (digital)','Öğrenilen temiz hava':'Learned clean air','Uyarı / alarm seviyesi':'Warning / alarm level','Ham IR / ışık':'Raw IR / light',
'IR uyarı / alarm':'IR warning / alarm','Işık uyarı / alarm':'Light warning / alarm','Kızılötesi kırpışma':'Infrared flicker','Hava değişim hızı':'Air change rate','Işık kandırması':'Light spoofing',
'Sıcaklık sensörü':'Temperature sensor','Cihaz adresi (mDNS)':'Device address (mDNS)','Boş bellek':'Free memory','Tehlike skoru':'Danger score','Baz / eşikler':'Baseline / thresholds',
'TFT Ekran Düzenleyici':'TFT display editor','Mavi Arka Işık':'Blue backlight','Yeşil Arka Işık':'Green backlight','Klasik':'Classic','Kompakt':'Compact','Özel':'Custom',
'Özel Mod (4 Satır) Önizleme':'Custom mode (4 rows) preview','yükleniyor...':'loading...','Ekranı Kaydet':'Save display','Cihazdan Çek':'Load from device','denetleniyor':'checking','Yüklü sürüm':'Installed version',
'En güncel':'Latest','Durum':'Status','Son denetim':'Last check','Kaynak':'Source','BLE adı':'BLE name','Şimdi denetle':'Check now','.bin yükle':'Upload .bin','OTA portalı':'OTA portal',
'Otomatik sürüm denetimi 6 saatte bir yapılır.':'Automatic version check runs every 6 hours.','Entegrasyonlar':'Integrations',
'Home Assistant / MQTT / Zigbee henüz bağlanmıyor. Bilgiler saklanır.':'Home Assistant / MQTT / Zigbee are not connected yet. Settings are stored.',
'kapalı (WIP)':'off (WIP)','yakında':'coming soon','ESP32-C6/H2 gerekir':'Requires ESP32-C6/H2','Görünüm & Menü':'Appearance & Menu','Tema ve vurgu rengi bu tarayıcıda saklanır.':'Theme and accent colour are saved in this browser.',
'Otomatik':'Auto','Vurgu rengi':'Accent colour','Ana menü düzeni (sırala / gizle)':'Main menu layout (reorder / hide)','Düzeni sıfırla':'Reset layout','Kaydetmek yeniden başlatır':'Saving restarts the device',
'Cihaz':'Device','Cihaz adı':'Device name','Isınma süresi (sn)':'Warm-up time (s)','Ekran tipi':'Display type','Klasik menü':'Classic menu','Kompakt bilgi':'Compact info','Özel (düzenleyici)':'Custom (editor)','Sesli uyarı açık':'Sound alarm on',
'Ağ':'Network','WiFi ağı (önce tara, listeden seç)':'Wi-Fi network (scan first, pick from list)','-- önce Tara --':'-- Scan first --','Tara':'Scan','WiFi adı (elle, boş = kendi ağında çalış)':'Wi-Fi name (manual, empty = run on its own network)',
'WiFi şifresi':'Wi-Fi password','(boş = kayıtlı kalsın)':'(empty = keep saved)','Kaydedince cihaz yeniden başlar; yeni IP TFT ekranda görünür.':'Saving restarts the device; the new IP appears on the TFT screen.',
'Hassasiyet':'Sensitivity','Hava uyarı':'Air warning','Hava alarm':'Air alarm','IR uyarı':'IR warning','Işık uyarı':'Light warning','Işık alarm':'Light alarm',
'Küçük değer = daha hassas (baz üstüne eklenir).':'Smaller value = more sensitive (added on top of the baseline).','Sürüm adresi':'Version URL','Varsayılan':'Default','Kapatmak için':'To disable, type','yazın.':'.',
'OTA adı':'OTA name','Entegrasyon (WIP)':'Integration (WIP)','MQTT kullanıcı':'MQTT user','Kaydet & Yeniden Başlat':'Save & Restart','Fabrika ayarları':'Factory reset','Açılışta temiz hava yeniden öğrenilir.':'Clean air is re-learned at startup.',
'Panel':'Dashboard','Grafik':'Charts','Onay':'Confirm','Vazgeç':'Cancel','Onayla':'Confirm','Otomatik tema':'Auto theme','Açık tema':'Light theme','Koyu tema':'Dark theme',
'İklim':'Climate','İşlemler':'Actions','Entegrasyon':'Integration','Görünüm':'Appearance','Menü düzeni sıfırlandı':'Menu layout reset','Kızılötesi':'Infrared','Işık':'Light','Tehlike':'Danger','Hepsi':'All','Isı':'Temp',
'Gaz algılandı!':'Gas detected!','Kirleniyor':'Getting polluted','Çok parlak':'Very bright','Aydınlık':'Bright','Loş':'Dim','Karanlık':'Dark','Serin':'Cool','Sıcak':'Warm','Rahat':'Comfortable','Kuru':'Dry','Nemli':'Humid',
'sabit':'steady','hızla yükseliyor':'rising fast','yükseliyor':'rising','düşüyor':'falling','→ sabit':'→ steady','↗ yükseliyor':'↗ rising','↘ düşüyor':'↘ falling',
'WiFi bağlantısı':'Wi-Fi connection','Yedek erişim':'Fallback access','Kurulum':'Setup','Dikkat':'Caution','Temiz':'Clean','Hava eğilimi':'Air trend','Evet - ışık donduruldu':'Yes - light frozen','hayır':'no',
'Çalışıyor':'Working','Sorunlu':'Faulty','AÇIK':'ON','KAPALI':'OFF','Tehlike durumunda ses çalar.':'Sounds in case of danger.','Ses kapalı.':'Sound is off.',
'Otomatik denetim kapalı':'Automatic check is off','Yeni sürüm mevcut':'New version available','Güncel':'Up to date','henüz denetlenmedi':'not checked yet','WiFi bağlantısı yok':'No Wi-Fi connection','Adres geçersiz':'Invalid URL',
'Yeni sürüm':'New version','Sürüm okunamadı':'Could not read version','Bağlantı hatası':'Connection error','henüz':'not yet','Gaz sensöründe sorun var.':'There is a problem with the gas sensor.','Gaz sensöründe sorun var':'Gas sensor problem',
'Sıcaklık sensörü okunamıyor - bağlantıyı kontrol edin.':'Temperature sensor cannot be read - check the wiring.','Şimdi güncelle':'Update now','YENİ SÜRÜM':'NEW VERSION','GÜNCEL':'UP TO DATE','DENETLENEMEDİ':'CHECK FAILED',
'TEMIZ':'CLEAN','UYARI':'WARNING','veri birikiyor...':'collecting data...','şimdi':'now','uyarı':'warning','dikkat':'caution','tehlike':'danger','hava':'air','sıcaklık':'temperature','nem':'humidity','Canlı':'Live','0.5sn örnekleme':'0.5 s sampling',
'Kaydedildi.':'Saved.','Ekran kaydedildi':'Display saved','Ekran kaydedilemedi':'Display could not be saved','+ Tehlike satırı':'+ Danger row','taranıyor...':'scanning...','(bulunamadı - elle yazın)':'(none found - type it in)',
'Ağ bulunamadı':'No network found','tarama başarısız':'scan failed','Tarama başarısız':'Scan failed','Sesli uyarı kapatıldı':'Sound alarm turned off','Sesli uyarı açıldı':'Sound alarm turned on','Buzzer değişmedi':'Buzzer unchanged',
'Havayı Yeniden Öğren':'Re-learn Air','Bulunduğunuz ortam temiz hava baz seviyesi olarak kaydedilecek. Devam edilsin mi?':'The current environment will be saved as the clean-air baseline. Continue?','Kalibre Et':'Calibrate',
'Yeniden öğrenme başladı':'Re-learning started','Başlatılamadı':'Could not start','Cihazı Yeniden Başlat':'Restart Device','Cihaz yeniden başlatılacak; bağlantı yaklaşık 15-60 saniye kesilebilir.':'The device will restart; the connection may drop for about 15-60 seconds.',
'Yeniden Başlat':'Restart','Yeniden başlatılıyor...':'Restarting...','Fabrika Ayarlarına Dön':'Factory Reset','Wi-Fi bilgileri ve tüm ayarlar silinip cihaz kurulum moduna dönecek. Bu işlem geri alınamaz.':'Wi-Fi details and all settings will be erased and the device returns to setup mode. This cannot be undone.',
'Sıfırla':'Reset','Sürüm denetleniyor...':'Checking version...','Denetim başarısız':'Check failed',
'İlk kurulum sihirbazı':'First-time setup wizard','adım':'step','CiftPulsar destekli':'Powered by CiftPulsar','Cihazını hazırlayalım':"Let's set up your device",'Sensörler':'Sensors','OTA & Bağlantılar':'OTA & Connections',
'Cihaz hangi ağa bağlansın?':'Which network should the device join?',"Ağ seçip Devam'a basın - cihaz yeniden başlamaz, kuruluma devam edersiniz.":"Pick a network and press Continue - the device won't restart, you keep setting up.",
'Bulunan ağlar':'Networks found',"-- Tara'ya basın --":'-- Press Scan --','WiFi adı':'Wi-Fi name','örn. EvWiFi':'e.g. HomeWiFi','wifi şifresi':'wifi password','Bağlantıyı dene (yeniden başlatmaz)':'Test connection (no restart)','Kaydet & Devam →':'Save & Continue →',
'Ortamı tanıyalım':"Let's get to know the room",'Cihaz şu an canlı ölçüyor. Temiz havada bekleyin; bu değerler açılışta baz alınır.':'The device is measuring live. Wait in clean air; these values become the baseline at startup.',
'Test: ışık sensörüne fener tutunca ışık artar ama kızılötesi sabitse cihaz bunu kandırma sayar.':'Test: a torch on the light sensor raises light, but if infrared stays flat the device treats it as spoofing.',
'← Geri':'← Back','Ne zaman uyarsın?':'When should it warn?','Seviyeler her açılışta öğrenilen temiz değerin üstüne eklenir.':'Levels are added on top of the clean value learned at each startup.',
'Hava kirliliği uyarı / alarm':'Air pollution warning / alarm','Kızılötesi uyarı / alarm':'Infrared warning / alarm','Ekranda ne görünsün?':'What should the display show?',
'Klasik: sıcaklık / hava / nem satırları':'Classic: temperature / air / humidity rows','Kompakt: tek satır özet':'Compact: one-line summary','Özel: kendi düzenin':'Custom: your own layout',
'Isınma süresi sn (0-120)':'Warm-up time s (0-120)','İlk açılışta 60-120 sn önerilir.':'60-120 s is recommended on first boot.','Güncelleme ve entegrasyon':'Updates and integration','CiftPulsar OTA hazır.':'CiftPulsar OTA is ready.',
'WiFi veya BLE ile kablosuz güncelleme yapabilirsiniz. Portal':'You can update wirelessly over Wi-Fi or BLE. Portal','Sürüm adresi (varsayılan: mth.tc/havaguncel)':'Version URL (default: mth.tc/havaguncel)',
'Boş = varsayılan. Kapatmak için':'Empty = default. To disable, type','YAPIM AŞAMASINDA: MQTT / Home Assistant bilgileri kaydedilir ama bağlanmaz.':'WORK IN PROGRESS: MQTT / Home Assistant details are saved but not connected.',
'Home Assistant discovery (yakında)':'Home Assistant discovery (coming soon)','Her şey hazır mı?':'Is everything ready?',
'SADECE bu düğme cihazı yeniden başlatır: cihaz ısınır, havayı öğrenir ve TFT ekranda yeni adresi gösterir.':'ONLY this button restarts the device: it warms up, learns the air and shows the new address on the TFT screen.',
'Bitir & Yeniden Başlat':'Finish & Restart','kurulum sihirbazı':'setup wizard','Alarm değeri uyarıdan büyük olmalı.':'The alarm value must be greater than the warning value.','(kendi ağı)':'(own network)',
'Deneniyor... (12 sn sürebilir)':'Testing... (may take 12 s)','Bağlanılamadı - adı/şifreyi kontrol edin. Kuruluma yine de devam edebilirsiniz.':'Could not connect - check the name/password. You can still continue the setup.','Test yapılamadı.':'Test failed.',
'Firmware Güncelleme':'Firmware update','Panele dön':'Back to dashboard','Kablosuz Firmware Güncelleme':'Wireless firmware update','Dikkatli kullanın':'Use with care',
'WiFi (HTTP) veya BLE ile güncelleyin. Yükleme sırasında cihazın gücünü kesmeyin.':'Update over Wi-Fi (HTTP) or BLE. Do not cut the power during the upload.','OTA Portalını Aç':'Open OTA portal',
'Portalda':'In the portal, enter this IP on the',"sekmesine bu IP'yi girin veya":'tab, or pick the device on the','sekmesinden cihazı seçin.':'tab.','.bin dosyası seçin':'Choose a .bin file','veya sürükleyip bırakın':'or drag and drop',
'Güncellemeyi Başlat':'Start update','Hazır.':'Ready.','Önce .bin dosyası seçin.':'Choose a .bin file first.','Firmware güncellensin mi? Cihaz yeniden başlayacak.':'Update the firmware? The device will restart.',
'Yükleniyor...':'Uploading...','Yükleniyor…':'Uploading…','Tamamlandı! Cihaz yeniden başlıyor…':'Done! The device is restarting…','Ağ hatası. Kabloyu/gücü kontrol edin.':'Network error. Check the cable/power.',
'Cihaz geri geldi! Panele yönlendiriliyor...':'Device is back! Redirecting to the dashboard...','Cihaz yanıt vermiyor. TFT ekrandaki adresi kontrol edin.':'Device is not responding. Check the address on the TFT screen.',
'Yeniden başlatılıyor':'Restarting','Kaydedildi. Cihaz yeniden başlatılıyor…':'Saved. The device is restarting…','Cihaz kalibre oluyor, sonra TFT ekranda yeni adres görünecek. Lütfen bekleyin.':'The device is calibrating; the new address will then appear on the TFT screen. Please wait.',
'Cihaz geri geldi!':'Device is back!','Panele git':'Go to dashboard','Cihaz yeni WiFi ağına geçti. Cihaz ekranındaki IP adresini tarayıcınıza yazın.':'The device moved to the new Wi-Fi network. Type the IP shown on the device screen into your browser.',
'Fabrika ayarları geri yükleniyor…':'Restoring factory settings…','Kurulum moduna dönülüyor. Kısa süre sonra GasMon-Setup ağına bağlanabilirsiniz.':'Returning to setup mode. You can join the GasMon-Setup network shortly.',
'Cihazın internetten izlenebilmesi için Firebase bilgileri. Bu bilgiler kurulum betiğinin oluşturduğu':'Firebase details so the device can be monitored over the internet. They are written in the',
'dosyasında yazar.':'file created by the setup script.','Kaydedildi. Bağlantı birkaç saniye içinde kurulur.':'Saved. The connection will be made in a few seconds.','Son başarılı iletişim':'Last successful contact','Cihaz kimliği':'Device ID',
'Bulut bağlantısı açık':'Cloud connection on','API anahtarı (apiKey)':'API key (apiKey)','Veritabanı adresi (databaseURL)':'Database URL (databaseURL)','Cihaz e-postası':'Device e-mail','Cihaz şifresi':'Device password',
'(kayıtlı - değiştirmek için yazın)':'(saved - type to change)','Kaydet':'Save','ayarlar eksik':'settings missing','kapalı':'off','WiFi bekleniyor':'waiting for Wi-Fi','bağlanıyor...':'connecting...','bağlı':'connected',
'e-posta veya şifre yanlış':'wrong e-mail or password','API anahtarı geçersiz':'invalid API key','internete çıkılamadı':'no internet access','giriş yanıtı okunamadı':'could not read the login response',
'Cihaz eşleştirme':'Device pairing','İki aşamalı doğrulama':'Two-step verification','Cihazın ekranında görünen 6 haneli kodu girin.':'Enter the 6-digit code shown on the device screen.','Doğrula':'Verify','Yeni kod iste':'Request a new code',
'Kod cihaz ekranında gösteriliyor.':'The code is shown on the device screen.','Kod isteniyor…':'Requesting a code…','Doğrulanıyor…':'Verifying…','Eşleşti! Panel açılıyor…':'Paired! Opening the dashboard…',
'Kodun süresi doldu. Yeni kod isteyin.':'The code has expired. Request a new one.','Cihaza ulaşılamadı.':'Could not reach the device.','Kod 6 haneli olmalı.':'The code must be 6 digits.',
'Bu cihaz yalnız eşleşmiş uygulama ve tarayıcılarla açılır. Kod 2 dakika geçerlidir.':'This device only opens with paired apps and browsers. The code is valid for 2 minutes.'
};
var R=[
[/^(\d+)sn önce$/,'$1s ago'],[/^(\d+)dk önce$/,'$1 min ago'],[/^(\d+)sa önce$/,'$1 h ago'],[/^(\d+)g önce$/,'$1 d ago'],[/^(\d+) sn önce$/,'$1 s ago'],
[/^-(\d+)sn önce$/,'-$1s ago'],[/^-(\d+)dk önce$/,'-$1 min ago'],[/^-(\d+)sa önce$/,'-$1 h ago'],[/^-(\d+)g önce$/,'-$1 d ago'],
[/^↗ \+(-?\d+)\/dk$/,'↗ +$1/min'],[/^Vurgu (#\w+)$/,'Accent $1'],[/^baz (.+)$/,'baseline $1'],[/^(\w+) \(eşik aşıldı\)$/,'$1 (threshold exceeded)'],[/^(\d+) \(seviye (\d+)\)$/,'$1 (level $2)'],
[/^(.+) \(([+-]?\d+)\/dk\)$/,function(a,b,c){return tr1(b)+' ('+c+'/min)';}],[/^(\d+) \(eşik (.+)\)$/,'$1 (threshold $2)'],[/^(\d+) \(dalgalanıyor\)$/,'$1 (fluctuating)'],[/^(\d+) \(sabit\)$/,'$1 (steady)'],
[/^Güncel \((.+)\)$/,'Up to date ($1)'],[/^Sunucu hatası (\d+)$/,'Server error $1'],[/^(\d+) nokta$/,'$1 points'],[/^uyarı (\d+)$/,'warning $1'],[/^Satır (\d)$/,'Row $1'],[/^Özel satır (\d)$/,'Custom row $1'],
[/^(\d+) ağ bulundu$/,'$1 networks found'],[/^Adım (\d)\/(\d)$/,'Step $1/$2'],[/^Bağlantı BAŞARILI \((-?\d+) dBm\)\. Devam edebilirsiniz\.$/,'Connection SUCCESSFUL ($1 dBm). You can continue.'],
[/^Örnek: temiz hava (\d+) ise → uyarı (\d+), alarm (\d+) olur\. Küçük sayı = daha hassas\.$/,'Example: if clean air is $1 → warning $2, alarm $3. Smaller number = more sensitive.'],
[/^Yükleniyor: %(\d+) \((.+)\)$/,'Uploading: $1% ($2)'],[/^Hata \((\d+)\):/,'Error ($1):'],[/^(Hava|Kızılötesi|Işık)=(.*)$/,function(a,b,c){return M[b]+'='+c;}],
[/^giriş başarısız \((-?\d+)\)$/,'login failed ($1)'],[/^veritabanı hatası \((-?\d+)\)$/,'database error ($1)'],
[/^Kod yanlış\. Kalan deneme: (\d+)$/,'Wrong code. Attempts left: $1'],[/^Çok fazla yanlış deneme\. (\d+) sn sonra yeniden deneyin\.$/,'Too many wrong attempts. Try again in $1 s.'],[/^Kalan süre: (\d+) sn$/,'Time left: $1 s']
];
function tr1(t){if(!t)return t;var v=M[t];if(v!=null)return v;for(var i=0;i<R.length;i++){if(R[i][0].test(t))return t.replace(R[i][0],R[i][1]);}
if(t.charAt(t.length-1)===':'){var c=t.slice(0,-1).trim();if(M[c]!=null)return M[c]+':';}
var ci=t.indexOf(': ');if(ci>0){var a=t.slice(0,ci),b=t.slice(ci+2);if(M[a]!=null)return M[a]+': '+tr1(b);}
return t;}
function tr(s){if(s==null)return s;s=String(s);var t=s.trim();if(!t||!/[A-Za-zÇĞİÖŞÜçğıöşü]/.test(t))return s;var v;
if(t.indexOf('·')>=0){v=t.split('·').map(function(p){var c=p.trim();return c?p.replace(c,tr1(c)):p;}).join('·');}else v=tr1(t);
return v===t?s:s.replace(t,v);}
W.gmT=tr;
var SKIP={SCRIPT:1,STYLE:1,TEXTAREA:1,CODE:1};
function txt(n){var p=n.parentNode;if(!p||SKIP[p.nodeName]||(p.closest&&p.closest('[data-gm-raw],.lcdprev,.mono,#devName,#devFoot,#ssid,#scanSel')))return;var o=n.nodeValue,v=tr(o);if(v!==o)n.nodeValue=v;}
function attrs(e){['placeholder','aria-label','title'].forEach(function(a){var o=e.getAttribute&&e.getAttribute(a);if(o){var v=tr(o);if(v!==o)e.setAttribute(a,v);}});}
function walk(r){if(!r)return;if(r.nodeType===3){txt(r);return;}if(r.nodeType!==1||SKIP[r.nodeName])return;attrs(r);var w=D.createTreeWalker(r,5,null),n;while((n=w.nextNode())){if(n.nodeType===3)txt(n);else attrs(n);}}
new MutationObserver(function(ms){ms.forEach(function(m){if(m.type==='characterData')txt(m.target);else if(m.type==='attributes')attrs(m.target);else m.addedNodes.forEach(walk);});})
 .observe(D.documentElement,{childList:true,subtree:true,characterData:true,attributes:true,attributeFilter:['placeholder','aria-label','title']});
walk(D.documentElement);
D.addEventListener('DOMContentLoaded',function(){walk(D.body);D.title=tr(D.title);});
try{var P=CanvasRenderingContext2D.prototype,ft=P.fillText,mt=P.measureText;P.fillText=function(t,x,y,m){return m===undefined?ft.call(this,tr(t),x,y):ft.call(this,tr(t),x,y,m);};P.measureText=function(t){return mt.call(this,tr(t));};}catch(e){}
var oa=W.alert,oc=W.confirm;W.alert=function(m){return oa.call(W,tr(m));};W.confirm=function(m){return oc.call(W,tr(m));};
})();)JS";

// İki aşamalı doğrulama sayfası: yetkisiz tarayıcı panel yerine bunu görür.
// Uygulamalar kodu kendi ekranlarında sorar; bu sayfa düz tarayıcı içindir.
static const char ESL_HTML[] = R"HTML(<!DOCTYPE html><html lang="tr" translate="no"><head><meta charset="utf-8"><meta name="google" content="notranslate">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="theme-color" content="#0d0d0f">
<title>Cihaz eşleştirme</title><script src="/i18n.js"></script>
<style>@font-face{font-family:Montserrat;font-weight:100 900;font-display:swap;src:local("Montserrat"),url(/gm-font/montserrat.ttf)}
:root{--bg:#0d0d0f;--s1:#17171a;--s2:#1f1f23;--ln:rgba(255,255,255,.1);--txt:#f5f5f6;--mut:#9a9aa3;--acc:#ff5a36;--bad:#ef4444;--ok:#22c55e}
*{box-sizing:border-box}body{margin:0;min-height:100vh;display:grid;place-items:center;padding:20px;background:var(--bg);color:var(--txt);font:15px/1.5 Montserrat,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
.c{width:min(420px,100%);background:var(--s1);border:1px solid var(--ln);border-radius:20px;padding:26px 22px;text-align:center}
.lg{width:56px;height:56px;border-radius:16px;background:var(--acc);display:grid;place-items:center;margin:0 auto 14px}.lg svg{width:30px;height:30px;fill:none;stroke:#fff;stroke-width:2.4;stroke-linecap:round}
small{display:block;color:var(--acc);font-weight:700;font-size:11.5px;letter-spacing:.12em;text-transform:uppercase}h1{font-size:21px;font-weight:800;margin:4px 0 6px}p{color:var(--mut);margin:0 0 18px;font-size:13.5px}
input{width:100%;font:800 30px/1 ui-monospace,Menlo,Consolas,monospace;letter-spacing:.35em;text-align:center;padding:14px 8px 14px calc(8px + .35em);border-radius:14px;border:1.5px solid var(--ln);background:var(--s2);color:var(--txt);outline:none}
input:focus{border-color:var(--acc)}button{width:100%;margin-top:12px;min-height:48px;border-radius:14px;border:0;background:var(--acc);color:#fff;font:700 15px inherit;font-family:inherit;cursor:pointer}
button.g{background:var(--s2);color:var(--txt);border:1px solid var(--ln)}button:disabled{opacity:.55}#m{min-height:22px;margin-top:14px;font-size:13.5px;color:var(--mut)}#m.e{color:var(--bad)}#m.o{color:var(--ok)}
.h{color:var(--mut);font-size:12px;margin-top:16px}</style></head><body>
<div class="c"><div class="lg"><svg viewBox="0 0 24 24"><path d="M3 9h11a3 3 0 1 0-3-3M3 13h15a3 3 0 1 1-3 3M3 17h6"/></svg></div>
<small>İki aşamalı doğrulama</small><h1>Cihaz eşleştirme</h1><p>Cihazın ekranında görünen 6 haneli kodu girin.</p>
<input id="k" inputmode="numeric" autocomplete="one-time-code" maxlength="6" placeholder="------" aria-label="Kod">
<button id="v">Doğrula</button><button class="g" id="n">Yeni kod iste</button><div id="m"></div>
<div class="h">Bu cihaz yalnız eşleşmiş uygulama ve tarayıcılarla açılır. Kod 2 dakika geçerlidir.</div></div>
<script>
var $=function(i){return document.getElementById(i)},T=function(s){return window.gmT?gmT(s):s};
function msg(t,c){var m=$('m');m.textContent=T(t);m.className=c||'';}
function post(u,b){return fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b||'',cache:'no-store'}).then(function(r){return r.json();});}
function yeni(){msg('Kod isteniyor…');post('/api/pair/start').then(function(j){if(j.ok)msg('Kod cihaz ekranında gösteriliyor.');else if(j.err==='locked')msg('Çok fazla yanlış deneme. '+j.wait+' sn sonra yeniden deneyin.','e');}).catch(function(){msg('Cihaza ulaşılamadı.','e');});$('k').focus();}
function dogrula(){var k=$('k').value.replace(/\D/g,'');if(k.length!==6){msg('Kod 6 haneli olmalı.','e');return;}$('v').disabled=true;msg('Doğrulanıyor…');
post('/api/pair/verify','kod='+k).then(function(j){$('v').disabled=false;if(j.ok){msg('Eşleşti! Panel açılıyor…','o');setTimeout(function(){location.reload();},500);return;}
$('k').value='';if(j.err==='wrong')msg('Kod yanlış. Kalan deneme: '+j.left,'e');else if(j.err==='locked')msg('Çok fazla yanlış deneme. '+j.wait+' sn sonra yeniden deneyin.','e');else msg('Kodun süresi doldu. Yeni kod isteyin.','e');})
.catch(function(){$('v').disabled=false;msg('Cihaza ulaşılamadı.','e');});}
$('v').onclick=dogrula;$('n').onclick=yeni;$('k').addEventListener('input',function(){this.value=this.value.replace(/\D/g,'').slice(0,6);if(this.value.length===6)dogrula();});
yeni();
</script></body></html>)HTML";
