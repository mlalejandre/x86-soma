// SOMA_984_PESTANAS: ventanas y pestanas de la misma web: window.open, opener, postMessage entre ellas, BroadcastChannel, el evento storage y
// document.hidden. La otra ventana es otra pagina con su propio JavaScript (web_ventanas.inc): aqui solo hay un mando a distancia.
(function (g) {
  'use strict';
  var W = g.__win, C = g.__clonado, U8 = g.Uint8Array, rawstr = g.__rawstr, rawbytes = g.__rawbytes, enc = g.__utf8enc, dec = g.__utf8dec, oye = g.__ventEv;
  delete g.__win; delete g.__ventEv; if (!W || !C || !oye) return;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var DE = function (m, n) { return new g.DOMException(m, n); };
  function empaca(d, t, nom, en) { var m = C.ser(d, t), s = caja(m.b, nom, en ? C.conPuertos(m, en) : m.j); C.separa(m); return s; }
  function caja(bufs, nom, j) {
    var l = bufs.map(function (b) { return new U8(b); }), p = [enc(JSON.stringify([nom || '', l.map(function (x) { return x.length; })]) + '\n')].concat(l, [enc(j)]), n = 0, o = 0; p.forEach(function (x) { n += x.length; });
    var r = new U8(n); p.forEach(function (x) { r.set(x, o); o += x.length; }); return rawstr(r);
  }
  C.sale(function (id, j, b) { W(1, id, caja(b, '', j), '*'); });      // SOMA_1322: lo de un puerto que cruzo a otra ventana o a un marco
  var texto = function (u) { return dec(u, false, true, 0); };
  function abre(s) { var u = rawbytes(s), i = u.indexOf(10), h = JSON.parse(texto(u.subarray(0, i))), b = []; i++; h[1].forEach(function (n) { b.push(u.slice(i, i + n).buffer); i += n; }); return { nom: h[0], bufs: b, txt: function () { return texto(u.subarray(i)); }, lee: function () { return C.des(texto(u.subarray(i)), b.map(function (x) { return x.slice(0); }), [], []); } }; }
  // ---- la otra ventana
  var vistas = new Map(), nada = function () {};
  function ventana(id) {
    var v = vistas.get(id); if (v) return v;
    var lugar = { assign: function (u) { W(5, id, String(u)); }, replace: function (u) { W(5, id, String(u)); }, reload: function () { var u = dir(); if (/^https?:/.test(u)) W(5, id, u.replace(/#.*/, '')); }, toString: function () { return dir(); } };
    var dir = function () { var u = W(6, id); if (u === null) throw DE("Blocked a frame with origin \"" + g.location.origin + "\" from accessing a cross-origin frame.", 'SecurityError'); return u; };
    Object.defineProperty(lugar, 'href', { get: dir, set: function (u) { W(5, id, String(u)); }, enumerable: true });
    ['origin', 'protocol', 'host', 'hostname', 'port', 'pathname', 'search', 'hash'].forEach(function (k) { Object.defineProperty(lugar, k, { get: function () { return new g.URL(dir())[k]; }, enumerable: true }); });
    v = { postMessage: function (d, o, t) { if (o && typeof o == 'object') { t = o.transfer; o = o.targetOrigin; } o = o === undefined ? '/' : String(o); if (o != '*' && o != '/') { try { new g.URL(o); } catch (e) { throw DE("Failed to execute 'postMessage' on 'Window': Invalid target origin '" + o + "' in a call to 'postMessage'.", 'SyntaxError'); } } W(1, id, empaca(d, t, '', 'v' + id), o); C.tras(); },
      close: function () { W(3, id); }, focus: function () { W(4, id); }, blur: nada, addEventListener: nada, removeEventListener: nada, opener: null, name: '', length: 0 };
    Object.defineProperty(v, 'closed', { get: function () { return W(2, id) === 1; }, enumerable: true });
    Object.defineProperty(v, 'location', { get: function () { return lugar; }, set: function (u) { W(5, id, String(u)); }, enumerable: true });
    v.window = v.self = v.top = v.parent = v.frames = v; Object.defineProperty(v, Symbol.toStringTag, { value: 'Window' }); vistas.set(id, v); return v;
  }
  hide(g, 'open', function open(u, n, f) {
    u = u === undefined || u === null ? '' : String(u); n = n === undefined ? '_blank' : String(n); f = f === undefined ? '' : String(f).toLowerCase();
    if (u) { try { u = new g.URL(u, g.document.baseURI || g.location.href).href; } catch (e) { throw DE("Failed to execute 'open' on 'Window': Unable to open a window with invalid URL '" + u + "'.", 'SyntaxError'); } }
    if (/^_(self|top|parent)$/i.test(n)) { if (u) g.location.href = u; return g; }
    var sola = /(^|[\s,])no(opener|referrer)(?!\s*=\s*(0|no|false))/.test(f), id = W(0, sola ? 1 : 0, u, n); return id && !sola ? ventana(id) : null;
  });
  // ---- SOMA_991: marcos (<iframe>): dentro, parent y top; fuera, contentWindow, frames y length
  var idp = W(10, 0), idt = W(11, 0), IF = g.HTMLIFrameElement && g.HTMLIFrameElement.prototype, D = g.document, MO = g.MutationObserver;   // el de verdad: la pagina puede poner el suyo
  if (idp) {
    var pa = ventana(idp), to = idt == idp ? pa : ventana(idt); pa.top = to; pa.parent = to; Object.defineProperty(pa, 'frames', { value: pa });
    ['parent', 'top'].forEach(function (k, i) { Object.defineProperty(g, k, { configurable: k == 'parent', enumerable: true, get: function () { return i ? to : pa; }, set: function () { } }); });
    Object.defineProperty(g, 'frameElement', { configurable: true, get: function () { return null; } });
  }
  // SOMA_1119: contentDocument de un marco del mismo sitio. Lo de dentro es otra pagina con su propio JavaScript, asi que lo que se da es una copia de su documento, al dia cada vez
  // que se pide (direccion, contenido y medidas: ajustar la altura del <iframe> a lo suyo). Lo que se escriba en la copia no llega al marco
  var copias = new Map(), copia = function (i) {
    var s = W(13, i), v = ventana(i); if (!s) return null; s = s.split(' ').map(Number); var c = copias.get(i); if (c && c.g == s[0]) { c.s = s; return c.d; }
    var h = W(14, i), d = new g.DOMParser().parseFromString(h || '', 'text/html'), u = v.location.href, m = { g: s[0], s: s, d: d }, pon = function (o, k, f) { Object.defineProperty(o, k, { configurable: true, get: f }); };
    ['URL', 'documentURI', 'baseURI'].forEach(function (k) { pon(d, k, function () { return u; }); }); Object.defineProperty(d, 'location', { configurable: true, get: function () { return v.location; }, set: function (x) { v.location = x; } });
    pon(d, 'defaultView', function () { return v; }); pon(d, 'readyState', function () { return ['loading', 'interactive', 'complete'][m.s[1]]; }); pon(d, 'referrer', function () { return g.location.href; }); pon(d, 'hidden', function () { return D.hidden; }); pon(d, 'visibilityState', function () { return D.visibilityState; });
    [d.documentElement, d.body].forEach(function (e, k) { if (!e) return; ['scrollHeight', 'offsetHeight', 'scrollWidth', 'offsetWidth', 'clientWidth', 'clientHeight'].forEach(function (n) { pon(e, n, function () { var q = m.s; return n == 'clientHeight' ? (k ? q[3] : q[5]) : /Height/.test(n) ? (n == 'scrollHeight' ? Math.max(q[3], k ? 0 : q[5]) : q[3]) : n == 'scrollWidth' ? Math.max(q[2], q[4]) : q[4]; }); }); });
    copias.set(i, m); return d;
  };
  // un marco vacio en el que un script escribe tiene su documento aqui (__md), hasta que se le manda a otra direccion por su nombre
  var aqui = function (el) { if (!el.__md) return false; var i = W(12, el), u = i ? W(6, i) : 'about:srcdoc'; return u === 'about:srcdoc' || u === ''; };
  // SOMA_1122: lo de la casa (Array, JSON, fetch, setTimeout...) tal como estaba antes de los scripts de la pagina: es lo que da la ventana de un marco del mismo
  // sitio. Hay quien crea uno solo para eso (metromadrid.es, lectores de pantalla en linea, medidores)
  var casa = Object.getOwnPropertyDescriptors(g); 'window self globalThis top parent frames document location name opener length closed frameElement event origin 0'.split(' ').forEach(function (k) { delete casa[k]; });
  var cc = casa.crypto; if (cc && cc.get) cc.get = cc.get.bind(g); casa = Object.defineProperties({}, casa);
  var deMarco = function (el) { var i = W(12, el); if (!i) return null; var v = ventana(i), P = W(6, i) === null ? Object.prototype : casa; if (Object.getPrototypeOf(v) !== P) Object.setPrototypeOf(v, P); if (v.parent === v) { v.parent = g; v.top = idp ? to : g; Object.defineProperty(v, 'document', { configurable: true, get: function () { return copia(i) || undefined; } }); Object.defineProperty(v, 'frameElement', { configurable: true, value: el }); try { v.name = el.getAttribute('name') || ''; } catch (e) { } } return v; };
  if (IF) {
    var cw = Object.getOwnPropertyDescriptor(IF, 'contentWindow'), blanco = function (el) { return !el.getAttribute('srcdoc') && /^\s*(about:blank.*|javascript:.*)?\s*$/i.test(el.getAttribute('src') || ''); };
    // el documento de un marco vacio: lo que un script escribe en el pasa a ser su srcdoc
    // SOMA_1039: un <script src> metido desde fuera corre en su copia, con otras variables: quien lo ha puesto no veria nunca lo que deja en contentWindow, y esperaba para siempre.
    // Se le dice que no ha cargado, como hace un bloqueador de anuncios: los reproductores siguen sin los anuncios
    var mudos = function (d) { [].forEach.call(d.querySelectorAll('script[src]'), function (s) { if (s.__mudo) return; hide(s, '__mudo', true); setTimeout(function () { s.dispatchEvent(new g.Event('error')); }, 0); }); };
    var doc = function (el) {
      if (el.__md) return el.__md; var raro = true, cab = function () { return raro ? '<!--soma-raro-->' : '<!DOCTYPE html>'; };      // SOMA_1124: sin <!doctype>, un marco vacio se maqueta como las webs de antes: height: 100% es el alto del marco (ine.es)
      var d = D.implementation.createHTMLDocument(''), b = null, pon = function (h) { el.setAttribute('srcdoc', h); }, w = cw && cw.get ? cw.get.call(el) : null;
      hide(d, 'open', function () { b = ''; return d; }); hide(d, 'write', function () { if (b === null) { b = ''; setTimeout(function () { if (b !== null) d.close(); }, 0); } b += [].join.call(arguments, ''); }); hide(d, 'writeln', function () { d.write([].join.call(arguments, '') + '\n'); });
      // SOMA_1039: sin guiones dentro, lo escrito esta ya en su documento al volver de close(), y el onload de su <body> se llama desde aqui, donde estan las funciones que le ha puesto la pagina
      hide(d, 'close', function () {
        if (b === null) return; var h = b; b = null; if (!w || /<script/i.test(h)) { pon(/<!doctype/i.test(h) ? h : '<!--soma-raro-->' + h); return; }
        var t = new g.DOMParser().parseFromString(h, 'text/html'), B = t.body, on = B && B.getAttribute('onload'); if (on) B.removeAttribute('onload');
        [t.head, B].forEach(function (x, i) { var y = i ? d.body : d.head; if (!x || !y) return; y.innerHTML = x.innerHTML; for (var k = 0; k < x.attributes.length; k++) y.setAttribute(x.attributes[k].name, x.attributes[k].value); });
        raro = !/^\s*(<!--[^]*?-->\s*)*<!doctype/i.test(h); pon(cab() + d.documentElement.outerHTML);
        if (on) try { g.Function('window', 'self', 'document', 'event', 'with (window) {' + on + '\n}').call(w, w, w, d, new g.Event('load')); } catch (e) { g.reportError ? g.reportError(e) : g.console.error(e); }
      }); Object.defineProperty(d, 'defaultView', { configurable: true, get: function () { return w; } }); var bl = { href: 'about:blank', protocol: 'about:', pathname: 'blank', origin: 'null', host: '', hostname: '', port: '', search: '', hash: '', assign: nada, replace: nada, reload: nada, toString: function () { return 'about:blank'; } }; Object.defineProperty(d, 'location', { configurable: true, get: function () { return bl; } }); ['URL', 'documentURI'].forEach(function (k) { Object.defineProperty(d, k, { configurable: true, get: function () { return 'about:blank'; } }); });
      var esp = false; new MO(function () { mudos(d); if (esp) return; esp = true; setTimeout(function () { esp = false; if (b === null) pon(cab() + d.documentElement.outerHTML); }, 0); }).observe(d.documentElement, { childList: true, subtree: true, attributes: true, characterData: true });
      Object.defineProperty(d, 'compatMode', { configurable: true, get: function () { return raro ? 'BackCompat' : 'CSS1Compat'; } });
      [[w, 'innerWidth', 'Width'], [w, 'innerHeight', 'Height'], [d.documentElement, 'clientWidth', 'Width'], [d.documentElement, 'clientHeight', 'Height']].forEach(function (x) { if (x[0]) Object.defineProperty(x[0], x[1], { configurable: true, get: function () { return el['client' + x[2]]; } }); });
      hide(el, '__md', d); if (w) { try { Object.defineProperty(w, 'document', { value: d, configurable: true, writable: true }); Object.defineProperty(w, 'name', { value: el.getAttribute('name') || '', configurable: true, writable: true, enumerable: true }); } catch (e) { } } return d;
    };
    Object.defineProperty(IF, 'contentWindow', { configurable: true, enumerable: true, get: function () { if (this.isConnected === false) return null; if (aqui(this)) { doc(this); return cw && cw.get ? cw.get.call(this) : null; } var v = deMarco(this); if (v) return v; v = cw && cw.get ? cw.get.call(this) : null; if (v && blanco(this)) doc(this); return v; } });
    Object.defineProperty(IF, 'contentDocument', { configurable: true, enumerable: true, get: function () { if (this.isConnected === false) return null; if (aqui(this)) return doc(this); var i = W(12, this); if (i) return copia(i); return blanco(this) ? doc(this) : null; } });
    hide(IF, 'getSVGDocument', function () { return null; });
    var todos = function () { return D.getElementsByTagName('iframe'); };
    Object.defineProperty(g, 'length', { configurable: true, get: function () { return todos().length; }, set: function (v) { Object.defineProperty(g, 'length', { value: v, writable: true, configurable: true }); } });
    for (var i = 0; i < 16; i++) (function (i) { Object.defineProperty(g, i, { configurable: true, get: function () { var e = todos()[i]; return e ? e.contentWindow : undefined; }, set: function (v) { Object.defineProperty(g, i, { value: v, writable: true, configurable: true }); } }); })(i);
  }
  var id0 = W(8, 0), abridor = id0 ? ventana(id0) : null;
  Object.defineProperty(g, 'opener', { configurable: true, enumerable: true, get: function () { return abridor; }, set: function (v) { abridor = v; } });
  Object.defineProperty(g, 'name', { configurable: true, enumerable: true, get: function () { return W(9, 0) || ''; }, set: function (v) { W(9, 0, String(v)); } });
  hide(g, 'close', function close() { W(3, 0); });
  // ---- BroadcastChannel
  var canales = [], lista = ['message', 'messageerror'];
  var suena = function (c, lee, o) { if (!c._x) c.dispatchEvent(new g.MessageEvent('message', { data: lee(), origin: o })); };
  class BroadcastChannel extends g.EventTarget {
    constructor(n) { super(); if (!arguments.length) throw new TypeError("Failed to construct 'BroadcastChannel': 1 argument required, but only 0 present."); hide(this, '_n', String(n)); hide(this, '_on', {}); canales.push(this); }
    get name() { return this._n; }
    postMessage(d) {
      var t = this; if (this._x) throw DE("Failed to execute 'postMessage' on 'BroadcastChannel': Channel is closed", 'InvalidStateError');
      var m = empaca(d, undefined, this._n), a = abre(m); canales.forEach(function (c) { if (c !== t && c._n === t._n) setTimeout(function () { suena(c, a.lee, g.location.origin); }, 0); }); W(7, 0, m);
    }
    close() { this._x = true; canales = canales.filter(function (c) { return c !== this; }, this); }
  }
  lista.forEach(function (k) { Object.defineProperty(BroadcastChannel.prototype, 'on' + k, { configurable: true, enumerable: true, get: function () { return this._on[k] || null; }, set: function (f) { this._on[k] = typeof f == 'function' ? f : null; } }); });
  Object.defineProperty(BroadcastChannel.prototype, Symbol.toStringTag, { value: 'BroadcastChannel', configurable: true }); hide(g, 'BroadcastChannel', BroadcastChannel);
  // ---- lo que llega de las demas
  oye(function (id, clase, a, b) {
    if (clase == 21) { var m = abre(a); C.recibe('v' + id, m.txt(), m.bufs, [], function (d, p) { g.dispatchEvent(new g.MessageEvent('message', { data: d, origin: b, source: ventana(id), ports: p })); }, g); }
    else if (clase == 22) { var c = abre(a); canales.slice().forEach(function (x) { if (x._n === c.nom) suena(x, c.lee, b); }); }
    else if (clase == 23) { var p = texto(rawbytes(a)).split('\0'), v = p.map(function (x) { return x && x[0] == x[0].toUpperCase() ? x.slice(1) : null; }), e = new g.StorageEvent('storage', { key: v[0], oldValue: v[1], newValue: v[2], url: g.location.href, storageArea: g.localStorage }); g.dispatchEvent(e); }
    else if (clase == 24) { g.document.dispatchEvent(new g.Event('visibilitychange', { bubbles: true })); g.dispatchEvent(new g.Event(a == '1' ? 'focus' : 'blur')); }
  });
})(this);
