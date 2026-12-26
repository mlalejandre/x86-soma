// SOMA_982: URL y URLSearchParams segun la norma (url.spec.whatwg.org). Antes no se codificaban los espacios ni los acentos, valian direcciones
// imposibles y no habia nombres con letras de otros alfabetos.
(function (g) {
  'use strict';
  if (!g.URL) return;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var nombre = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); Object.defineProperty(g, n, { value: C, writable: true, configurable: true, enumerable: false }); };
  var viejo = g.URL, resuelve = g.__resolve, ESP = { 'http:': '80', 'https:': '443', 'ws:': '80', 'wss:': '443', 'ftp:': '21', 'file:': '' };
  var esp = function (p) { return Object.prototype.hasOwnProperty.call(ESP, p); };
  var bien = function (s) { return s.isWellFormed && !s.isWellFormed() ? s.toWellFormed() : s; };
  var cod = function (s, re) { return re.test(s) ? bien(s).replace(re, function (c) { return c.length == 1 && c.charCodeAt(0) < 128 ? '%' + (c.charCodeAt(0) < 16 ? '0' : '') + c.charCodeAt(0).toString(16).toUpperCase() : encodeURIComponent(c); }) : s; };
  var NA = '[\\ud800-\\udbff][\\udc00-\\udfff]|[\\0-\\x1f\\x7f-\\uffff', R = function (x) { return new RegExp(NA + x + ']', 'g'); };
  var E_C0 = R(''), E_FRAG = R(' "<>`'), E_Q = R(' "#<>'), E_QE = R(' "#<>\''), E_CAM = R(' "#<>?^`{}'), E_USU = R(' "#<>?^`{}/:;=@\\[\\\\\\]|'), CON = R('');
  // ---- nombres de servidor
  function puny(s) {
    var l = Array.from(s, function (c) { return c.codePointAt(0); }), o = l.filter(function (c) { return c < 128; }), b = o.length, h = b, n = 128, d = 0, bias = 72, r = String.fromCharCode.apply(null, o) + (b ? '-' : '');
    var dig = function (x) { return String.fromCharCode(x < 26 ? x + 97 : x + 22); };
    while (h < l.length) {
      var m = Infinity; l.forEach(function (c) { if (c >= n && c < m) m = c; }); d += (m - n) * (h + 1); n = m;
      for (var c of l) {
        if (c < n) d++; else if (c == n) {
          for (var q = d, k = 36; ; k += 36) { var t = k <= bias ? 1 : k >= bias + 26 ? 26 : k - bias; if (q < t) break; r += dig(t + (q - t) % (36 - t)); q = Math.floor((q - t) / (36 - t)); }
          r += dig(q); d = h == b ? Math.floor(d / 700) : d >> 1; d += Math.floor(d / (h + 1)); for (k = 0; d > 455; k += 36) d = Math.floor(d / 35); bias = k + Math.floor(36 * d / (d + 38)); d = 0; h++;
        }
      }
      d++; n++;
    }
    return 'xn--' + r;
  }
  function ip4(h) {                                                        // null: no es una direccion; NaN: mala
    var p = h.split('.'); if (p.length > 1 && p[p.length - 1] === '') p.pop();
    if (!/^(\d+|0x[0-9a-f]*)$/.test(p[p.length - 1])) return null;
    if (p.length > 4) return NaN;
    var n = p.map(function (x) { return x === '' ? NaN : /^0x[0-9a-f]*$/.test(x) ? parseInt(x.slice(2) || '0', 16) : /^0[0-7]+$/.test(x) ? parseInt(x, 8) : /^(0|[1-9]\d*)$/.test(x) ? +x : NaN; }), u = n.pop(), v = 0;
    if (n.some(function (x) { return !(x <= 255); }) || !(u < Math.pow(256, 4 - n.length))) return NaN;
    n.forEach(function (x, i) { v += x * Math.pow(256, 3 - i); }); v += u; return [v / 16777216 | 0, (v / 65536 | 0) & 255, (v / 256 | 0) % 256, v % 256].map(Math.floor).join('.');
  }
  function ip6(s) {
    var m = /^(.*:)(\d+)\.(\d+)\.(\d+)\.(\d+)$/.exec(s); if (m) { if ([2, 3, 4, 5].some(function (i) { return +m[i] > 255 || /^0\d/.test(m[i]); })) return null; s = m[1] + (m[2] * 256 + +m[3]).toString(16) + ':' + (m[4] * 256 + +m[5]).toString(16); }
    var d = s.split('::'); if (d.length > 2) return null; var l = d.map(function (x) { return x === '' ? [] : x.split(':'); }), n = l[0].length + (l[1] ? l[1].length : 0); if (d.length == 1 ? n != 8 : n > 7) return null;
    if (l.some(function (x) { return x.some(function (y) { return !/^[0-9a-f]{1,4}$/i.test(y); }); })) return null;
    var w = l[0].concat(d.length == 2 ? new Array(8 - n).fill('0') : [], l[1] || []).map(function (x) { return parseInt(x, 16); }), bi = -1, bl = 1;
    for (var i = 0; i < 8; i++) { var j = i; while (j < 8 && !w[j]) j++; if (j - i > bl) { bl = j - i; bi = i; } if (j > i) i = j; }
    var o = ''; for (i = 0; i < 8; i++) { if (i == bi) { o += i ? ':' : '::'; i += bl - 1; continue; } o += w[i].toString(16) + (i < 7 ? ':' : ''); } return '[' + o + ']';
  }
  function servidor(s, e) {                                                // null = no vale
    if (s[0] == '[') return s[s.length - 1] == ']' ? ip6(s.slice(1, -1)) : null;
    if (!e) return /[\0\t\n\r #\/:<>?@\[\\\]^|]/.test(s) ? null : cod(s, E_C0);
    if (s.indexOf('%') >= 0) { try { s = decodeURIComponent(s); } catch (x) { return null; } }
    s = s.toLowerCase();
    if (/[^\0-\x7f]/.test(s)) { s = s.normalize('NFKC').toLowerCase().replace(/[\u00ad\u200b\u2060\ufeff]/g, '').replace(/[\u3002\uff0e\uff61]/g, '.'); s = s.split('.').map(function (l) { return /[^\0-\x7f]/.test(l) ? puny(bien(l)) : l; }).join('.'); }
    if (s === '' || /[\0-\x20"#%\/:<>?@\[\\\]^`{|}\x7f]/.test(s)) return null;
    var i = /[\dx][\da-f]*\.?$/.test(s) ? ip4(s) : null; return i === null ? s : i !== i ? null : i;
  }
  // ---- camino
  function camino(l, s, e, fich) {
    var t = s.split(e ? /[\/\\]/ : '/');
    for (var i = 0; i < t.length; i++) {
      var x = t[i], ult = i == t.length - 1, y = x.indexOf('.') >= 0 || x.indexOf('%2') >= 0 ? x.replace(/%2e/gi, '.') : x;
      if (y === '..') { if (l.length && !(fich && l.length == 1 && /^[a-z]:$/i.test(l[0]))) l.pop(); if (ult) l.push(''); } else if (y === '.') { if (ult) l.push(''); } else l.push(fich && !l.length && /^[a-z][:|]$/i.test(x) ? x[0] + ':' : cod(x, E_CAM));
    }
    return l;
  }
  function autoridad(r, s) {
    var e = esp(r.p), a = s, i = s.lastIndexOf('@'); r.u = r.w = r.o = '';
    if (i >= 0) { var c = s.slice(0, i), j = c.indexOf(':'); r.u = cod(j < 0 ? c : c.slice(0, j), E_USU); r.w = j < 0 ? '' : cod(c.slice(j + 1), E_USU); a = s.slice(i + 1); if (a === '') return false; }
    var m = /^(\[[^\]]*\]|[^:]*)(?::(.*))?$/.exec(a); if (!m) return false;
    if (m[1] === '' && (e || m[2] !== undefined || i >= 0)) return false;
    r.h = m[1] === '' ? '' : servidor(m[1], e); if (r.h === null) return false;
    return m[2] === undefined || puerto(r, m[2]);
  }
  function puerto(r, s) { if (s === '') { r.o = ''; return true; } if (!/^\d+$/.test(s) || +s > 65535) return false; s = String(+s); r.o = ESP[r.p] === s ? '' : s; return true; }
  function parte(s, e) { var i = s.search(e ? /[\/\\?]/ : /[\/?]/); return i < 0 ? [s, ''] : [s.slice(0, i), s.slice(i)]; }
  function cola(r, s, e, fich) {                                           // "/camino?consulta" detras del servidor
    var q = s.indexOf('?'), c = q < 0 ? s : s.slice(0, q); r.q = q < 0 ? null : cod(s.slice(q + 1), e ? E_QE : E_Q);
    if (c === '') { r.c = e ? [''] : []; return; } r.c = camino([], c.slice(1), e, fich);
  }
  function lee(s, b) {                                                     // -> { p, u, w, h, o, c, q, f } o null
    s = s.replace(/^[\0-\x20]+|[\0-\x20]+$/g, ''); if (/[\t\n\r]/.test(s)) s = s.replace(/[\t\n\r]/g, '');
    var r = { p: '', u: '', w: '', h: null, o: '', c: [], q: null, f: null }, i = s.indexOf('#'); if (i >= 0) { r.f = cod(s.slice(i + 1), E_FRAG); s = s.slice(0, i); }
    var m = /^[a-zA-Z][a-zA-Z0-9+.\-]*:/.exec(s), e, t, x;
    if (m) {
      r.p = m[0].toLowerCase(); s = s.slice(m[0].length); e = esp(r.p);
      if (r.p != 'file:') {
        if (e) { if (!(b && b.p == r.p && !/^[\/\\]{2}/.test(s))) { t = parte(s.replace(/^[\/\\]*/, ''), true); if (!autoridad(r, t[0])) return null; cola(r, t[1], true); return r; } }
        else if (s.slice(0, 2) == '//') { t = parte(s.slice(2), false); if (!autoridad(r, t[0])) return null; cola(r, t[1], false); return r; }
        else if (s[0] == '/') { cola(r, s, false); return r; }
        else { i = s.indexOf('?'); r.c = cod(i < 0 ? s : s.slice(0, i), E_C0); r.q = i < 0 ? null : cod(s.slice(i + 1), E_Q); return r; }
      }
    } else { if (!b) return null; r.p = b.p; e = esp(r.p); if (typeof b.c == 'string') { if (s !== '' || r.f === null) return null; r.c = b.c; r.q = b.q; return r; } }
    var fich = r.p == 'file:'; if (fich && !(b && b.p == 'file:')) b = null;
    if (e ? /^[\/\\]{2}/.test(s) : s.slice(0, 2) == '//') {
      if (fich) { t = parte(s.slice(2), true); if (/^[a-z][:|]$/i.test(t[0])) { r.h = ''; cola(r, '/' + s.slice(2), true, true); return r; } r.h = t[0] === '' ? '' : servidor(t[0], true); if (r.h === null) return null; if (r.h == 'localhost') r.h = ''; cola(r, t[1], true, true); return r; }
      t = parte(e ? s.replace(/^[\/\\]*/, '') : s.slice(2), e); if (!autoridad(r, t[0])) return null; cola(r, t[1], e); return r;
    }
    r.h = b ? b.h : ''; if (b) { r.u = b.u; r.w = b.w; r.o = b.o; }
    if (s[0] == '/' || (e && s[0] == '\\')) { cola(r, s, e, fich); return r; }
    r.c = b ? b.c.slice() : []; if (s === '') { r.q = b ? b.q : null; if (fich && !r.c.length) r.c = ['']; return r; }
    i = s.indexOf('?'); if (i == 0) { r.q = cod(s.slice(1), e ? E_QE : E_Q); return r; }
    if (r.c.length) r.c.pop();
    if (fich && /^[a-z][:|]([\/\\?]|$)/i.test(s)) r.c = [];
    r.q = i < 0 ? null : cod(s.slice(i + 1), e ? E_QE : E_Q); r.c = camino(r.c, i < 0 ? s : s.slice(0, i), e, fich); return r;
  }
  var pinta_c = function (r) { return typeof r.c == 'string' ? r.c : r.c.length ? '/' + r.c.join('/') : ''; };
  function pinta(r) { var c = pinta_c(r); return r.p + (r.h !== null ? '//' + (r.u || r.w ? r.u + (r.w ? ':' + r.w : '') + '@' : '') + r.h + (r.o ? ':' + r.o : '') : typeof r.c != 'string' && r.c.length > 1 && r.c[0] === '' ? '/.' : '') + c + (r.q === null ? '' : '?' + r.q) + (r.f === null ? '' : '#' + r.f); }

  // ---- consulta: a=1&b=2
  var masc = function (s) { return encodeURIComponent(bien(String(s))).replace(/%20|[!'()~]/g, function (c) { return c == '%20' ? '+' : '%' + c.charCodeAt(0).toString(16).toUpperCase(); }); };
  var suelta = function (s) { if (s.indexOf('+') >= 0) s = s.replace(/\+/g, ' '); if (s.indexOf('%') < 0) return s; try { return decodeURIComponent(s); } catch (e) { return s.replace(/(%[0-9a-f]{2})+/gi, function (x) { return g.__utf8dec(new g.Uint8Array(x.slice(1).split('%').map(function (h) { return parseInt(h, 16); })), false, true, 0); }); } };
  var trocea = function (s) { var l = []; if (s) s.split('&').forEach(function (p) { if (!p) return; var j = p.indexOf('='); l.push(j < 0 ? [suelta(p), ''] : [suelta(p.slice(0, j)), suelta(p.slice(j + 1))]); }); return l; };
  class URLSearchParams {
    constructor(i) {
      hide(this, '_l', []); hide(this, '_u', null); if (i === undefined) return;
      if (typeof i == 'object' && i || typeof i == 'function') {
        if (typeof i[Symbol.iterator] == 'function') for (var p of i) { p = Array.from(p); if (p.length != 2) throw new TypeError("Failed to construct 'URLSearchParams': Sequence initializer must only contain pair elements"); this._l.push([String(p[0]), String(p[1])]); }
        else for (var k of Object.keys(i)) this._l.push([k, String(i[k])]);
      } else { i = String(i); this._l = trocea(i[0] == '?' ? i.slice(1) : i); }
    }
    append(k, v) { this._l.push([String(k), String(v)]); avisa(this); }
    delete(k, v) { k = String(k); var dos = v !== undefined; v = String(v); this._l = this._l.filter(function (x) { return x[0] !== k || (dos && x[1] !== v); }); avisa(this); }
    get(k) { k = String(k); for (var i = 0; i < this._l.length; i++) if (this._l[i][0] === k) return this._l[i][1]; return null; }
    getAll(k) { k = String(k); return this._l.filter(function (x) { return x[0] === k; }).map(function (x) { return x[1]; }); }
    has(k, v) { k = String(k); var dos = v !== undefined; v = String(v); return this._l.some(function (x) { return x[0] === k && (!dos || x[1] === v); }); }
    set(k, v) { k = String(k); v = String(v); var f = false; this._l = this._l.filter(function (x) { if (x[0] !== k) return true; if (f) return false; f = true; x[1] = v; return true; }); if (!f) this._l.push([k, v]); avisa(this); }
    sort() { this._l.sort(function (a, b) { return a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0; }); avisa(this); }
    toString() { return this._l.map(function (x) { return masc(x[0]) + '=' + masc(x[1]); }).join('&'); }
    forEach(f, t) { for (var i = 0; i < this._l.length; i++) f.call(t, this._l[i][1], this._l[i][0], this); }
    *entries() { for (var i = 0; i < this._l.length; i++) yield [this._l[i][0], this._l[i][1]]; }
    *keys() { for (var i = 0; i < this._l.length; i++) yield this._l[i][0]; }
    *values() { for (var i = 0; i < this._l.length; i++) yield this._l[i][1]; }
    get size() { return this._l.length; }
  }
  function avisa(p) { if (p._u) { var s = p.toString(); p._u._r.q = s || null; p._u._t = null; } }
  hide(URLSearchParams.prototype, Symbol.iterator, URLSearchParams.prototype.entries); nombre(URLSearchParams, 'URLSearchParams');

  class URL {
    constructor(u, b) {
      if (!arguments.length) throw new TypeError("Failed to construct 'URL': 1 argument required, but only 0 present.");
      var B = null; if (b !== undefined) { B = b instanceof URL ? b._r : lee(String(b), null); if (!B) throw new TypeError("Failed to construct 'URL': Invalid base URL"); }
      var r = lee(String(u), B); if (!r) throw new TypeError("Failed to construct 'URL': Invalid URL");
      hide(this, '_r', r); hide(this, '_t', null); hide(this, '_s', null);
    }
    get href() { return this._t || (this._t = pinta(this._r)); }
    set href(v) { var r = lee(String(v), null); if (!r) throw new TypeError("Failed to set the 'href' property on 'URL': Invalid URL"); this._r = r; toca(this); }
    get origin() { var r = this._r; if (r.p == 'blob:') { var x = lee(pinta_c(r), null); return x && /^https?:$/.test(x.p) ? origen(x) : 'null'; } return r.p == 'file:' ? 'file://' : esp(r.p) ? origen(r) : 'null'; }
    get protocol() { return this._r.p; }
    set protocol(v) { var m = /^[a-zA-Z][a-zA-Z0-9+.\-]*(?=:|$)/.exec(String(v)), r = this._r; if (!m) return; var p = m[0].toLowerCase() + ':'; if (esp(p) != esp(r.p) || (p == 'file:' && (r.u || r.w || r.o)) || (r.p == 'file:' && !r.h)) return; r.p = p; if (ESP[p] === r.o) r.o = ''; this._t = null; }
    get username() { return this._r.u; }
    set username(v) { if (!this._r.h || this._r.p == 'file:') return; this._r.u = cod(String(v), E_USU); this._t = null; }
    get password() { return this._r.w; }
    set password(v) { if (!this._r.h || this._r.p == 'file:') return; this._r.w = cod(String(v), E_USU); this._t = null; }
    get host() { var r = this._r; return r.h === null ? '' : r.h + (r.o ? ':' + r.o : ''); }
    set host(v) { pon_h(this, String(v), true); }
    get hostname() { return this._r.h || ''; }
    set hostname(v) { pon_h(this, String(v), false); }
    get port() { return this._r.o; }
    set port(v) { var r = this._r; if (!r.h || r.p == 'file:') return; var m = /^\d*/.exec(v = String(v).replace(/[\t\n\r]/g, ''))[0]; if (v === '') r.o = ''; else if (m) puerto(r, m); this._t = null; }
    get pathname() { return pinta_c(this._r); }
    set pathname(v) { var r = this._r; if (typeof r.c == 'string') return; v = String(v).replace(/[\t\n\r]/g, ''); var e = esp(r.p); if (v[0] == '/' || (e && v[0] == '\\')) v = v.slice(1); else if (v === '' && !e) { r.c = []; this._t = null; return; } r.c = camino([], v.replace(/[?#]/g, function (c) { return c == '?' ? '%3F' : '%23'; }), e, r.p == 'file:'); this._t = null; }
    get search() { return this._r.q ? '?' + this._r.q : ''; }
    set search(v) { v = String(v).replace(/[\t\n\r]/g, ''); if (v[0] == '?') v = v.slice(1); this._r.q = v === '' ? null : cod(v, esp(this._r.p) ? E_QE : E_Q); toca(this); }
    get searchParams() { if (!this._s) { var p = new URLSearchParams(); p._l = trocea(this._r.q); p._u = this; this._s = p; } return this._s; }
    get hash() { return this._r.f ? '#' + this._r.f : ''; }
    set hash(v) { v = String(v).replace(/[\t\n\r]/g, ''); this._r.f = v === '' ? null : cod(v[0] == '#' ? v.slice(1) : v, E_FRAG); this._t = null; }
    toString() { return this.href; }
    toJSON() { return this.href; }
    static canParse(u) { if (!arguments.length) throw new TypeError("Failed to execute 'canParse' on 'URL': 1 argument required, but only 0 present."); var b = arguments[1]; try { return !!lee(String(u), b === undefined ? null : lee(String(b), null) || { p: 'x:', c: '' }) && (b === undefined || !!lee(String(b), null)); } catch (e) { return false; } }
    static parse(u) { if (!arguments.length) throw new TypeError("Failed to execute 'parse' on 'URL': 1 argument required, but only 0 present."); try { return new URL(u, arguments[1]); } catch (e) { return null; } }
  }
  function origen(r) { return r.p + '//' + r.h + (r.o ? ':' + r.o : ''); }
  function toca(u) { u._t = null; if (u._s) u._s._l = trocea(u._r.q); }
  function pon_h(u, v, con) {
    var r = u._r, e = esp(r.p); if (typeof r.c == 'string' || r.h === null && !e) return; v = parte(v.replace(/[\t\n\r]/g, '').replace(/#[^]*$/, ''), e)[0]; var m = /^(\[[^\]]*\]|[^:]*)(?::(\d*))?/.exec(v); if (!m || (m[1] === '' && e && r.p != 'file:')) return;
    if (!con && v[m[1].length] == ':') return; var h = m[1] === '' ? '' : servidor(m[1], e); if (h === null) return; r.h = h; if (con && m[2]) puerto(r, m[2]); u._t = null;
  }
  ['href', 'origin', 'protocol', 'username', 'password', 'host', 'hostname', 'port', 'pathname', 'search', 'searchParams', 'hash', 'toString', 'toJSON'].forEach(function (k) { var d = Object.getOwnPropertyDescriptor(URL.prototype, k); d.enumerable = true; Object.defineProperty(URL.prototype, k, d); });
  ['canParse', 'parse'].forEach(function (k) { Object.defineProperty(URL, k, { enumerable: true }); });
  ['createObjectURL', 'revokeObjectURL'].forEach(function (k) { if (viejo[k]) hide(URL, k, viejo[k]); }); nombre(URL, 'URL'); hide(g, 'webkitURL', URL);
})(this);
