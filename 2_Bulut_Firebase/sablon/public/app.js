// Hava Monitörü - bulut paneli
// Giriş -> cihaz listesi -> cihaz paneli. Panel, cihazın kendi yerel panelidir:
// şablon buradan, değerler ve tüm API çağrıları Firebase "tünel"i üzerinden cihazdan gelir.
import { initializeApp } from 'https://www.gstatic.com/firebasejs/10.14.1/firebase-app.js';
import { getAuth, onAuthStateChanged, signInWithEmailAndPassword, signOut, connectAuthEmulator }
  from 'https://www.gstatic.com/firebasejs/10.14.1/firebase-auth.js';
import { getDatabase, ref, onValue, push, set, remove, serverTimestamp, connectDatabaseEmulator }
  from 'https://www.gstatic.com/firebasejs/10.14.1/firebase-database.js';

const CFG = window.HAVA_CONFIG || {};
const app = initializeApp(CFG.firebase);
const auth = getAuth(app);
const db = getDatabase(app);
if (CFG.emulator) {
  connectAuthEmulator(auth, 'http://127.0.0.1:9099', { disableWarnings: true });
  connectDatabaseEmulator(db, '127.0.0.1', 9000);
}

const $ = (id) => document.getElementById(id);
const VIEWS = ['vLoading', 'vLogin', 'vList', 'vPanel'];
function show(v) { VIEWS.forEach((x) => $(x).classList.toggle('hidden', x !== v)); }
function esc(s) {
  return String(s == null ? '' : s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}

function hexToRgbFg(x) {
  const h = String(x || '').replace('#', '');
  if (h.length !== 6) return { rgb: '255,90,54', fg: '#ffffff' };
  const r = parseInt(h.slice(0, 2), 16), g = parseInt(h.slice(2, 4), 16), b = parseInt(h.slice(4, 6), 16);
  return { rgb: `${r},${g},${b}`, fg: (0.299 * r + 0.587 * g + 0.114 * b) / 255 > 0.58 ? '#071312' : '#ffffff' };
}
function applyCloudTheme(theme, acc, rgb, fg) {
  const r = theme === 'light' ? 'light' : 'dark';
  document.documentElement.setAttribute('data-theme', r);
  const mt = $('metaTheme');
  if (mt) mt.setAttribute('content', r === 'light' ? '#f3f4f6' : '#090a0c');
  const ds = document.documentElement.style;
  if (acc) {
    const m = rgb && fg ? { rgb, fg } : hexToRgbFg(acc);
    ds.setProperty('--acc', acc);
    ds.setProperty('--ar', m.rgb);
    ds.setProperty('--af', m.fg);
  } else {
    ['--acc', '--ar', '--af'].forEach((k) => ds.removeProperty(k));
  }
}
function syncSavedCloudTheme() {
  try {
    const t = localStorage.getItem('gm-theme') || 'auto';
    const r = t === 'auto' ? (window.matchMedia && matchMedia('(prefers-color-scheme: light)').matches ? 'light' : 'dark') : t;
    const a = localStorage.getItem('gm-vurgu') || '';
    applyCloudTheme(r, a);
  } catch (e) {}
}
syncSavedCloudTheme();
try {
  if (window.matchMedia) {
    matchMedia('(prefers-color-scheme: light)').addEventListener('change', () => {
      if ((localStorage.getItem('gm-theme') || 'auto') === 'auto') syncSavedCloudTheme();
    });
  }
} catch (e) {}
window.HAVA_THEME = applyCloudTheme;
if ($('pwToggle')) {
  $('pwToggle').addEventListener('click', () => {
    const p = $('pass');
    const showPw = p.type === 'password';
    p.type = showPw ? 'text' : 'password';
    $('pwToggle').textContent = showPw ? 'Gizle' : 'Göster';
  });
}

let offset = 0;
onValue(ref(db, '.info/serverTimeOffset'), (s) => { offset = s.val() || 0; });
const now = () => Date.now() + offset;
const ONLINE_MS = 90000;

// ------------------------------------------------------------------ giriş
const AUTH_ERR = {
  'auth/invalid-credential': 'E-posta veya şifre yanlış.',
  'auth/invalid-login-credentials': 'E-posta veya şifre yanlış.',
  'auth/wrong-password': 'E-posta veya şifre yanlış.',
  'auth/user-not-found': 'E-posta veya şifre yanlış.',
  'auth/invalid-email': 'E-posta adresi geçersiz.',
  'auth/too-many-requests': 'Çok fazla deneme yapıldı. Biraz bekleyip tekrar deneyin.',
  'auth/network-request-failed': 'İnternet bağlantısı yok.',
};
$('loginForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  bildirimIzniIste();
  $('loginErr').textContent = '';
  $('loginBtn').disabled = true;
  try {
    await signInWithEmailAndPassword(auth, $('email').value.trim(), $('pass').value);
  } catch (err) {
    $('loginErr').textContent = AUTH_ERR[err.code] || ('Giriş yapılamadı (' + (err.code || err.message) + ')');
  } finally {
    $('loginBtn').disabled = false;
  }
});
$('outBtn').addEventListener('click', () => { closePanel(); signOut(auth); });
$('backBtn').addEventListener('click', () => {
  if (history.state && history.state.cihaz) { history.back(); return; }
  closePanel(); showList();
});
window.addEventListener('popstate', () => {
  const id = new URLSearchParams(location.search).get('cihaz');
  if (id && devices[id]) { if (curId !== id) openDevice(id, true); }
  else if (curId) { closePanel(); showList(null, true); }
});

let listUnsub = null;
onAuthStateChanged(auth, (u) => {
  $('outBtn').classList.toggle('hidden', !u);
  // Android uygulaması kapalıyken de izleyebilsin diye oturumu uygulamaya ver (çıkışta sil)
  try {
    if (window.Hava && typeof window.Hava.bulutTakip === 'function') {
      window.Hava.bulutTakip(u ? JSON.stringify({ key: CFG.firebase.apiKey, db: CFG.firebase.databaseURL, rt: u.refreshToken }) : '');
    }
  } catch (e) {}
  if (!u) {
    if (listUnsub) { listUnsub(); listUnsub = null; }
    devices = {};
    hazir.clear();
    tehlikeKontrol(devices);   // çıkış yapıldı: uyarı şeridi ve sesi sussun
    closePanel();
    $('barTitle').textContent = 'Hava Monitörü';
    $('barSub').textContent = 'Bulut paneli';
    show('vLogin');
    return;
  }
  $('barSub').textContent = u.email;
  const want = new URLSearchParams(location.search).get('cihaz');
  showList(want);
});

// ------------------------------------------------------------------ cihaz listesi
let devices = {};
function showList(autoOpen, skipHistory) {
  show('vList');
  $('backBtn').classList.add('hidden');
  $('conn').classList.add('hidden');
  $('barTitle').textContent = 'Hava Monitörü';
  if (!skipHistory && !autoOpen) history.replaceState(null, '', location.pathname);
  if (listUnsub) return;
  listUnsub = onValue(ref(db, 'cihazlar'), (s) => {
    devices = s.val() || {};
    renderList();
    tehlikeKontrol(devices);
    if (!autoOpen) onHazirla();
    if (autoOpen && devices[autoOpen]) { const id = autoOpen; autoOpen = null; openDevice(id); }
  }, (err) => {
    listUnsub = null;
    $('devs').innerHTML = '';
    const yetkiYok = /permission/i.test((err.code || '') + ' ' + (err.message || ''));
    $('noDevs').innerHTML = yetkiYok
      ? '<h2>Bu hesabın erişim izni yok</h2><p class="mut"><b>' + esc(auth.currentUser && auth.currentUser.email) +
        '</b> hesabı cihazları görmeye yetkili değil. Hesap sahibi bilgisayarındaki <b>KULLANICI.bat</b> ile bu hesabı eklemeli ' +
        'ya da kurulumda belirlenen hesapla giriş yapın.</p>'
      : '<h2>Cihaz listesi okunamadı</h2><p class="mut">' + esc(err.code || err.message) + '</p>';
    $('noDevs').classList.remove('hidden');
    $('listInfo').textContent = '';
  });
}

function ago(ms) {
  const s = Math.max(0, Math.round(ms / 1000));
  if (s < 60) return s + ' sn önce';
  if (s < 3600) return Math.round(s / 60) + ' dk önce';
  if (s < 86400) return Math.round(s / 3600) + ' saat önce';
  return Math.round(s / 86400) + ' gün önce';
}

function renderList() {
  const ids = Object.keys(devices).sort((a, b) => (devices[a].ad || a).localeCompare(devices[b].ad || b));
  $('noDevs').classList.toggle('hidden', ids.length > 0);
  $('listInfo').textContent = ids.length ? ids.length + ' cihaz' : '';
  $('devs').innerHTML = ids.map((id) => {
    const d = devices[id] || {};
    const on = d.son && now() - d.son < ONLINE_MS;
    const durum = on ? (d.durum || 'Normal') : 'Çevrim dışı';
    return '<div class="card dev ' + (on ? 'on ' : '') + esc(d.durum) + '" data-id="' + esc(id) + '">' +
      '<div class="top"><span class="dot"></span><b>' + esc(d.ad || id) + '</b><span class="st">' + esc(durum) + '</span></div>' +
      '<div class="vals">' +
        '<div><span>' + (d.sicaklik != null ? esc(d.sicaklik) + '°C' : '--') + '</span>Sıcaklık</div>' +
        '<div><span>' + (d.nem != null ? '%' + esc(d.nem) : '--') + '</span>Nem</div>' +
        '<div><span>' + (d.di != null ? esc(d.di) : '--') + '</span>Tehlike</div>' +
      '</div>' +
      '<div class="meta">Son görülme: ' + (d.son ? ago(now() - d.son) : '-') + ' · v' + esc(d.fw || '?') + '</div></div>';
  }).join('');
  $('devs').querySelectorAll('.dev').forEach((el) => el.addEventListener('click', () => openDevice(el.dataset.id)));
}
setInterval(() => { if (!$('vList').classList.contains('hidden')) renderList(); }, 10000);

// ------------------------------------------------------------------ tünel
let curId = null;
let stats = { ok: 0, fail: 0, lastMs: 0 };
const inflight = new Map();

function tunnel(id, m, p, b, ct, timeoutMs) {
  m = (m || 'GET').toUpperCase();
  const k = id + ' ' + m + ' ' + p;   // cihaz kimliği de anahtarda: başka cihazın yanıtı kullanılmasın
  if (m === 'GET' && inflight.has(k)) return inflight.get(k);
  const pr = new Promise((resolve, reject) => {
    const qref = push(ref(db, 'tunel/' + id + '/q'));
    const rref = ref(db, 'tunel/' + id + '/r/' + qref.key);
    const t0 = performance.now();
    let done = false;
    let unsub = () => {};
    const finish = (ok, val) => {
      if (done) return;
      done = true;
      clearTimeout(timer);
      unsub();
      const say = id === curId;   // başka cihazın ön isteği açık panelin durumunu değiştirmesin
      if (ok) { if (say) { stats.ok++; stats.lastMs = performance.now() - t0; } remove(rref).catch(() => {}); resolve(val); }
      else { if (say) stats.fail++; remove(qref).catch(() => {}); reject(val); }
      updateConn();
    };
    const timer = setTimeout(() => finish(false, new Error('Cihaz yanıt vermedi')), timeoutMs || 20000);
    unsub = onValue(rref, (s) => { const v = s.val(); if (v) finish(true, v); }, (err) => finish(false, err));
    set(qref, { m, p, b: b || '', ct: ct || '', ts: serverTimestamp() }).catch((err) => finish(false, err));
  });
  if (m === 'GET') {
    inflight.set(k, pr);
    const clear = () => inflight.delete(k);
    pr.then(clear, clear);
  }
  return pr;
}

function updateConn() {
  const c = $('conn');
  if (!curId) return;
  c.classList.remove('hidden');
  const recentFail = stats.fail > 0 && stats.fail >= stats.ok;
  c.classList.toggle('ok', !recentFail && stats.ok > 0);
  c.classList.toggle('bad', recentFail);
  $('connTxt').textContent = recentFail ? 'cihaz yanıt vermiyor' :
    (stats.ok ? 'bağlı · ' + (stats.lastMs / 1000).toFixed(1) + ' sn' : 'bağlanıyor');
  if (stats.ok + stats.fail > 20) { stats.ok = Math.round(stats.ok / 2); stats.fail = Math.round(stats.fail / 2); }
}

// ------------------------------------------------------------------ ön hazırlık
// Cihaz boştayken kuyruğa seyrek bakar. Liste açıkken cihaz ayarlarını önceden isteyip
// cihazı uyandırırız; karta dokunulunca panel beklemeden açılır.
const HAZIR_MS = 30000;          // önceden alınan ayarlar bu süre geçerli
const HAZIR_EN_COK = 12;         // liste açık unutulursa cihazı sürekli meşgul etme
const hazir = new Map();         // cihaz kimliği -> { t, pr }
let ilkDurum = null;             // panel açılırken ayarlarla birlikte istenen ilk /api/status
let hazirSayisi = 0;

function ayarIste(id) {
  const h = { t: performance.now(), pr: tunnel(id, 'GET', '/api/bulut-cfg', '', '', 30000) };
  hazir.set(id, h);
  h.pr.then((r) => { if (r.c !== 200 && hazir.get(id) === h) hazir.delete(id); },
    () => { if (hazir.get(id) === h) hazir.delete(id); });
  return h.pr;
}
function ayarAl(id) {
  const h = hazir.get(id);
  return h && performance.now() - h.t < HAZIR_MS ? h.pr : ayarIste(id);
}
function ilkDurumIste(id) {
  const i = { id, bitti: 0, pr: tunnel(id, 'GET', '/api/status', '', '') };
  const son = () => { i.bitti = performance.now(); };
  i.pr.then(son, son);
  ilkDurum = i;
}
function onHazirla() {
  if (document.hidden || curId || $('vList').classList.contains('hidden') || hazirSayisi >= HAZIR_EN_COK) return;
  const ids = Object.keys(devices).filter((id) => devices[id].son && now() - devices[id].son < ONLINE_MS).slice(0, 3)
    .filter((id) => !hazir.has(id) || performance.now() - hazir.get(id).t > HAZIR_MS - 5000);
  if (!ids.length) return;
  hazirSayisi++;
  template().catch(() => {});
  ids.forEach((id) => ayarIste(id).catch(() => {}));
}
setInterval(onHazirla, 5000);
document.addEventListener('visibilitychange', () => { if (!document.hidden) { hazirSayisi = 0; onHazirla(); } });

// iframe içindeki panel (shim.js) bu fonksiyonları kullanır
window.HAVA_TUNNEL = (m, p, b, ct) => {
  if (!curId) return Promise.reject(new Error('cihaz seçili değil'));
  if (String(m).toUpperCase() !== 'GET') { hazir.delete(curId); ilkDurum = null; }   // ayar değişti: eski kopyayı kullanma
  else if (p === '/api/status' && ilkDurum) {   // açılışta önceden istenen durum (bir kez kullanılır)
    const i = ilkDurum;
    ilkDurum = null;
    if (i.id === curId && (!i.bitti || performance.now() - i.bitti < 3000)) return i.pr;
  }
  return tunnel(curId, m, p, b, ct);
};
window.HAVA_NOTICE = (msg, isErr) => note(msg, isErr);
window.HAVA_REBOOTING = () => {
  note('Kaydedildi. Cihaz yeniden başlıyor; ısınma ve kalibrasyon yaklaşık 1 dakika sürer. Panel hazır olunca kendiliğinden yenilenecek.');
  const id = curId;
  const startedAt = now();
  const iv = setInterval(() => {
    const d = devices[id];
    if (curId !== id) { clearInterval(iv); return; }
    if (d && d.son && d.son > startedAt + 5000) { clearInterval(iv); openDevice(id); }
  }, 3000);
  setTimeout(() => clearInterval(iv), 300000);
};

let noteTimer = null;
function note(msg, isErr) {
  const n = $('note');
  n.className = 'note' + (isErr ? ' err' : '');
  n.innerHTML = '<span>' + esc(msg) + '</span><button aria-label="Kapat">×</button>';
  n.querySelector('button').onclick = () => n.classList.add('hidden');
  clearTimeout(noteTimer);
  noteTimer = setTimeout(() => n.classList.add('hidden'), 12000);
}

// ------------------------------------------------------------------ cihaz paneli
// Her açılış/kapanışta yeni çerçeve: aynı çerçeveyi yeniden doldurmak tarayıcı geçmişine
// kayıt ekliyor, "‹ Cihazlar" ve telefonun geri tuşu ikinci kullanımda çalışmıyordu.
function yeniCerceve(html) {
  const eski = $('frame');
  const f = eski.cloneNode(false);
  f.removeAttribute('srcdoc');
  f.classList.toggle('hidden', html == null);
  if (html != null) f.srcdoc = html;
  eski.replaceWith(f);
}
let tplCache = null;
async function template() {
  if (tplCache) return tplCache;
  const [h, c] = await Promise.all([
    fetch('panel/dash.html', { cache: 'no-cache' }).then((r) => r.text()),
    fetch('panel/app.css', { cache: 'no-cache' }).then((r) => r.text()),
  ]);
  tplCache = { h, c };
  return tplCache;
}

async function openDevice(id, fromPop) {
  curId = id;
  stats = { ok: 0, fail: 0, lastMs: 0 };
  const d = devices[id] || {};
  show('vPanel');
  $('note').classList.add('hidden');
  yeniCerceve(null);
  $('panelLoad').classList.remove('hidden');
  $('backBtn').classList.remove('hidden');
  $('barTitle').textContent = d.ad || id;
  if (!fromPop) {
    const qId = new URLSearchParams(location.search).get('cihaz');
    const target = '?cihaz=' + encodeURIComponent(id);
    if (qId !== id) history.pushState({ cihaz: id }, '', target);
    else history.replaceState({ cihaz: id }, '', target);
  }
  const on = d.son && now() - d.son < ONLINE_MS;
  $('panelLoadTxt').textContent = on ? 'Cihaza bağlanılıyor…' :
    'Cihaz şu an çevrim dışı görünüyor (son görülme: ' + (d.son ? ago(now() - d.son) : '-') + '). Yine de bağlanmaya çalışılıyor…';
  updateConn();
  try {
    ilkDurumIste(id);
    const [tpl, r] = await Promise.all([template(), ayarAl(id)]);
    if (curId !== id) return;
    if (r.c !== 200) throw new Error('Cihaz ayarları okunamadı (' + r.c + ')');
    const vals = JSON.parse(r.b);
    let html = tpl.h.replace(/\{\{([A-Z0-9]+)\}\}/g, (m, k) => (k === 'CSS' ? tpl.c : (k in vals ? esc(vals[k]) : '')));
    html = html.replace('<head>', '<head><script src="' + location.origin + '/shim.js"><\/script>');
    yeniCerceve(html);
    $('panelLoad').classList.add('hidden');
  } catch (err) {
    if (curId !== id) return;
    $('panelLoadTxt').innerHTML = esc('Cihaza ulaşılamadı: ' + (err.message || err)) +
      '<br><br><button class="btn" id="retryBtn">Tekrar dene</button>';
    $('retryBtn').onclick = () => openDevice(id);
  }
}

function closePanel() {
  curId = null;
  ilkDurum = null;
  hazirSayisi = 0;
  yeniCerceve(null);
  $('conn').classList.add('hidden');
}

// ------------------------------------------------------------------ tehlike uyarısı
// Cihaz durumu UYARI/ALARM olduğunda: ekranın üstünde renkli şerit, yanıp sönen
// sekme başlığı, sesli uyarı, titreşim ve bildirim. Android uygulamasında ayrıca
// telefonun kendi bildirimi (window.Hava.bildir) gönderilir.
const SEVIYE = { TEMIZ: 0, OK: 0, UYARI: 1, WARN: 1, ALARM: 2 };
const MESAJ = [
  { baslik: 'Hava temiz', metin: 'Ortam güvenli.' },
  { baslik: 'DİKKAT: Hava kirleniyor',
    metin: 'Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.' },
  { baslik: 'TEHLİKE: Gaz algılandı!',
    metin: 'Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187' },
];
const onceki = {};          // cihaz id -> son bilinen seviye
let onaylanan = {};          // cihaz id -> sesi susturulan seviye
let sesZamanlayici = null, baslikZamanlayici = null;
const asilBaslik = document.title;

function seviyeOf(d) {
  if (!d || !d.son || now() - d.son > ONLINE_MS) return 0;  // çevrim dışı cihaz uyarı üretmez
  return SEVIYE[String(d.durum || '').toUpperCase()] || 0;
}

function bildirimIzniIste() {
  try { if ('Notification' in window && Notification.permission === 'default') Notification.requestPermission(); } catch (e) {}
  sesBaglami();  // tarayıcılar sesi ancak bir dokunuştan sonra açar
}

let ac = null;
function sesBaglami() {
  try { if (!ac) ac = new (window.AudioContext || window.webkitAudioContext)(); if (ac.state === 'suspended') ac.resume(); } catch (e) {}
  return ac;
}
function bip(frekans, sure, bas) {
  const c = sesBaglami(); if (!c) return;
  const o = c.createOscillator(), g = c.createGain();
  o.type = 'square'; o.frequency.value = frekans;
  g.gain.setValueAtTime(0.0001, c.currentTime + bas);
  g.gain.exponentialRampToValueAtTime(0.25, c.currentTime + bas + 0.02);
  g.gain.exponentialRampToValueAtTime(0.0001, c.currentTime + bas + sure);
  o.connect(g).connect(c.destination); o.start(c.currentTime + bas); o.stop(c.currentTime + bas + sure + 0.05);
}
function sesCal(sev) {
  if (sev >= 2) { [0, 0.25, 0.5].forEach((t) => bip(1760, 0.18, t)); }
  else if (sev === 1) { bip(880, 0.25, 0); bip(660, 0.3, 0.3); }
}

function bildir(sev, ad, ust) {
  const m = MESAJ[sev];
  const T = (s) => (window.gmT ? window.gmT(s) : s); // i18n.js (İngilizce seçiliyse)
  const baslik = (sev === 0 ? T('Tehlike geçti') + ' · ' : '') + T(m.baslik) + ' – ' + ad;
  try {
    if (window.Hava && typeof window.Hava.bildir === 'function') window.Hava.bildir(sev, baslik, T(m.metin));
    else if ('Notification' in window && Notification.permission === 'granted') {
      new Notification(baslik, { body: T(m.metin), tag: 'hava-' + ust, renotify: true, requireInteraction: sev >= 2 });
    }
  } catch (e) {}
  try { if (navigator.vibrate && sev > 0) navigator.vibrate(sev >= 2 ? [400, 150, 400, 150, 400] : [250, 120, 250]); } catch (e) {}
}

function serit() {
  let el = document.getElementById('tehlikeSerit');
  if (!el) {
    el = document.createElement('div');
    el.id = 'tehlikeSerit';
    el.setAttribute('role', 'alert');
    document.body.prepend(el);
  }
  return el;
}

function tehlikeKontrol(list) {
  let enYuksek = 0, kim = [];
  Object.keys(list).forEach((id) => {
    const d = list[id] || {};
    // Çevrim dışı cihazın durumu bilinmiyor: "tehlike geçti" deme, son seviyeyi unutma
    if (!d.son || now() - d.son > ONLINE_MS) return;
    const sev = seviyeOf(d);
    const eski = onceki[id];
    onceki[id] = sev;
    if (sev > 0) {
      if (sev > enYuksek) { enYuksek = sev; kim = []; }
      if (sev === enYuksek) kim.push(d.ad || id);
    }
    if (eski === undefined) { if (sev > 0) { bildir(sev, d.ad || id, id); delete onaylanan[id]; } return; }
    if (sev > eski) { bildir(sev, d.ad || id, id); delete onaylanan[id]; }
    else if (sev === 0 && eski > 0) { bildir(0, d.ad || id, id); delete onaylanan[id]; }
  });
  goster(enYuksek, kim, list);
}

function goster(sev, kim, list) {
  const el = serit();
  clearInterval(sesZamanlayici); sesZamanlayici = null;
  clearInterval(baslikZamanlayici); baslikZamanlayici = null;
  document.title = asilBaslik;
  document.documentElement.classList.toggle('tehlike-var', sev > 0);
  if (sev === 0) { el.className = 'gizli'; el.innerHTML = ''; return; }
  const m = MESAJ[sev];
  const susturuldu = Object.keys(list).every((id) => seviyeOf(list[id]) < sev || onaylanan[id] >= sev);
  el.className = sev >= 2 ? 'alarm' : 'uyari';
  el.innerHTML = '<div class="ts-ikon">' + (sev >= 2 ? '🚨' : '⚠️') + '</div>' +
    '<div class="ts-yazi"><b>' + esc(m.baslik) + '</b><span>' + esc(kim.join(', ')) + ' · ' + esc(m.metin) + '</span></div>' +
    (susturuldu ? '' : '<button class="ts-btn" type="button">Gördüm</button>');
  const b = el.querySelector('.ts-btn');
  if (b) b.onclick = () => {
    Object.keys(list).forEach((id) => { const s = seviyeOf(list[id]); if (s > 0) onaylanan[id] = s; });
    goster(sev, kim, list);
  };
  if (!susturuldu) {
    sesCal(sev);
    sesZamanlayici = setInterval(() => sesCal(sev), sev >= 2 ? 2500 : 15000);
  }
  let ac2 = false;
  const ust = (sev >= 2 ? '🚨 TEHLİKE' : '⚠️ DİKKAT') + ' – ' + kim.join(', ');
  document.title = ust;
  baslikZamanlayici = setInterval(() => { ac2 = !ac2; document.title = ac2 ? asilBaslik : ust; }, 1000);
}
// Çevrim dışı olan cihazların uyarısı zamanla düşsün
setInterval(() => { if (Object.keys(devices).length) tehlikeKontrol(devices); }, 15000);
document.addEventListener('click', () => sesBaglami(), { once: true });

// Dil düğmesi (i18n.js: Türkçe / English, seçim bu tarayıcıda saklanır)
$('langBtn').textContent = window.GM_LANG === 'en' ? 'Türkçe' : 'English';
$('langBtn').addEventListener('click', () => { if (window.gmSetLang) window.gmSetLang(window.GM_LANG === 'en' ? 'tr' : 'en'); });

show('vLoading');
