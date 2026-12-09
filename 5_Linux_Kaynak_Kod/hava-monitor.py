#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Hava Monitörü - Linux istemcisi
Geleceğin Mühendisleri öğrenci grubu tarafından yapılmıştır.
https://github.com/kivo-sudo/HAVA-internet-control-system

Yalnızca Python 3 standart kütüphanesini kullanır (ek paket gerekmez).
  - Yerel ağdaki ESP32 hava kalitesi cihazını bulur, panelini tarayıcıda açar.
  - Bulut panelini (https://<proje>.web.app) açar.
  - Seçilen cihazı izler; hava kirlendiğinde / gaz algılandığında masaüstü
    bildirimi (notify-send), yanıp sönen uyarı şeridi ve sesli uyarı verir.

Kullanım:
  hava-monitor                  arayüzü açar
  hava-monitor --izle ADRES     arayüz olmadan, terminalden izler (ör. Raspberry Pi)
  hava-monitor --surum          sürümü yazar
"""
import argparse
import ipaddress
import json
import os
import shutil
import socket
import subprocess
import sys
import threading
import time
import urllib.request
import webbrowser
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

SURUM = "1.5.1"
GITHUB = "https://github.com/kivo-sudo/HAVA-internet-control-system"
AYAR_KLASORU = os.path.join(os.environ.get("XDG_CONFIG_HOME", os.path.expanduser("~/.config")), "hava-monitor")
AYAR_DOSYASI = os.path.join(AYAR_KLASORU, "ayarlar.json")

BASLIK = ["Hava temiz", "DİKKAT: Hava kirleniyor", "TEHLİKE: Gaz algılandı!"]
METIN = [
    "Ortam güvenli.",
    "Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
    "Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, "
    "ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187",
]


# ------------------------------------------------------------------ ayarlar
def ayar_oku():
    try:
        with open(AYAR_DOSYASI, encoding="utf-8-sig") as f:   # elle düzenlenmiş (BOM'lu) dosyayı da okur
            return json.load(f)
    except (OSError, ValueError):
        return {}


def ayar_yaz(**kv):
    a = ayar_oku()
    a.update(kv)
    try:
        os.makedirs(AYAR_KLASORU, exist_ok=True)
        with open(AYAR_DOSYASI, "w", encoding="utf-8") as f:
            json.dump(a, f, ensure_ascii=False, indent=2)
    except OSError:
        pass


# ------------------------------------------------------------------ cihaz
def seviye(durum):
    d = str(durum or "").upper()
    if d == "ALARM":
        return 2
    if d in ("UYARI", "WARN"):
        return 1
    return 0


def yokla(host, zaman_asimi=1.0):
    """Adres bir Hava Monitörü cihazıysa /api/status bilgisini döndürür, değilse None."""
    try:
        with urllib.request.urlopen("http://%s/api/status" % host, timeout=zaman_asimi) as r:
            if r.status != 200:
                return None
            j = json.loads(r.read().decode("utf-8", "replace"))
        if not isinstance(j, dict) or "fw" not in j or "mdns" not in j:
            return None
        return j
    except Exception:
        return None


def yerel_agler():
    """Bu bilgisayarın bağlı olduğu özel /24 ağların önekleri (ör. '192.168.1.')."""
    ipler = set()
    try:  # birincil IP (paket göndermez, yalnızca yönlendirme tablosuna bakar)
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("10.255.255.255", 1))
        ipler.add(s.getsockname()[0])
        s.close()
    except OSError:
        pass
    if shutil.which("ip"):  # Linux: tüm arayüzler
        try:
            cikti = subprocess.run(["ip", "-4", "-o", "addr", "show"], capture_output=True, text=True, timeout=3).stdout
            for satir in cikti.splitlines():
                p = satir.split()
                if "inet" in p:
                    ipler.add(p[p.index("inet") + 1].split("/")[0])
        except Exception:
            pass
    onekler = []
    for ip in ipler:
        try:
            a = ipaddress.ip_address(ip)
        except ValueError:
            continue
        if a.is_private and not a.is_loopback:
            on = ".".join(ip.split(".")[:3]) + "."
            if on not in onekler:
                onekler.append(on)
    return onekler


# ------------------------------------------------------------------ bildirim
def masaustu_bildirimi(sev, baslik, metin):
    if shutil.which("notify-send"):
        aciliyet = "critical" if sev >= 2 else ("normal" if sev == 1 else "low")
        ikon = "dialog-error" if sev >= 2 else ("dialog-warning" if sev == 1 else "dialog-information")
        try:
            subprocess.Popen(["notify-send", "-a", "Hava Monitörü", "-u", aciliyet, "-i", ikon, baslik, metin],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError:
            pass
    if sev > 0:
        for oynatici, ses in (("canberra-gtk-play", ["-i", "dialog-warning"]),
                              ("paplay", ["/usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga"])):
            if shutil.which(oynatici):
                try:
                    subprocess.Popen([oynatici] + ses, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                except OSError:
                    pass
                break
    renk = "\033[1;41;97m" if sev >= 2 else ("\033[1;43;30m" if sev == 1 else "\033[1;42;30m")
    print("%s %s \033[0m %s\a" % (renk, baslik, metin), flush=True)


class Izleyici:
    """Seçilen cihazın durumunu 4 sn'de bir okur; seviye değişince uyarır."""

    def __init__(self):
        self.kilit = threading.Lock()
        self.host = None
        self.ad = None
        self.seviye = 0
        self.ulasilamiyor = False
        self.son = 0.0
        self._kusak = 0

    def baslat(self, host):
        with self.kilit:
            self._kusak += 1
            kusak = self._kusak
            self.host, self.ad, self.seviye, self.ulasilamiyor = host, None, 0, False
        threading.Thread(target=self._dongu, args=(host, kusak), daemon=True).start()

    def durum(self):
        with self.kilit:
            return {"host": self.host, "ad": self.ad, "seviye": self.seviye,
                    "baslik": BASLIK[self.seviye], "metin": METIN[self.seviye],
                    "ulasilamiyor": self.ulasilamiyor, "son": self.son}

    def _dongu(self, host, kusak):
        onceki = None
        while True:
            with self.kilit:
                if kusak != self._kusak:
                    return
            j = yokla(host, 3)
            with self.kilit:
                if kusak != self._kusak:
                    return
                if j is None:
                    self.ulasilamiyor = True
                else:
                    self.ulasilamiyor = False
                    self.ad = j.get("name") or host
                    self.seviye = seviye(j.get("durum") or j.get("status"))
                    self.son = time.time()
                sev, ad = self.seviye, self.ad
            if j is not None:
                if (onceki is None and sev > 0) or (onceki is not None and sev != onceki):
                    if sev > 0:
                        masaustu_bildirimi(sev, "%s – %s" % (BASLIK[sev], ad), METIN[sev])
                    elif onceki and onceki > 0:
                        masaustu_bildirimi(0, "Tehlike geçti · %s" % ad, "Hava tekrar temiz.")
                onceki = sev
            time.sleep(4)


# ------------------------------------------------------------------ ağ taraması
class Tarayici:
    def __init__(self):
        self.kilit = threading.Lock()
        self.cihazlar = {}
        self.calisiyor = False
        self.n = 0
        self.toplam = 0
        self.ag_sayisi = 0

    def baslat(self, son_host=None):
        with self.kilit:
            if self.calisiyor:
                return
            self.calisiyor, self.n, self.toplam = True, 0, 0
        threading.Thread(target=self._tara, args=(son_host,), daemon=True).start()

    def ekle(self, host, j):
        with self.kilit:
            self.cihazlar[host] = {"host": host, "ad": j.get("name") or host, "fw": j.get("fw", ""),
                                   "seviye": seviye(j.get("durum") or j.get("status")),
                                   "durum": j.get("durum") or j.get("status") or ""}

    def _tara(self, son_host):
        onekler = yerel_agler()
        adresler = []
        for h in ([son_host] if son_host else []) + ["192.168.4.1", "hava-n2111-01.local", "gasmon.local"]:
            if h not in adresler:
                adresler.append(h)
        for on in onekler:
            for i in range(1, 255):
                h = on + str(i)
                if h not in adresler:
                    adresler.append(h)
        with self.kilit:
            self.toplam, self.ag_sayisi = len(adresler), len(onekler)

        def dene(h):
            j = yokla(h, 2.5 if h.endswith(".local") else 0.9)
            if j:
                self.ekle(h, j)
            with self.kilit:
                self.n += 1

        with ThreadPoolExecutor(max_workers=64) as havuz:
            list(havuz.map(dene, adresler))
        with self.kilit:
            self.calisiyor = False

    def durum(self):
        with self.kilit:
            return {"calisiyor": self.calisiyor, "n": self.n, "toplam": self.toplam, "ag_sayisi": self.ag_sayisi,
                    "cihazlar": sorted(self.cihazlar.values(), key=lambda c: c["ad"].lower())}


# ------------------------------------------------------------------ tarayıcı penceresi
def uygulama_penceresi_ac(url):
    """Chromium tabanlı bir tarayıcı varsa adres çubuğu olmayan uygulama penceresi açar."""
    for ad in ("chromium", "chromium-browser", "google-chrome", "google-chrome-stable",
               "brave-browser", "microsoft-edge", "vivaldi"):
        yol = shutil.which(ad)
        if yol:
            try:
                subprocess.Popen([yol, "--app=" + url, "--window-size=560,760"],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
                return
            except OSError:
                pass
    webbrowser.open(url, new=1)


def tarayicida_ac(url):
    if os.environ.get("HAVA_TARAYICI_ACMA"):   # test / ekransız kullanım
        return
    if sys.platform.startswith("linux") and shutil.which("xdg-open"):
        try:
            subprocess.Popen(["xdg-open", url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
            return
        except OSError:
            pass
    webbrowser.open(url, new=2)


# ------------------------------------------------------------------ yerel web arayüzü
SAYFA = r"""<!DOCTYPE html>
<html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hava Monitörü</title>
<link rel="icon" href="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><rect width='32' height='32' rx='8' fill='%232dd4bf'/><path d='M7 16h5l2-6 4 12 2-6h5' stroke='%23041b17' stroke-width='2.4' fill='none' stroke-linecap='round' stroke-linejoin='round'/></svg>">
<style>
:root{--bg:#090a0c;--s1:#111317;--s2:#171a20;--ln:rgba(255,255,255,.1);--fg:#f2f4f7;--mut:#8e96a6;--acc:#2dd4bf;--af:#041b17;--ok:#22c55e}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:14.5px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:620px;margin:0 auto;padding:16px}
.gh{display:inline-flex;align-items:center;gap:10px;padding:8px 12px;background:var(--s1);border:1px solid var(--ln);border-radius:10px;color:var(--fg);text-decoration:none;font-size:13px;margin-bottom:14px}
.gh:hover{border-color:var(--acc)}.gh svg{width:22px;height:22px;fill:var(--fg);flex:none}
#serit{display:flex;align-items:center;gap:12px;padding:12px 14px;border-radius:12px;margin-bottom:14px;background:var(--s1);border:1px solid var(--ln);color:var(--mut);font-weight:650}
#serit b{display:block;font-size:16px}#serit span{display:block;font-size:12.5px;font-weight:500;opacity:.95}
#serit.temiz{color:var(--ok)}#serit.uyari{background:#b45309;border-color:#b45309;color:#fff}
#serit.alarm{background:#b91c1c;border-color:#b91c1c;color:#fff;animation:y 1s steps(2,start) infinite}
@keyframes y{50%{background:#7f1d1d}}#serit .ik{font-size:24px;flex:none}
#serit button{margin-left:auto;flex:none;border:2px solid #fff;background:none;color:#fff;font:800 13px system-ui;padding:8px 12px;border-radius:8px;cursor:pointer}
h1{font-size:21px;margin:0 0 2px}.sub{color:var(--mut);margin:0 0 16px;font-size:13.5px}
.card{background:var(--s1);border:1px solid var(--ln);border-radius:14px;padding:16px;margin-bottom:14px}
.card h2{font-size:12px;text-transform:uppercase;letter-spacing:.1em;color:var(--acc);margin:0 0 10px}
.bar{height:5px;background:var(--s2);border-radius:3px;overflow:hidden;margin:4px 0 10px}.bar i{display:block;height:100%;width:0;background:var(--acc)}
#msg{color:var(--mut);font-size:13px;min-height:20px}
.dev{display:flex;align-items:center;gap:12px;padding:11px 12px;border:1px solid var(--ln);border-radius:10px;margin-top:8px;background:var(--s2);cursor:pointer}
.dev:hover{border-color:var(--acc)}.dot{width:10px;height:10px;border-radius:50%;background:var(--ok);flex:none}
.dot.s1{background:#f59e0b}.dot.s2{background:#ef4444}.dev small{display:block;color:var(--mut);font-size:12px}.dev .go{margin-left:auto;color:var(--acc);font-weight:700}
button.b{appearance:none;border:1px solid var(--acc);background:var(--acc);color:var(--af);font:750 14px system-ui;border-radius:10px;padding:10px 16px;cursor:pointer}
button.b.g{background:var(--s2);color:var(--fg);border-color:var(--ln)}button.b:disabled{opacity:.5}
.row{display:flex;gap:8px}input{flex:1;min-width:0;background:var(--s2);border:1px solid var(--ln);color:var(--fg);border-radius:10px;padding:10px 12px;font-size:14px}
input:focus{outline:none;border-color:var(--acc)}.hint{color:var(--mut);font-size:12.5px;margin-top:8px}
.alt{display:flex;justify-content:space-between;color:var(--mut);font-size:12px;margin-top:6px}
.alt a{color:var(--mut)}
</style></head><body><main>
<a class="gh" href="__GITHUB__" target="_blank" rel="noopener">
<svg viewBox="0 0 16 16"><path d="M8 0c4.42 0 8 3.58 8 8a8.013 8.013 0 0 1-5.45 7.59c-.4.08-.55-.17-.55-.38 0-.27.01-1.13.01-2.2 0-.75-.25-1.23-.54-1.48 1.78-.2 3.65-.88 3.65-3.95 0-.88-.31-1.59-.82-2.15.08-.2.36-1.02-.08-2.12 0 0-.67-.22-2.2.82-.64-.18-1.32-.27-2-.27-.68 0-1.36.09-2 .27-1.53-1.03-2.2-.82-2.2-.82-.44 1.1-.16 1.92-.08 2.12-.51.56-.82 1.28-.82 2.15 0 3.06 1.86 3.75 3.64 3.95-.23.2-.44.55-.51 1.07-.46.21-1.61.55-2.33-.66-.15-.24-.6-.83-1.23-.82-.67.01-.27.38.01.53.34.19.73.9.82 1.13.16.45.68 1.31 2.69.94 0 .67.01 1.3.01 1.49 0 .21-.15.45-.55.38A7.995 7.995 0 0 1 0 8c0-4.42 3.58-8 8-8Z"/></svg>
<span>Geleceğin Mühendisleri'nin GitHub adresini ziyaret edebilirsiniz</span></a>
<div id="serit">Durum izleme: bir cihaz paneli açıldığında başlar</div>
<h1>Hava Kalitesi Monitörü</h1><p class="sub">Yerel ağdaki cihazı bulun ve paneli açın · Linux</p>
<div class="card"><h2>Cihazlar</h2><div class="bar"><i id="prog"></i></div><div id="msg">Hazır.</div><div id="list"></div>
<div style="margin-top:12px"><button class="b" id="tara">Ağı tara</button></div></div>
<div class="card"><h2>Elle bağlan</h2><div class="row"><input id="ip" placeholder="ör. 192.168.1.50"><button class="b g" id="baglan">Bağlan</button></div>
<div class="hint">Kurulum modunda (GasMon-Setup ağına bağlıyken) adres: 192.168.4.1. IP adresi cihazın ekranında da görünür.</div></div>
<div class="card"><h2>İnternetten (bulut)</h2><div class="row"><input id="bulut" placeholder="ör. hava-monitor.web.app"><button class="b" id="bulutAc">Aç</button></div>
<div class="hint">Evden uzaktayken kullanın.</div></div>
<div class="alt"><span>Hava Monitörü __SURUM__ · Linux</span><a href="#" id="cikis">Uygulamayı kapat</a></div>
</main><script>
var $=function(i){return document.getElementById(i)};var asil=document.title,onceki=null,susturuldu=-1,sesT=null,basT=null,ac=null;
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return{'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]})}
function post(u,o){return fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o||{})}).then(function(r){return r.json()})}
function msg(t){$('msg').textContent=t}
function sesBag(){try{if(!ac)ac=new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume()}catch(e){}return ac}
function bip(f,d,b){var c=sesBag();if(!c)return;var o=c.createOscillator(),g=c.createGain();o.type='square';o.frequency.value=f;g.gain.setValueAtTime(.0001,c.currentTime+b);g.gain.exponentialRampToValueAtTime(.25,c.currentTime+b+.02);g.gain.exponentialRampToValueAtTime(.0001,c.currentTime+b+d);o.connect(g).connect(c.destination);o.start(c.currentTime+b);o.stop(c.currentTime+b+d+.05)}
function ses(s){if(s>=2){[0,.25,.5].forEach(function(t){bip(1760,.18,t)})}else if(s==1){bip(880,.25,0);bip(660,.3,.3)}}
document.addEventListener('click',function(){sesBag();try{if('Notification'in window&&Notification.permission==='default')Notification.requestPermission()}catch(e){}},{once:true});
function serit(iz){var e=$('serit');clearInterval(sesT);clearInterval(basT);document.title=asil;
 if(!iz.host){e.className='';e.textContent='Durum izleme: bir cihaz paneli açıldığında başlar';return}
 if(iz.ulasilamiyor){e.className='';e.textContent='⚠ Cihaza ulaşılamıyor: '+iz.host;return}
 var s=iz.seviye,ad=iz.ad||iz.host;
 if(s==0){e.className='temiz';e.innerHTML='<span class="ik">●</span><div><b>'+esc(ad)+': Hava temiz</b><span>Durum izleniyor</span></div>';return}
 e.className=s>=2?'alarm':'uyari';
 e.innerHTML='<span class="ik">'+(s>=2?'🚨':'⚠️')+'</span><div><b>'+esc(iz.baslik)+' – '+esc(ad)+'</b><span>'+esc(iz.metin)+'</span></div>'+(susturuldu>=s?'':'<button>Gördüm</button>');
 var b=e.querySelector('button');if(b)b.onclick=function(){susturuldu=s;serit(iz)};
 if(susturuldu<s){ses(s);sesT=setInterval(function(){ses(s)},s>=2?2500:15000)}
 var ust=(s>=2?'🚨 TEHLİKE – ':'⚠️ DİKKAT – ')+ad,a=false;document.title=ust;basT=setInterval(function(){a=!a;document.title=a?asil:ust},1000)}
var sonIz='';
function yenile(){fetch('/api/durum').then(function(r){return r.json()}).then(function(d){
 var t=d.tarama;if(t.toplam){$('prog').style.width=Math.round(t.n*100/t.toplam)+'%'}
 if(t.calisiyor)msg('Ağ taranıyor… '+t.n+'/'+t.toplam);else if(t.toplam){$('tara').disabled=false;
  msg(t.cihazlar.length?t.cihazlar.length+' cihaz bulundu. Açmak için tıklayın.':(t.ag_sayisi?'Yerel ağda cihaz yok. Evden uzaktaysanız bulut panelini kullanın.':'Ağ bağlantısı bulunamadı.'))}
 $('list').innerHTML=t.cihazlar.map(function(c){return '<div class="dev" data-h="'+esc(c.host)+'"><span class="dot s'+c.seviye+'"></span><div><b>'+esc(c.ad)+'</b><small>'+esc(c.host)+' · v'+esc(c.fw)+'</small></div><span class="go">Aç ›</span></div>'}).join('');
 Array.prototype.forEach.call(document.querySelectorAll('.dev'),function(el){el.onclick=function(){ac2(el.getAttribute('data-h'))}});
 var iz=d.izleme,k=JSON.stringify([iz.host,iz.seviye,iz.ulasilamiyor,iz.ad]);
 if(k!==sonIz){if(onceki!==null&&iz.seviye>onceki)susturuldu=-1;
  if(iz.host&&!iz.ulasilamiyor&&onceki!==null&&iz.seviye!==onceki&&'Notification'in window&&Notification.permission==='granted'){try{new Notification(iz.seviye?iz.baslik+' – '+(iz.ad||iz.host):'Tehlike geçti · '+(iz.ad||iz.host),{body:iz.seviye?iz.metin:'Hava tekrar temiz.'})}catch(e){}}
  if(!iz.ulasilamiyor)onceki=iz.seviye;sonIz=k;serit(iz)}
 if(!$('bulut').value&&d.bulut)$('bulut').value=d.bulut;if(!$('ip').value&&d.son_host)$('ip').value=d.son_host;
}).catch(function(){msg('Uygulama kapatıldı.')})}
function ac2(h){post('/api/ac',{host:h}).then(function(r){msg(r.mesaj)})}
$('tara').onclick=function(){$('tara').disabled=true;post('/api/tara')};
$('baglan').onclick=function(){var h=$('ip').value.trim().replace(/^https?:\/\//,'').replace(/\/.*$/,'');if(h){msg('Bağlanılıyor: '+h+' …');ac2(h)}};
$('ip').onkeydown=function(e){if(e.key==='Enter')$('baglan').click()};
$('bulutAc').onclick=function(){var u=$('bulut').value.trim();if(u)post('/api/bulut',{url:u}).then(function(r){msg(r.mesaj)})};
$('cikis').onclick=function(e){e.preventDefault();post('/api/cikis').then(function(){document.body.innerHTML='<main><h1>Hava Monitörü kapatıldı</h1><p class="sub">Bu pencereyi kapatabilirsiniz.</p></main>'})};
yenile();setInterval(yenile,2000);
</script></body></html>"""


class Uygulama:
    def __init__(self):
        self.tarayici = Tarayici()
        self.izleyici = Izleyici()
        self.sunucu = None

    def ac(self, host):
        j = yokla(host, 4)
        if j is None:
            return {"tamam": False, "mesaj": "Bu adreste cihaz yanıt vermedi: " + host}
        self.tarayici.ekle(host, j)
        ayar_yaz(son_host=host)
        self.izleyici.baslat(host)
        tarayicida_ac("http://%s/" % host)
        return {"tamam": True, "mesaj": "Panel açıldı, durum izleniyor: " + host}

    def bulut(self, url):
        if not url.startswith(("http://", "https://")):
            url = "https://" + url
        ayar_yaz(bulut=url)
        tarayicida_ac(url)
        return {"tamam": True, "mesaj": "Bulut paneli açıldı. Tehlike uyarılarını panel de gösterir."}

    def durum(self):
        a = ayar_oku()
        tarama, izleme = self.tarayici.durum(), self.izleyici.durum()
        for c in tarama["cihazlar"]:   # izlenen cihazın noktası canlı durumu göstersin
            if c["host"] == izleme["host"] and not izleme["ulasilamiyor"]:
                c["seviye"] = izleme["seviye"]
        return {"tarama": tarama, "izleme": izleme,
                "son_host": a.get("son_host", ""), "bulut": a.get("bulut", "")}


def isleyici_yap(uyg):
    class Isleyici(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _gonder(self, kod, govde, tur="application/json; charset=utf-8"):
            veri = govde if isinstance(govde, bytes) else json.dumps(govde, ensure_ascii=False).encode("utf-8")
            self.send_response(kod)
            self.send_header("Content-Type", tur)
            self.send_header("Content-Length", str(len(veri)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(veri)

        def _yerel_mi(self):
            # Yalnızca bu bilgisayardaki sayfa kullanabilsin (başka sitelerin istekleri reddedilir)
            kaynak = self.headers.get("Origin") or ""
            return kaynak == "" or kaynak.startswith(("http://127.0.0.1:", "http://localhost:"))

        def do_GET(self):
            if self.path == "/" or self.path.startswith("/?"):
                sayfa = SAYFA.replace("__GITHUB__", GITHUB).replace("__SURUM__", SURUM)
                self._gonder(200, sayfa.encode("utf-8"), "text/html; charset=utf-8")
            elif self.path == "/api/durum":
                self._gonder(200, uyg.durum())
            else:
                self._gonder(404, {"hata": "yok"})

        def do_POST(self):
            if not self._yerel_mi():
                self._gonder(403, {"hata": "izin yok"})
                return
            try:
                n = int(self.headers.get("Content-Length") or 0)
                veri = json.loads(self.rfile.read(n).decode("utf-8") or "{}") if n else {}
            except (ValueError, UnicodeDecodeError):
                veri = {}
            if self.path == "/api/tara":
                uyg.tarayici.baslat(ayar_oku().get("son_host"))
                self._gonder(200, {"tamam": True})
            elif self.path == "/api/ac":
                self._gonder(200, uyg.ac(str(veri.get("host", "")).strip()))
            elif self.path == "/api/bulut":
                self._gonder(200, uyg.bulut(str(veri.get("url", "")).strip()))
            elif self.path == "/api/cikis":
                self._gonder(200, {"tamam": True})
                threading.Thread(target=uyg.sunucu.shutdown, daemon=True).start()
            else:
                self._gonder(404, {"hata": "yok"})

    return Isleyici


def arayuz():
    # Zaten çalışıyorsa yeni kopya açmak yerine mevcut pencereyi aç
    a = ayar_oku()
    port = a.get("port")
    if port:
        try:
            with urllib.request.urlopen("http://127.0.0.1:%d/api/durum" % port, timeout=1):
                uygulama_penceresi_ac("http://127.0.0.1:%d/" % port)
                return
        except Exception:
            pass
    uyg = Uygulama()
    uyg.sunucu = ThreadingHTTPServer(("127.0.0.1", 0), isleyici_yap(uyg))
    port = uyg.sunucu.server_address[1]
    ayar_yaz(port=port)
    url = "http://127.0.0.1:%d/" % port
    print("Hava Monitörü %s çalışıyor: %s  (kapatmak için Ctrl+C)" % (SURUM, url), flush=True)
    son = a.get("son_host")
    if son and yokla(son, 2.5):
        uyg.ac(son)
    else:
        uyg.tarayici.baslat(son)
    if not os.environ.get("HAVA_TARAYICI_ACMA"):
        uygulama_penceresi_ac(url)
    try:
        uyg.sunucu.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        ayar_yaz(port=None)


def terminalden_izle(host):
    print("Hava Monitörü %s · %s izleniyor (Ctrl+C ile çıkış)" % (SURUM, host), flush=True)
    iz = Izleyici()
    iz.baslat(host)
    eski = None
    try:
        while True:
            time.sleep(4)
            d = iz.durum()
            satir = "Cihaza ulaşılamıyor" if d["ulasilamiyor"] else "%s: %s" % (d["ad"] or host, d["baslik"])
            if satir != eski:
                print(time.strftime("%H:%M:%S"), satir, flush=True)
                eski = satir
    except KeyboardInterrupt:
        print()


def main():
    p = argparse.ArgumentParser(prog="hava-monitor", description="Hava Monitörü - Linux istemcisi")
    p.add_argument("--izle", metavar="ADRES", help="arayüz olmadan, terminalden izle (ör. 192.168.1.50)")
    p.add_argument("--surum", action="store_true", help="sürümü yaz")
    a = p.parse_args()
    if a.surum:
        print("Hava Monitörü", SURUM)
    elif a.izle:
        terminalden_izle(a.izle)
    else:
        arayuz()


if __name__ == "__main__":
    main()
