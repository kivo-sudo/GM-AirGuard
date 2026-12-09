// Cihaz panelini (iframe) buluta bağlayan ara katman.
// Panelin fetch('/api/...') çağrıları ve form gönderimleri Firebase tüneline yönlendirilir.
(function () {
  window.HAVA_CLOUD = true;
  document.documentElement.classList.add('in-cloud');
  var P = window.parent;
  var ORIGIN = P.location.origin;
  // Güvenlik için yalnızca cihazla aynı ağdayken yapılabilen işlemler
  var LOCAL_ONLY = ['/update', '/setup', '/bulut', '/reset', '/api/scan', '/api/test-wifi'];
  var MSG_LOCAL = 'Bu işlem güvenlik nedeniyle yalnızca cihazla aynı Wi-Fi ağındayken yapılabilir (yerel panelden).';
  var origFetch = window.fetch.bind(window);

  function contentType(h) {
    if (!h) return '';
    if (typeof Headers !== 'undefined' && h instanceof Headers) return h.get('Content-Type') || '';
    for (var k in h) if (k.toLowerCase() === 'content-type') return h[k];
    return '';
  }

  window.fetch = function (input, opts) {
    opts = opts || {};
    var url = typeof input === 'string' ? input : (input && input.url) || '';
    if (/^https?:/i.test(url) && url.indexOf(ORIGIN) !== 0) return origFetch(input, opts);
    var u = new URL(url, ORIGIN);
    var m = (opts.method || 'GET').toUpperCase();
    if (LOCAL_ONLY.indexOf(u.pathname) >= 0) {
      P.HAVA_NOTICE(MSG_LOCAL, true);
      return Promise.reject(new Error('yalnızca yerel'));
    }
    var body = opts.body, ct = contentType(opts.headers);
    if (typeof URLSearchParams !== 'undefined' && body instanceof URLSearchParams) {
      body = body.toString(); ct = ct || 'application/x-www-form-urlencoded';
    } else if (typeof FormData !== 'undefined' && body instanceof FormData) {
      body = new URLSearchParams(body).toString(); ct = 'application/x-www-form-urlencoded';
    }
    return P.HAVA_TUNNEL(m, u.pathname + u.search, body == null ? '' : String(body), ct).then(function (r) {
      if (m === 'POST' && u.pathname === '/reboot' && (r.c || 200) < 400 && P.HAVA_REBOOTING) P.HAVA_REBOOTING();
      return new Response(r.b == null ? '' : r.b, { status: r.c || 200, headers: { 'Content-Type': r.t || 'text/plain' } });
    });
  };

  // Ayarlar formu: sayfa değiştirmek yerine tünelden gönder
  document.addEventListener('submit', function (e) {
    var f = e.target;
    e.preventDefault();
    var action = new URL(f.getAttribute('action') || '/', ORIGIN).pathname;
    if (action !== '/save') { P.HAVA_NOTICE(MSG_LOCAL, true); return; }
    var data = new URLSearchParams(new FormData(f)).toString();
    var ssidIn = f.querySelector('[name=ssid]');
    if (ssidIn && ssidIn.defaultValue !== ssidIn.value &&
        !confirm('WiFi ağını değiştiriyorsunuz. Yeni ağ bilgileri yanlışsa cihaz internete bağlanamaz ve bulut panelinden erişilemez. Devam edilsin mi?')) return;
    P.HAVA_NOTICE('Kaydediliyor…');
    P.HAVA_TUNNEL('POST', '/save', data, 'application/x-www-form-urlencoded')
      .then(function () { P.HAVA_REBOOTING(); })
      .catch(function () { P.HAVA_NOTICE('Kaydedilemedi: cihaz yanıt vermedi.', true); });
  }, true);

  // Bağlantılar: dış adresler yeni sekmede, cihaz içi sayfalar yalnızca yerelde
  document.addEventListener('click', function (e) {
    var a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
    if (!a) return;
    var href = a.getAttribute('href') || '';
    if (href.charAt(0) === '#') return;
    e.preventDefault();
    if (/^https?:/i.test(href)) { P.open(href, '_blank', 'noopener'); return; }
    P.HAVA_NOTICE(MSG_LOCAL, true);
  }, true);
})();
