#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
GM AirGuard - Linux istemcisi
Geleceğin Mühendisleri öğrenci grubu tarafından yapılmıştır.
https://github.com/kivo-sudo/GM-AirGuard

Yalnızca Python 3 standart kütüphanesini kullanır (ek paket gerekmez).
  - Yerel ağdaki ESP32 hava kalitesi cihazını bulur, panelini tarayıcıda açar.
  - İki aşamalı doğrulama: ilk bağlantıda cihazın ekranında görünen kod sorulur.
  - Türkçe / İngilizce: dil ilk açılışta seçilir, Ayarlar'dan değiştirilir.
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
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

SURUM = "1.8.0"
GITHUB = "https://github.com/kivo-sudo/GM-AirGuard"
AYAR_KLASORU = os.path.join(os.environ.get("XDG_CONFIG_HOME", os.path.expanduser("~/.config")), "hava-monitor")
AYAR_DOSYASI = os.path.join(AYAR_KLASORU, "ayarlar.json")
# Yazı tipi (fonts/Montserrat.ttf) ve buton sesleri (sesler/*.wav) programın yanında durur
KAYNAK = os.path.dirname(os.path.abspath(__file__))
SESLER = ("tik", "onay", "basari", "hata")


# ------------------------------------------------------------------ ayarlar
def ayar_oku():
    try:
        with open(AYAR_DOSYASI, encoding="utf-8-sig") as f:   # elle düzenlenmiş (BOM'lu) dosyayı da okur
            return json.load(f)
    except (OSError, ValueError):
        return {}


AYAR_KILIDI = threading.RLock()


def ayar_yaz(**kv):
    # Kilit + geçici dosya: aynı anda okuyan/yazan istekler yarım dosya görüp ayarları silmesin
    with AYAR_KILIDI:
        a = ayar_oku()
        a.update(kv)
        gecici = AYAR_DOSYASI + ".yeni"
        try:
            os.makedirs(AYAR_KLASORU, exist_ok=True)
            with open(gecici, "w", encoding="utf-8") as f:
                os.chmod(gecici, 0o600)   # eşleşme anahtarları da burada
                json.dump(a, f, ensure_ascii=False, indent=2)
            os.replace(gecici, AYAR_DOSYASI)
        except OSError:
            pass


def dil():
    return "en" if ayar_oku().get("dil") == "en" else "tr"


def t(tr, en):
    return en if dil() == "en" else tr


def baslik(sev):
    return [t("Hava temiz", "Air is clean"),
            t("DİKKAT: Hava kirleniyor", "CAUTION: Air is getting polluted"),
            t("TEHLİKE: Gaz algılandı!", "DANGER: Gas detected!")][sev]


def metin(sev):
    return [t("Ortam güvenli.", "The room is safe."),
            t("Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
              "Gas or smoke level is rising. Ventilate the room and check the source."),
            t("Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, "
              "ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187",
              "Leave the room now and open the windows. Do not touch light switches or light a flame. "
              "Emergency: 112 · Gas emergency: 187")][sev]


# ------------------------------------------------------------------ cihaz
def seviye(durum):
    d = str(durum or "").upper()
    if d == "ALARM":
        return 2
    if d in ("UYARI", "WARN"):
        return 1
    return 0


def yokla(host, zaman_asimi=1.0):
    """Adres bir GM AirGuard cihazıysa /api/status bilgisini döndürür, değilse None."""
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


# ------------------------------------------------------------------ iki aşamalı doğrulama
def anahtar(host):
    a = (ayar_oku().get("eslesme") or {}).get(host)
    return a if isinstance(a, str) and len(a) == 32 else None


def anahtar_kaydet(host, deger):
    with AYAR_KILIDI:
        e = ayar_oku().get("eslesme") or {}
        e[host] = deger
        ayar_yaz(eslesme=e)


def cihaz_istegi(host, yol, govde=None):
    """Cihazın eşleştirme uçlarına istek. (kod, json|None); bağlantı yoksa kod -1."""
    veri = urllib.parse.urlencode(govde).encode() if govde is not None else None
    istek = urllib.request.Request("http://%s%s" % (host, yol), data=veri, method="POST" if veri is not None else "GET")
    a = anahtar(host)
    if a:
        istek.add_header("X-GM-Auth", a)
    try:
        with urllib.request.urlopen(istek, timeout=6) as r:
            kod, metin_ = r.status, r.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as h:
        kod, metin_ = h.code, h.read().decode("utf-8", "replace")
    except Exception:
        return -1, None
    try:
        return kod, json.loads(metin_)
    except ValueError:
        return kod, None


def eslesme_durumu(host):
    """'ok' = eşleşmiş ya da cihaz kod istemiyor, 'need' = kod gerekli, 'err' = ulaşılamadı"""
    kod, j = cihaz_istegi(host, "/api/pair/check")
    if kod == 404:
        return "ok"          # eski firmware: doğrulama yok
    if kod != 200 or not isinstance(j, dict):
        return "err"
    return "ok" if j.get("auth") or j.get("required") is False else "need"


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
def masaustu_bildirimi(sev, baslik_, metin_):
    if shutil.which("notify-send"):
        aciliyet = "critical" if sev >= 2 else ("normal" if sev == 1 else "low")
        ikon = "dialog-error" if sev >= 2 else ("dialog-warning" if sev == 1 else "dialog-information")
        try:
            subprocess.Popen(["notify-send", "-a", "GM AirGuard", "-u", aciliyet, "-i", ikon, baslik_, metin_],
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
    print("%s %s \033[0m %s\a" % (renk, baslik_, metin_), flush=True)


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
                    "baslik": baslik(self.seviye), "metin": metin(self.seviye),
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
                        masaustu_bildirimi(sev, "%s – %s" % (baslik(sev), ad), metin(sev))
                    elif onceki and onceki > 0:
                        masaustu_bildirimi(0, t("Tehlike geçti · ", "Danger over · ") + ad,
                                           t("Hava tekrar temiz.", "The air is clean again."))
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


# ------------------------------------------------------------------ panel vekili
# Cihaz paneli uygulama penceresinin içinde (iframe) açılır. Tarayıcının çerez kuralları
# iframe'deki eşleşmeyi engellemesin diye panel 127.0.0.1 üzerindeki bu vekilden gelir;
# vekil her isteğe eşleşme anahtarını "X-GM-Auth" başlığıyla ekleyip cihaza iletir.
ATLANAN_BASLIKLAR = {"connection", "keep-alive", "transfer-encoding", "te", "trailer", "upgrade",
                     "proxy-authorization", "proxy-authenticate", "content-length", "host"}


PANEL_SES_BETIGI = (b"<script>(function(){if(window.parent===window)return;"
                    b"document.addEventListener('click',function(e){var t=e.target&&e.target.closest&&e.target.closest("
                    b"'button,a,.tab,.btn,.ibtn,.acc-dot,[role=button],input[type=checkbox],input[type=radio],"
                    b"label.switch,label.radcard,select,summary');if(t)parent.postMessage('gm-tik','*');},true);})();</script>")


class PanelVekili:
    def __init__(self):
        self.hedef = None
        vekil = self

        class Isleyici(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *a):
                pass

            def _ilet(self):
                host = vekil.hedef
                if not host:
                    self.send_error(503)
                    return
                # Başka bir web sitesi bu vekil üzerinden cihaza komut gönderemesin
                kaynak = self.headers.get("Origin")
                if kaynak and self.command not in ("GET", "HEAD") and kaynak != "http://127.0.0.1:%d" % vekil.port:
                    self.close_connection = True
                    self.send_error(403)
                    return
                n = int(self.headers.get("Content-Length") or 0)
                govde = self.rfile.read(n) if n else None
                basliklar = {k: v for k, v in self.headers.items() if k.lower() not in ATLANAN_BASLIKLAR}
                basliklar["Host"] = host
                a = anahtar(host)
                if a:
                    basliklar["X-GM-Auth"] = a
                try:
                    import http.client
                    ad, _, port = host.partition(":")
                    b = http.client.HTTPConnection(ad, int(port or 80), timeout=60)
                    b.request(self.command, self.path, body=govde, headers=basliklar)
                    y = b.getresponse()
                    veri = y.read()
                    # Panel içindeki düğmelere de dokunma sesi: tıklamayı ana pencereye bildirir
                    if ("text/html" in (y.getheader("Content-Type") or "") and not y.getheader("Content-Encoding")
                            and b"</body>" in veri):
                        veri = veri.replace(b"</body>", PANEL_SES_BETIGI + b"</body>", 1)
                    self.send_response(y.status, y.reason)
                    for k, v in y.getheaders():
                        if k.lower() not in ATLANAN_BASLIKLAR:
                            self.send_header(k, v)
                    self.send_header("Content-Length", str(len(veri)))
                    self.end_headers()
                    if self.command != "HEAD":
                        self.wfile.write(veri)
                    b.close()
                except Exception:
                    try:
                        self.send_error(502)
                    except Exception:
                        pass

            do_GET = do_POST = do_HEAD = do_PUT = do_DELETE = _ilet

        self.sunucu = ThreadingHTTPServer(("127.0.0.1", 0), Isleyici)
        self.port = self.sunucu.server_address[1]
        threading.Thread(target=self.sunucu.serve_forever, daemon=True).start()


# ------------------------------------------------------------------ yeni sürüm denetimi
SURUM_ADRESI = "https://hava-monitor.web.app/surum.json"
INDIR_ADRESI = "https://hava-monitor.web.app/indir/"


def surum_sayi(v):
    return tuple(int(re.sub(r"\D", "", p) or 0) for p in (str(v).split(".") + ["0", "0"])[:3])


def guncelleme_denetle():
    """Daha yeni Linux sürümü yayınlandıysa numarasını, yoksa None döndürür."""
    try:
        with urllib.request.urlopen(SURUM_ADRESI + "?t=%d" % int(time.time()), timeout=6) as r:
            j = json.loads(r.read().decode("utf-8"))
        v = str(j.get("linux") or j.get("surum") or "")
        if v and surum_sayi(v) > surum_sayi(SURUM):
            return v
    except Exception:
        pass
    return None


# ------------------------------------------------------------------ tarayıcı penceresi
def uygulama_penceresi_ac(url):
    """Chromium tabanlı bir tarayıcı varsa adres çubuğu olmayan uygulama penceresi açar."""
    for ad in ("chromium", "chromium-browser", "google-chrome", "google-chrome-stable",
               "brave-browser", "microsoft-edge", "vivaldi"):
        yol = shutil.which(ad)
        if yol:
            try:
                subprocess.Popen([yol, "--app=" + url, "--window-size=1100,820"],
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
# Kapak görseliyle uyumlu: turuncu (#FF5A36) + beyaz, Montserrat
SAYFA = r"""<!DOCTYPE html>
<html lang="tr" translate="no"><head><meta charset="utf-8"><meta name="google" content="notranslate"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GM AirGuard</title>
<link rel="icon" href="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><rect width='24' height='24' rx='6' fill='%23ff5a36'/><path d='M5 9.5h9a2 2 0 1 0-2-2M5 13h11.5a2 2 0 1 1-2 2M5 16.5h4.5' stroke='%23fff' stroke-width='1.9' fill='none' stroke-linecap='round'/></svg>">
<style>
@font-face{font-family:Montserrat;font-weight:100 900;src:local("Montserrat"),url(/font/montserrat.ttf)}
:root{--bg:#0d0d0f;--s1:#17171a;--s2:#1f1f23;--ln:rgba(255,255,255,.09);--l2:rgba(255,255,255,.15);--fg:#f5f5f6;--mut:#9a9aa3;--acc:#ff5a36;--acc2:#e24828;--ok:#22c55e;--bad:#ef4444}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:500 14.5px/1.5 Montserrat,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;-webkit-font-smoothing:antialiased}
.hidden{display:none!important}
main{max-width:620px;margin:0 auto;padding:16px}
.ust{display:flex;align-items:center;gap:10px;margin-bottom:14px}
.gh{display:inline-flex;align-items:center;gap:10px;padding:8px 12px;background:var(--s1);border:1px solid var(--ln);border-radius:12px;color:var(--fg);text-decoration:none;font-size:12.5px}
.gh:hover{border-color:var(--acc)}.gh svg{width:22px;height:22px;fill:var(--fg);flex:none}
.ayarb{margin-left:auto;display:inline-flex;align-items:center;gap:8px}
#serit{display:flex;align-items:center;gap:12px;padding:12px 14px;border-radius:14px;margin-bottom:14px;background:var(--s1);border:1px solid var(--ln);color:var(--mut);font-weight:600}
#serit b{display:block;font-size:16px}#serit span{display:block;font-size:12.5px;font-weight:500;opacity:.95}
#serit.temiz{color:var(--ok)}#serit.uyari{background:#b45309;border-color:#b45309;color:#fff}
#serit.alarm{background:#b91c1c;border-color:#b91c1c;color:#fff;animation:y 1s steps(2,start) infinite}
@keyframes y{50%{background:#7f1d1d}}#serit .ik{font-size:24px;flex:none}
#serit button{margin-left:auto;flex:none;border:2px solid #fff;background:none;color:#fff;font:800 13px Montserrat,system-ui;padding:8px 12px;border-radius:8px;cursor:pointer}
.marka{display:flex;align-items:center;gap:12px;margin-bottom:4px}
.logo{width:42px;height:42px;border-radius:12px;background:var(--acc);display:grid;place-items:center;flex:none}
.logo svg,.biglogo svg{stroke:#fff;fill:none;stroke-width:2.4;stroke-linecap:round;stroke-linejoin:round}
.logo svg{width:24px;height:24px}
h1{font-size:21px;font-weight:800;margin:0;letter-spacing:-.02em}.sub{color:var(--mut);margin:6px 0 16px;font-size:13px}
.card{background:var(--s1);border:1px solid var(--ln);border-radius:16px;padding:16px;margin-bottom:14px}
.card h2{font-size:11.5px;text-transform:uppercase;letter-spacing:.12em;color:var(--acc);margin:0 0 10px;font-weight:800}
.bar{height:5px;background:var(--s2);border-radius:3px;overflow:hidden;margin:4px 0 10px}.bar i{display:block;height:100%;width:0;background:var(--acc)}
#msg{color:var(--mut);font-size:13px;min-height:20px}.err{color:var(--bad)!important}.okm{color:var(--ok)!important}
.dev{display:flex;align-items:center;gap:12px;padding:11px 12px;border:1px solid var(--ln);border-radius:12px;margin-top:8px;background:var(--s2);cursor:pointer}
.dev:hover{border-color:var(--acc)}.dot{width:10px;height:10px;border-radius:50%;background:var(--ok);flex:none}
.dot.s1{background:#f59e0b}.dot.s2{background:#ef4444}.dev b{font-weight:700}.dev small{display:block;color:var(--mut);font-size:12px}.dev .go{margin-left:auto;color:var(--acc);font-weight:700}
button.b{appearance:none;border:1px solid var(--acc);background:var(--acc);color:#fff;font:700 14px Montserrat,system-ui;border-radius:12px;padding:10px 16px;cursor:pointer;transition:transform .08s,background .15s}
button.b:hover{background:var(--acc2)}button.b:active{transform:scale(.97)}
button.b.g{background:var(--s2);color:var(--fg);border-color:var(--l2)}button.b.g:hover{border-color:var(--acc)}button.b:disabled{opacity:.5}
button.w{width:100%;min-height:46px;margin-top:10px}
.row{display:flex;gap:8px}input{flex:1;min-width:0;background:var(--s2);border:1px solid var(--l2);color:var(--fg);border-radius:12px;padding:10px 12px;font:500 14px Montserrat,system-ui}
input:focus{outline:none;border-color:var(--acc)}.hint{color:var(--mut);font-size:12.5px;margin-top:8px}
.alt{display:flex;justify-content:space-between;color:var(--mut);font-size:12px;margin-top:6px}
.alt a{color:var(--mut)}
.sheet{position:fixed;inset:0;z-index:10;background:var(--bg);overflow:auto;padding:24px 18px}
.center{min-height:100%;display:flex;flex-direction:column;justify-content:center;align-items:center;text-align:center;max-width:420px;margin:0 auto}
.biglogo{width:80px;height:80px;border-radius:22px;background:var(--acc);display:grid;place-items:center;margin-bottom:16px;box-shadow:0 14px 40px rgba(255,90,54,.28)}
.biglogo svg{width:44px;height:44px}
.center h2{font-size:23px;font-weight:800;margin:0 0 4px}.center p{color:var(--mut);margin:0 0 20px;font-size:13.5px}
.cap{font-size:11px;font-weight:800;letter-spacing:.14em;text-transform:uppercase;color:var(--acc);margin-bottom:6px}
.kod{flex:none;color:var(--fg);width:100%;font:800 32px/1 Montserrat,ui-monospace,monospace;letter-spacing:.4em;text-align:center;padding:16px 8px 16px calc(8px + .4em);border-radius:16px;border:1.5px solid var(--l2);background:var(--s1)}
.devname{display:inline-block;margin:0 0 18px;padding:6px 12px;border-radius:999px;background:var(--s1);border:1px solid var(--l2);font-size:12.5px;color:var(--mut)}
.kmsg{min-height:22px;margin-top:14px;font-size:13.5px;color:var(--mut)}
.seg{display:flex;gap:4px;padding:4px;background:var(--s2);border:1px solid var(--l2);border-radius:13px}
.seg button{flex:1;border:0;background:transparent;color:var(--mut);min-height:40px;border-radius:9px;font:700 13.5px Montserrat,system-ui;cursor:pointer}
.seg button.on{background:var(--acc);color:#fff}
.sw{display:flex;align-items:center;justify-content:space-between;gap:12px;cursor:pointer}
.sw b{font-weight:700}.sw small{display:block;color:var(--mut);font-size:12px;font-weight:500}
.tog{width:52px;height:30px;border-radius:999px;background:var(--s2);border:1px solid var(--l2);position:relative;flex:none}
.tog::after{content:'';position:absolute;top:3px;left:3px;width:22px;height:22px;border-radius:50%;background:var(--mut);transition:.18s}
.tog.on{background:var(--acc);border-color:var(--acc)}.tog.on::after{left:25px;background:#fff}
.shead{display:flex;align-items:center;gap:12px;margin-bottom:18px}.shead h2{margin:0;font-size:20px;font-weight:800}
.langbtn{display:flex;align-items:center;gap:14px;text-align:left;width:100%;padding:16px;margin-top:10px;border-radius:16px;font-size:16px}
.langbtn .fl{width:34px;height:34px;border-radius:10px;background:var(--s1);display:grid;place-items:center;font-size:13px;font-weight:800;color:var(--acc);flex:none;border:1px solid var(--l2)}
.langbtn small{display:block;color:inherit;opacity:.75;font-weight:500;font-size:12px;margin-top:2px}
html[data-theme=light]{--bg:#f3f4f6;--s1:#fff;--s2:#f6f7f9;--ln:rgba(15,23,42,.09);--l2:rgba(15,23,42,.16);--fg:#101318;--mut:#565e6d;--ok:#16a34a;--bad:#dc2626}
.guncel{display:flex;align-items:center;gap:10px;background:var(--acc);color:#fff;border-radius:12px;padding:11px 14px;margin-bottom:14px;font-weight:700;font-size:13px;cursor:pointer}
.panelsheet{padding:0;display:flex;flex-direction:column;overflow:hidden}
.pbar{display:flex;align-items:center;gap:12px;padding:8px 12px;background:var(--s1);border-bottom:1px solid var(--ln);flex:none}
.pbar .logo{width:30px;height:30px;border-radius:9px}.pbar .logo svg{width:18px;height:18px}.pbar b{font-weight:800;font-size:15px}
#panelCerceve{flex:1;border:0;width:100%;background:var(--bg)}
</style></head><body><main>
<div class="guncel hidden" id="guncel"></div>
<div class="ust">
<a class="gh" href="__GITHUB__" target="_blank" rel="noopener">
<svg viewBox="0 0 16 16"><path d="M8 0c4.42 0 8 3.58 8 8a8.013 8.013 0 0 1-5.45 7.59c-.4.08-.55-.17-.55-.38 0-.27.01-1.13.01-2.2 0-.75-.25-1.23-.54-1.48 1.78-.2 3.65-.88 3.65-3.95 0-.88-.31-1.59-.82-2.15.08-.2.36-1.02-.08-2.12 0 0-.67-.22-2.2.82-.64-.18-1.32-.27-2-.27-.68 0-1.36.09-2 .27-1.53-1.03-2.2-.82-2.2-.82-.44 1.1-.16 1.92-.08 2.12-.51.56-.82 1.28-.82 2.15 0 3.06 1.86 3.75 3.64 3.95-.23.2-.44.55-.51 1.07-.46.21-1.61.55-2.33-.66-.15-.24-.6-.83-1.23-.82-.67.01-.27.38.01.53.34.19.73.9.82 1.13.16.45.68 1.31 2.69.94 0 .67.01 1.3.01 1.49 0 .21-.15.45-.55.38A7.995 7.995 0 0 1 0 8c0-4.42 3.58-8 8-8Z"/></svg>
<span data-t="gh"></span></a>
<button class="b g ayarb" id="ayarAc">⚙ <span data-t="ayarlar"></span></button>
</div>
<div id="serit"></div>
<div class="marka"><div class="logo"><svg viewBox="0 0 24 24"><path d="M3 9h11a3 3 0 1 0-3-3M3 13h15a3 3 0 1 1-3 3M3 17h6"/></svg></div><h1>GM AirGuard</h1></div>
<p class="sub" data-t="sub"></p>
<div class="card"><h2 data-t="cihazlar"></h2><div class="bar"><i id="prog"></i></div><div id="msg"></div><div id="list"></div>
<div style="margin-top:12px"><button class="b" id="tara" data-t="tara"></button></div></div>
<div class="card"><h2 data-t="elle"></h2><div class="row"><input id="ip" placeholder="192.168.1.50"><button class="b g" id="baglan" data-t="baglan"></button></div>
<div class="hint" data-t="elleIpucu"></div></div>
<div class="card"><h2 data-t="bulut"></h2><div class="row"><input id="bulut" placeholder="hava-monitor.web.app"><button class="b" id="bulutAc" data-t="ac2"></button></div>
<div class="hint" data-t="bulutIpucu"></div></div>
<div class="alt"><span>GM AirGuard __SURUM__ · Linux</span><a href="#" id="cikis" data-t="kapat"></a></div>
</main>

<div class="sheet hidden" id="dilEkrani"><div class="center">
<div class="biglogo"><svg viewBox="0 0 24 24"><path d="M3 9h11a3 3 0 1 0-3-3M3 13h15a3 3 0 1 1-3 3M3 17h6"/></svg></div>
<h2>GM AirGuard</h2><p>Dil seçin · Choose your language</p>
<button class="b langbtn" data-dil="tr"><span class="fl">TR</span><span>Türkçe<small>Uygulama Türkçe olsun</small></span></button>
<button class="b g langbtn" data-dil="en"><span class="fl">EN</span><span>English<small>Use the app in English</small></span></button>
<p class="hint" style="margin-top:18px">Ayarlardan değiştirilebilir · You can change it in Settings</p>
</div></div>

<div class="sheet hidden" id="kodEkrani"><div class="center">
<div class="biglogo"><svg viewBox="0 0 24 24"><rect x="5" y="10" width="14" height="10" rx="2.5"/><path d="M8 10V7a4 4 0 0 1 8 0v3"/></svg></div>
<div class="cap" data-t="kodCap"></div><h2 data-t="kodBaslik"></h2><p data-t="kodAcik"></p>
<span class="devname" id="kodCihaz"></span>
<input class="kod" id="kodIn" inputmode="numeric" autocomplete="one-time-code" maxlength="6" placeholder="––––––">
<button class="b w" id="kodBtn" data-t="dogrula"></button>
<button class="b g w" id="kodYeni" data-t="yeniKod"></button>
<div class="kmsg" id="kodMsg"></div>
<a href="#" id="kodIptal" style="color:var(--mut);margin-top:10px" data-t="vazgec"></a>
</div></div>

<div class="sheet hidden" id="ayarEkrani"><div style="max-width:520px;margin:0 auto">
<div class="shead"><button class="b g" id="ayarKapat">‹</button><h2 data-t="ayarlar"></h2></div>
<div class="card"><h2 data-t="dil"></h2><div class="seg" id="dilSeg"><button data-l="tr">Türkçe</button><button data-l="en">English</button></div><div class="hint" data-t="dilIpucu"></div></div>
<div class="card"><h2 data-t="tema"></h2><div class="seg" id="temaSeg"><button data-th="auto" data-t="sistem"></button><button data-th="dark" data-t="karanlik"></button><button data-th="light" data-t="aydinlik"></button></div><div class="hint" data-t="temaIpucu"></div></div>
<div class="card"><div class="sw" id="sesSw"><div><b data-t="sesler"></b><small data-t="seslerIpucu"></small></div><span class="tog" id="sesTog"></span></div></div>
<div class="card"><h2 data-t="guvenlik"></h2><button class="b g w" id="unut" data-t="unut"></button><div class="hint" data-t="unutIpucu"></div><div class="hint" id="unutMsg"></div></div>
</div></div>

<div class="sheet panelsheet hidden" id="panelEkrani">
<div class="pbar"><button class="b g" id="panelGeri">‹ <span data-t="geri"></span></button>
<div class="logo"><svg viewBox="0 0 24 24"><path d="M3 9h11a3 3 0 1 0-3-3M3 13h15a3 3 0 1 1-3 3M3 17h6"/></svg></div><b id="panelBaslik"></b></div>
<iframe id="panelCerceve" title="GM AirGuard"></iframe>
</div>

<script>
var L={
tr:{gh:"Geleceğin Mühendisleri'nin GitHub adresini ziyaret edebilirsiniz",ayarlar:"Ayarlar",sub:"Yerel ağdaki cihazı bulun ve paneli açın · Linux",cihazlar:"Cihazlar",tara:"Ağı tara",hazir:"Hazır.",elle:"Elle bağlan",baglan:"Bağlan",
elleIpucu:"Kurulum modunda (GasMon-Setup ağına bağlıyken) adres: 192.168.4.1. IP adresi cihazın ekranında da görünür.",bulut:"İnternetten (bulut)",ac2:"Aç",bulutIpucu:"Evden uzaktayken kullanın.",kapat:"Uygulamayı kapat",
izlemeYok:"Durum izleme: bir cihaz paneli açıldığında başlar",ulasilamiyor:"⚠ Cihaza ulaşılamıyor: ",temiz:"Hava temiz",izleniyor:"Durum izleniyor",gordum:"Gördüm",tehlikeUst:"🚨 TEHLİKE – ",dikkatUst:"⚠️ DİKKAT – ",
taraniyor:"Ağ taranıyor… ",bulundu:" cihaz bulundu. Açmak için tıklayın.",yok:"Yerel ağda cihaz yok. Evden uzaktaysanız bulut panelini kullanın.",agYok:"Ağ bağlantısı bulunamadı.",acBtn:"Aç ›",
baglaniyor:"Bağlanılıyor: ",kapandi:"Uygulama kapatıldı.",kapandiB:"GM AirGuard kapatıldı",kapandiA:"Bu pencereyi kapatabilirsiniz.",gecti:"Tehlike geçti · ",tekrarTemiz:"Hava tekrar temiz.",
kodCap:"İki aşamalı doğrulama",kodBaslik:"Cihaz kodunu girin",kodAcik:"Cihazın ekranında 6 haneli bir kod belirdi. Kod 2 dakika geçerlidir.",dogrula:"Doğrula",yeniKod:"Yeni kod iste",vazgec:"Vazgeç",
kodIsteniyor:"Kod isteniyor…",kodEkranda:"Kod cihaz ekranında gösteriliyor.",dogrulaniyor:"Doğrulanıyor…",eslesti:"Eşleşti! Panel açılıyor…",kod6:"Kod 6 haneli olmalı.",
yanlis:"Kod yanlış. Kalan deneme: ",kilit1:"Çok fazla yanlış deneme. ",kilit2:" sn sonra yeniden deneyin.",sureDoldu:"Kodun süresi doldu. Yeni kod isteyin.",ulasilamadi:"Cihaza ulaşılamadı.",
dil:"Dil",dilIpucu:"Cihaz paneli de seçilen dilde açılır.",sesler:"Buton sesleri",seslerIpucu:"Tıklamalarda kısa ses çalar.",guvenlik:"Güvenlik",unut:"Eşleşmiş cihazları unut",
unutIpucu:"Bir sonraki bağlantıda cihaz ekranındaki kod yeniden sorulur. Tarayıcınızdaki oturum çerezi tarayıcı kapanana kadar kalabilir.",unutuldu:"Eşleşmeler silindi.",tema:"Tema",sistem:"Sistem",karanlik:"Karanlık",aydinlik:"Aydınlık",temaIpucu:"Cihaz paneli de bu temayla açılır.",geri:"Geri",yeniSurum:"Yeni sürüm var (v{v}), indirmek için tıklayın"},
en:{gh:"Visit the Geleceğin Mühendisleri GitHub page",ayarlar:"Settings",sub:"Find the device on your local network and open its dashboard · Linux",cihazlar:"Devices",tara:"Scan network",hazir:"Ready.",elle:"Connect manually",baglan:"Connect",
elleIpucu:"In setup mode (joined to the GasMon-Setup network) the address is 192.168.4.1. The IP address is also shown on the device screen.",bulut:"Over the internet (cloud)",ac2:"Open",bulutIpucu:"Use this when you are away from home.",kapat:"Quit the app",
izlemeYok:"Status monitoring starts when a device dashboard is opened",ulasilamiyor:"⚠ Cannot reach the device: ",temiz:"Air is clean",izleniyor:"Monitoring",gordum:"Got it",tehlikeUst:"🚨 DANGER – ",dikkatUst:"⚠️ CAUTION – ",
taraniyor:"Scanning network… ",bulundu:" device(s) found. Click to open.",yok:"No device on the local network. When away from home, use the cloud dashboard.",agYok:"No network connection found.",acBtn:"Open ›",
baglaniyor:"Connecting: ",kapandi:"The app has been closed.",kapandiB:"GM AirGuard has been closed",kapandiA:"You can close this window.",gecti:"Danger over · ",tekrarTemiz:"The air is clean again.",
kodCap:"Two-step verification",kodBaslik:"Enter the device code",kodAcik:"A 6-digit code has appeared on the device screen. It is valid for 2 minutes.",dogrula:"Verify",yeniKod:"Request a new code",vazgec:"Cancel",
kodIsteniyor:"Requesting a code…",kodEkranda:"The code is shown on the device screen.",dogrulaniyor:"Verifying…",eslesti:"Paired! Opening the dashboard…",kod6:"The code must be 6 digits.",
yanlis:"Wrong code. Attempts left: ",kilit1:"Too many wrong attempts. Try again in ",kilit2:" s.",sureDoldu:"The code has expired. Request a new one.",ulasilamadi:"Could not reach the device.",
dil:"Language",dilIpucu:"The device dashboard also opens in the selected language.",sesler:"Button sounds",seslerIpucu:"Plays a short sound when you click.",guvenlik:"Security",unut:"Forget paired devices",
unutIpucu:"The code on the device screen will be asked again on the next connection. The session cookie in your browser may remain until the browser is closed.",unutuldu:"Pairings removed.",tema:"Theme",sistem:"System",karanlik:"Dark",aydinlik:"Light",temaIpucu:"The device dashboard also opens with this theme.",geri:"Back",yeniSurum:"A new version is available (v{v}). Click to download"}
};
var $=function(i){return document.getElementById(i)};var tema='auto',dl='tr',sesAcik=true,asil=document.title,onceki=null,susturuldu=-1,sesT=null,basT=null,ac=null,kodHost=null,sonIz='';
function T(k){return (L[dl]&&L[dl][k])||L.tr[k]||k}
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return{'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]})}
function post(u,o){return fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o||{})}).then(function(r){return r.json()})}
function msg(t,e){$('msg').textContent=t;$('msg').className=e?'err':''}
function uygula(){document.documentElement.lang=dl;Array.prototype.forEach.call(document.querySelectorAll('[data-t]'),function(e){e.textContent=T(e.getAttribute('data-t'))});
 Array.prototype.forEach.call(document.querySelectorAll('#dilSeg button'),function(b){b.className=b.getAttribute('data-l')===dl?'on':''});sonIz='';temaUygula();}
function aydinlikMi(){return tema==='light'||(tema==='auto'&&!!(window.matchMedia&&matchMedia('(prefers-color-scheme: light)').matches))}
function temaUygula(){document.documentElement.setAttribute('data-theme',aydinlikMi()?'light':'dark');
 Array.prototype.forEach.call(document.querySelectorAll('#temaSeg button'),function(b){b.className=b.getAttribute('data-th')===tema?'on':''})}
// ---- panel uygulamanın içinde (iframe)
function panelAc(url,baslik){$('panelBaslik').textContent=baslik||'';$('panelCerceve').src=url+(url.indexOf('?')<0?'?':'&')+'theme='+(aydinlikMi()?'light':'dark');$('panelEkrani').classList.remove('hidden')}
function panelKapat(){$('panelEkrani').classList.add('hidden');$('panelCerceve').src='about:blank'}
// Buton sesleri (Epidemic Sound, programın yanındaki sesler/ klasörü; yoksa sessiz)
var SES={};['tik','onay','basari','hata'].forEach(function(a){var s=new Audio('/ses/'+a+'.wav');s.preload='auto';s.onerror=function(){if(SES[a]===s)delete SES[a]};SES[a]=s});
function cal(a){if(!sesAcik)return;var s=SES[a]||SES.tik;try{var c=s.cloneNode();c.volume=.8;c.play().catch(function(){})}catch(e){}}
document.addEventListener('click',function(e){var t=e.target.closest&&e.target.closest('button,.dev,a,.sw');if(t&&!t.hasAttribute('data-sessiz'))cal('tik')},true);
window.addEventListener('message',function(e){if(e.data==='gm-tik'&&e.source===$('panelCerceve').contentWindow)cal('tik')});
// Tehlike alarmı (sentez bip)
function sesBag(){try{if(!ac)ac=new(window.AudioContext||window.webkitAudioContext)();if(ac.state==='suspended')ac.resume()}catch(e){}return ac}
function bip(f,d,b){var c=sesBag();if(!c)return;var o=c.createOscillator(),g=c.createGain();o.type='square';o.frequency.value=f;g.gain.setValueAtTime(.0001,c.currentTime+b);g.gain.exponentialRampToValueAtTime(.25,c.currentTime+b+.02);g.gain.exponentialRampToValueAtTime(.0001,c.currentTime+b+d);o.connect(g).connect(c.destination);o.start(c.currentTime+b);o.stop(c.currentTime+b+d+.05)}
function alarm(s){if(s>=2){[0,.25,.5].forEach(function(t){bip(1760,.18,t)})}else if(s==1){bip(880,.25,0);bip(660,.3,.3)}}
document.addEventListener('click',function(){sesBag();try{if('Notification'in window&&Notification.permission==='default')Notification.requestPermission()}catch(e){}},{once:true});
function serit(iz){var e=$('serit');clearInterval(sesT);clearInterval(basT);document.title=asil;
 if(!iz.host){e.className='';e.textContent=T('izlemeYok');return}
 if(iz.ulasilamiyor){e.className='';e.textContent=T('ulasilamiyor')+iz.host;return}
 var s=iz.seviye,ad=iz.ad||iz.host;
 if(s==0){e.className='temiz';e.innerHTML='<span class="ik">●</span><div><b>'+esc(ad)+': '+esc(T('temiz'))+'</b><span>'+esc(T('izleniyor'))+'</span></div>';return}
 e.className=s>=2?'alarm':'uyari';
 e.innerHTML='<span class="ik">'+(s>=2?'🚨':'⚠️')+'</span><div><b>'+esc(iz.baslik)+' – '+esc(ad)+'</b><span>'+esc(iz.metin)+'</span></div>'+(susturuldu>=s?'':'<button>'+esc(T('gordum'))+'</button>');
 var b=e.querySelector('button');if(b)b.onclick=function(){susturuldu=s;serit(iz)};
 if(susturuldu<s){alarm(s);sesT=setInterval(function(){alarm(s)},s>=2?2500:15000)}
 var ust=(s>=2?T('tehlikeUst'):T('dikkatUst'))+ad,a=false;document.title=ust;basT=setInterval(function(){a=!a;document.title=a?asil:ust},1000)}
function yenile(){fetch('/api/durum').then(function(r){return r.json()}).then(function(d){
 if(d.dil&&d.dil!==dl){dl=d.dil;uygula()}sesAcik=d.ses!==false;
 if(d.tema&&d.tema!==tema){tema=d.tema;temaUygula()}
 if(d.yeni_surum){$('guncel').textContent='\u2B07  '+T('yeniSurum').replace('{v}',d.yeni_surum);$('guncel').classList.remove('hidden')}
 if(d.oto_panel&&d.oto_panel.panel)panelAc(d.oto_panel.panel,d.oto_panel.ad);
 var t=d.tarama;if(t.toplam){$('prog').style.width=Math.round(t.n*100/t.toplam)+'%'}
 if(t.calisiyor)msg(T('taraniyor')+t.n+'/'+t.toplam);else if(t.toplam&&!kodHost&&!$('msg').dataset.k){$('tara').disabled=false;
  msg(t.cihazlar.length?t.cihazlar.length+T('bulundu'):(t.ag_sayisi?T('yok'):T('agYok')))}
 $('list').innerHTML=t.cihazlar.map(function(c){return '<div class="dev" data-h="'+esc(c.host)+'"><span class="dot s'+c.seviye+'"></span><div><b>'+esc(c.ad)+'</b><small>'+esc(c.host)+' · v'+esc(c.fw)+'</small></div><span class="go">'+esc(T('acBtn'))+'</span></div>'}).join('');
 Array.prototype.forEach.call(document.querySelectorAll('.dev'),function(el){el.onclick=function(){baglan(el.getAttribute('data-h'))}});
 var iz=d.izleme,k=JSON.stringify([iz.host,iz.seviye,iz.ulasilamiyor,iz.ad,dl]);
 if(k!==sonIz){if(onceki!==null&&iz.seviye>onceki)susturuldu=-1;
  if(iz.host&&!iz.ulasilamiyor&&onceki!==null&&iz.seviye!==onceki&&'Notification'in window&&Notification.permission==='granted'){try{new Notification(iz.seviye?iz.baslik+' – '+(iz.ad||iz.host):T('gecti')+(iz.ad||iz.host),{body:iz.seviye?iz.metin:T('tekrarTemiz')})}catch(e){}}
  if(!iz.ulasilamiyor)onceki=iz.seviye;sonIz=k;serit(iz)}
 if(!$('bulut').value&&d.bulut)$('bulut').value=d.bulut;if(!$('ip').value&&d.son_host)$('ip').value=d.son_host;
}).catch(function(){msg(T('kapandi'))})}
// ---- bağlanma: önce eşleşme denetlenir, gerekirse cihaz ekranındaki kod sorulur
function sabitMsg(t,e){msg(t,e);$('msg').dataset.k='1';setTimeout(function(){delete $('msg').dataset.k},6000)}
function baglan(h){sabitMsg(T('baglaniyor')+h+' …');post('/api/ac',{host:h}).then(function(r){
 if(r.durum==='need'){kodAc(h);return}if(!r.tamam)cal('hata');sabitMsg(r.mesaj,!r.tamam);if(r.panel)panelAc(r.panel,r.ad)})}
function kmsg(t,c){$('kodMsg').textContent=t;$('kodMsg').className='kmsg'+(c?' '+c:'')}
function kodAc(h){kodHost=h;$('kodCihaz').textContent=h;$('kodIn').value='';kmsg('');$('kodEkrani').classList.remove('hidden');kodIste();setTimeout(function(){$('kodIn').focus()},200)}
function kodKapat(){kodHost=null;$('kodEkrani').classList.add('hidden')}
function kodIste(){if(!kodHost)return;kmsg(T('kodIsteniyor'));post('/api/kod-iste',{host:kodHost}).then(function(r){
 if(r.kod===200)kmsg(T('kodEkranda'));else if(r.kod===429){cal('hata');kmsg(T('kilit1')+((r.yanit||{}).wait||60)+T('kilit2'),'err')}else{cal('hata');kmsg(T('ulasilamadi'),'err')}})}
function kodDogrula(){var k=$('kodIn').value.replace(/\D/g,'');if(k.length!==6){cal('hata');kmsg(T('kod6'),'err');return}
 if($('kodBtn').disabled)return;$('kodBtn').disabled=true;kmsg(T('dogrulaniyor'));
 post('/api/kod-dogrula',{host:kodHost,kod:k}).then(function(r){$('kodBtn').disabled=false;if(!kodHost)return;var j=r.yanit;
  if(!j){cal('hata');kmsg(T('ulasilamadi'),'err');return}
  if(j.ok){cal('basari');kmsg(T('eslesti'),'okm');var h=kodHost;setTimeout(function(){kodKapat();baglan(h)},700);return}
  cal('hata');$('kodIn').value='';
  if(j.err==='wrong')kmsg(T('yanlis')+j.left,'err');else if(j.err==='locked')kmsg(T('kilit1')+j.wait+T('kilit2'),'err');else kmsg(T('sureDoldu'),'err')})}
$('kodBtn').setAttribute('data-sessiz','1');$('kodBtn').onclick=function(){cal('onay');kodDogrula()};
$('kodYeni').onclick=kodIste;$('kodIptal').onclick=function(e){e.preventDefault();kodKapat()};
$('kodIn').addEventListener('input',function(){this.value=this.value.replace(/\D/g,'').slice(0,6);if(this.value.length===6)kodDogrula()});
// ---- dil ve ayarlar
function dilYap(x){dl=x;uygula();post('/api/ayar',{dil:x});cal('onay')}
Array.prototype.forEach.call(document.querySelectorAll('[data-dil]'),function(b){b.setAttribute('data-sessiz','1');b.onclick=function(){dilYap(b.getAttribute('data-dil'));$('dilEkrani').classList.add('hidden');post('/api/tara')}});
Array.prototype.forEach.call(document.querySelectorAll('#dilSeg button'),function(b){b.setAttribute('data-sessiz','1');b.onclick=function(){if(b.getAttribute('data-l')!==dl)dilYap(b.getAttribute('data-l'))}});
function sesGoster(){$('sesTog').className='tog'+(sesAcik?' on':'')}
$('sesSw').onclick=function(){sesAcik=!sesAcik;sesGoster();post('/api/ayar',{ses:sesAcik});cal('tik')};
$('unut').onclick=function(){post('/api/eslesme-unut').then(function(){$('unutMsg').textContent=T('unutuldu');$('unutMsg').className='hint okm'})};
$('ayarAc').onclick=function(){sesGoster();$('unutMsg').textContent='';$('ayarEkrani').classList.remove('hidden')};
$('ayarKapat').onclick=function(){$('ayarEkrani').classList.add('hidden')};
document.addEventListener('keydown',function(e){if(e.key==='Escape'){$('ayarEkrani').classList.add('hidden');if(kodHost)kodKapat()}});
$('tara').onclick=function(){$('tara').disabled=true;post('/api/tara')};
$('baglan').onclick=function(){var h=$('ip').value.trim().replace(/^https?:\/\//,'').replace(/\/.*$/,'');if(h)baglan(h)};
$('ip').onkeydown=function(e){if(e.key==='Enter')$('baglan').click()};
$('bulutAc').onclick=function(){var u=$('bulut').value.trim();if(u)post('/api/bulut',{url:u}).then(function(r){sabitMsg(r.mesaj);if(r.panel)panelAc(r.panel,r.ad)})};
$('panelGeri').onclick=panelKapat;
$('guncel').onclick=function(){post('/api/indir')};
Array.prototype.forEach.call(document.querySelectorAll('#temaSeg button'),function(b){b.setAttribute('data-sessiz','1');b.onclick=function(){var x=b.getAttribute('data-th');if(x===tema)return;tema=x;temaUygula();post('/api/ayar',{tema:x});cal('onay')}});
try{matchMedia('(prefers-color-scheme: light)').addEventListener('change',temaUygula)}catch(e){}
$('cikis').onclick=function(e){e.preventDefault();post('/api/cikis').then(function(){document.body.innerHTML='<main><h1>'+esc(T('kapandiB'))+'</h1><p class="sub">'+esc(T('kapandiA'))+'</p></main>'})};
dl='__DIL__'==='en'?'en':'tr';uygula();msg(T('hazir'));
if('__DIL_SECILDI__'!=='1')$('dilEkrani').classList.remove('hidden');   // ilk açılış: önce dil
yenile();setInterval(yenile,2000);
</script></body></html>"""


class Uygulama:
    def __init__(self):
        self.tarayici = Tarayici()
        self.izleyici = Izleyici()
        self.sunucu = None
        self.vekil = PanelVekili()
        self.oto_panel = None      # açılışta kendiliğinden açılan panel (sayfa ilk yoklamada alır)
        self.yeni_surum = None
        threading.Thread(target=self._surum_denetle, daemon=True).start()

    def _surum_denetle(self):
        v = guncelleme_denetle()
        if not v:
            return
        self.yeni_surum = v
        if shutil.which("notify-send"):
            try:
                subprocess.Popen(["notify-send", "-a", "GM AirGuard", "-i", "software-update-available",
                                  t("Yeni sürüm var, indir", "New version available, download it"),
                                  "GM AirGuard v" + v + t(" indirilebilir: ", " is available: ") + INDIR_ADRESI],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            except OSError:
                pass

    def ac(self, host):
        j = yokla(host, 4)
        if j is None:
            return {"tamam": False, "mesaj": t("Bu adreste cihaz yanıt vermedi: ", "No device answered at this address: ") + host}
        self.tarayici.ekle(host, j)
        ayar_yaz(son_host=host)
        durum = eslesme_durumu(host)
        if durum == "need":
            return {"tamam": False, "durum": "need"}
        if durum == "err":
            return {"tamam": False, "mesaj": t("Cihaza ulaşılamadı: ", "Could not reach the device: ") + host}
        self.izleyici.baslat(host)
        self.vekil.hedef = host
        url = "http://127.0.0.1:%d/?lang=%s" % (self.vekil.port, dil())
        return {"tamam": True, "panel": url, "ad": (j.get("name") or j.get("ad") or host) + "  ·  " + host,
                "mesaj": t("Panel açıldı, durum izleniyor: ", "Dashboard opened, monitoring: ") + host}

    def kod_iste(self, host):
        kod, j = cihaz_istegi(host, "/api/pair/start", {})
        return {"kod": kod, "yanit": j}

    def kod_dogrula(self, host, kod):
        k = re.sub(r"\D", "", str(kod))[:6]
        durum, j = cihaz_istegi(host, "/api/pair/verify", {"kod": k})
        if isinstance(j, dict) and j.get("ok") and isinstance(j.get("token"), str) and len(j["token"]) == 32:
            anahtar_kaydet(host, j["token"])
        return {"kod": durum, "yanit": j if isinstance(j, dict) else None}

    def bulut(self, url):
        if not url.startswith(("http://", "https://")):
            url = "https://" + url
        ayar_yaz(bulut=url)
        return {"tamam": True, "panel": url + ("&" if "?" in url else "?") + "lang=" + dil(), "ad": t("Bulut paneli", "Cloud dashboard"),
                "mesaj": t("Bulut paneli açıldı. Tehlike uyarılarını panel de gösterir.",
                           "Cloud dashboard opened. It shows danger alerts too.")}

    def durum(self):
        a = ayar_oku()
        tarama, izleme = self.tarayici.durum(), self.izleyici.durum()
        for c in tarama["cihazlar"]:   # izlenen cihazın noktası canlı durumu göstersin
            if c["host"] == izleme["host"] and not izleme["ulasilamiyor"]:
                c["seviye"] = izleme["seviye"]
        oto, self.oto_panel = self.oto_panel, None
        tema = a.get("tema") if a.get("tema") in ("dark", "light") else "auto"
        return {"tarama": tarama, "izleme": izleme, "dil": dil(), "ses": a.get("ses", True) is not False,
                "son_host": a.get("son_host", ""), "bulut": a.get("bulut", ""), "tema": tema,
                "yeni_surum": self.yeni_surum, "oto_panel": oto}


def dosya_oku(*yol):
    try:
        with open(os.path.join(KAYNAK, *yol), "rb") as f:
            return f.read()
    except OSError:
        return None


def isleyici_yap(uyg):
    class Isleyici(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _gonder(self, kod, govde, tur="application/json; charset=utf-8", onbellek=False):
            veri = govde if isinstance(govde, bytes) else json.dumps(govde, ensure_ascii=False).encode("utf-8")
            self.send_response(kod)
            self.send_header("Content-Type", tur)
            self.send_header("Content-Length", str(len(veri)))
            self.send_header("Cache-Control", "max-age=86400" if onbellek else "no-store")
            self.end_headers()
            self.wfile.write(veri)

        def _yerel_mi(self):
            # Yalnızca bu bilgisayardaki sayfa kullanabilsin (başka sitelerin istekleri reddedilir)
            kaynak = self.headers.get("Origin") or ""
            return kaynak == "" or kaynak.startswith(("http://127.0.0.1:", "http://localhost:"))

        def do_GET(self):
            yol = self.path.split("?")[0]
            if yol == "/":
                a = ayar_oku()
                sayfa = (SAYFA.replace("__GITHUB__", GITHUB).replace("__SURUM__", SURUM)
                         .replace("__DIL__", dil()).replace("__DIL_SECILDI__", "1" if a.get("dil") in ("tr", "en") else "0"))
                self._gonder(200, sayfa.encode("utf-8"), "text/html; charset=utf-8")
            elif yol == "/api/durum":
                self._gonder(200, uyg.durum())
            elif yol == "/font/montserrat.ttf":
                v = dosya_oku("fonts", "Montserrat.ttf")
                self._gonder(200, v, "font/ttf", True) if v else self._gonder(404, {"hata": "yok"})
            elif yol.startswith("/ses/") and yol[5:-4] in SESLER and yol.endswith(".wav"):
                v = dosya_oku("sesler", yol[5:])
                self._gonder(200, v, "audio/wav", True) if v else self._gonder(404, {"hata": "yok"})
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
            host = str(veri.get("host", "")).strip()
            if self.path == "/api/tara":
                uyg.tarayici.baslat(ayar_oku().get("son_host"))
                self._gonder(200, {"tamam": True})
            elif self.path == "/api/ac":
                self._gonder(200, uyg.ac(host))
            elif self.path == "/api/kod-iste":
                self._gonder(200, uyg.kod_iste(host))
            elif self.path == "/api/kod-dogrula":
                self._gonder(200, uyg.kod_dogrula(host, veri.get("kod", "")))
            elif self.path == "/api/ayar":
                if veri.get("dil") in ("tr", "en"):
                    ayar_yaz(dil=veri["dil"])
                if isinstance(veri.get("ses"), bool):
                    ayar_yaz(ses=veri["ses"])
                if veri.get("tema") in ("auto", "dark", "light"):
                    ayar_yaz(tema=veri["tema"])
                self._gonder(200, {"tamam": True})
            elif self.path == "/api/eslesme-unut":
                ayar_yaz(eslesme={})
                self._gonder(200, {"tamam": True})
            elif self.path == "/api/bulut":
                self._gonder(200, uyg.bulut(str(veri.get("url", "")).strip()))
            elif self.path == "/api/indir":
                tarayicida_ac(INDIR_ADRESI)
                self._gonder(200, {"tamam": True})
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
    uyg.sunucu = ThreadingHTTPServer(("127.0.0.1", int(os.environ.get("HAVA_PORT", "0"))), isleyici_yap(uyg))
    port = uyg.sunucu.server_address[1]
    ayar_yaz(port=port)
    url = "http://127.0.0.1:%d/" % port
    print("GM AirGuard %s: %s  (Ctrl+C)" % (SURUM, url), flush=True)
    son = a.get("son_host")
    if a.get("dil") in ("tr", "en"):   # ilk açılışta tarama dil seçildikten sonra başlar
        if son and yokla(son, 2.5) and eslesme_durumu(son) == "ok":
            uyg.oto_panel = uyg.ac(son)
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
    print("GM AirGuard %s · %s %s" % (SURUM, host, t("izleniyor (Ctrl+C ile çıkış)", "monitoring (Ctrl+C to quit)")), flush=True)
    iz = Izleyici()
    iz.baslat(host)
    eski = None
    try:
        while True:
            time.sleep(4)
            d = iz.durum()
            satir = t("Cihaza ulaşılamıyor", "Cannot reach the device") if d["ulasilamiyor"] else "%s: %s" % (d["ad"] or host, d["baslik"])
            if satir != eski:
                print(time.strftime("%H:%M:%S"), satir, flush=True)
                eski = satir
    except KeyboardInterrupt:
        print()


def main():
    p = argparse.ArgumentParser(prog="hava-monitor", description="GM AirGuard - Linux")
    p.add_argument("--izle", metavar="ADRES", help="arayüz olmadan, terminalden izle / headless monitoring (192.168.1.50)")
    p.add_argument("--surum", action="store_true", help="sürümü yaz / print version")
    a = p.parse_args()
    if a.surum:
        print("GM AirGuard", SURUM)
    elif a.izle:
        terminalden_izle(a.izle)
    else:
        arayuz()


if __name__ == "__main__":
    main()
