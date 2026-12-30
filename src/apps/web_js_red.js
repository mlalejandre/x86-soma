// SOMA_960_FETCH: Headers, Request, Response, fetch, XMLHttpRequest, FormData, EventSource, sendBeacon y AbortSignal como en los demas
// navegadores. Se ejecuta despues del prelude y sustituye a lo suyo. La red de verdad esta en web_red.inc: __net pide y no espera; lo que
// llega entra por __netEv(id, clase, num, texto, texto2): 1 cabeceras, 2 trozo del cuerpo, 3 fin, 4 error.
(function (g) {
  'use strict';
  if (!g.document || !g.__net || !g.Uint8Array || !g.__rawbytes) return;
  var net = g.__net, net2 = g.__net2, U8 = g.Uint8Array, rawbytes = g.__rawbytes, rawstr = g.__rawstr, utf8enc = g.__utf8enc, utf8dec = g.__utf8dec, viejo = g.fetch;
  delete g.__net; delete g.__net2; var net3 = g.__net3; delete g.__net3;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var nombre = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); g[n] = C; Object.defineProperty(g, n, { value: C, writable: true, configurable: true, enumerable: false }); };
  var lee = function (C, ks) { ks.forEach(function (k) { Object.defineProperty(C.prototype, k, { configurable: true, enumerable: true, get: function () { return this._r[k]; } }); }); };
// EventTarget del prelude ya llama a this['on' + tipo]: aqui solo hace falta que la propiedad exista y guarde funciones
  var evento = function (C, ks) { ks.forEach(function (k) { Object.defineProperty(C.prototype, 'on' + k, { configurable: true, enumerable: true, get: function () { return this._on && this._on[k] || null; },
    set: function (f) { if (!this._on) hide(this, '_on', {}); this._on[k] = typeof f == 'function' ? f : null; } }); }); };
  var DE = function (m, n) { return new g.DOMException(m, n); };
  var CODIGOS = { IndexSizeError: 1, HierarchyRequestError: 3, WrongDocumentError: 4, InvalidCharacterError: 5, NoModificationAllowedError: 7, NotFoundError: 8, NotSupportedError: 9, InUseAttributeError: 10, InvalidStateError: 11, SyntaxError: 12, InvalidModificationError: 13, NamespaceError: 14, InvalidAccessError: 15, SecurityError: 18, NetworkError: 19, AbortError: 20, URLMismatchError: 21, QuotaExceededError: 22, TimeoutError: 23, InvalidNodeTypeError: 24, DataCloneError: 25 };
  class DOMException extends Error {
    constructor(m, n) { super(m === undefined ? '' : String(m)); var v = n === undefined ? 'Error' : typeof n == 'object' && n ? String(n.name || 'Error') : String(n); hide(this, 'name', v); Object.defineProperty(this, 'code', { value: CODIGOS[v] || 0, configurable: true }); }
  }
  Object.keys(CODIGOS).forEach(function (k) { var c = k.replace(/Error$/, '').replace(/([a-z])([A-Z])/g, '$1_$2').toUpperCase() + '_ERR'; if (k == 'URLMismatchError') c = 'URL_MISMATCH_ERR'; [DOMException, DOMException.prototype].forEach(function (o) { Object.defineProperty(o, c, { value: CODIGOS[k], enumerable: true }); }); });
  nombre(DOMException, 'DOMException');

  // ------------------------------------------------------------ AbortSignal
  class AbortSignal extends g.EventTarget {
    constructor(k) { super(); if (k !== net) throw new TypeError('Illegal constructor'); hide(this, '_r', { aborted: false, reason: undefined }); hide(this, '_f', []); }
    throwIfAborted() { if (this._r.aborted) throw this._r.reason; }
    static abort(r) { var s = new AbortSignal(net); corta(s, r); return s; }
    static timeout(ms) { var s = new AbortSignal(net); setTimeout(function () { corta(s, DE('signal timed out', 'TimeoutError')); }, ms); return s; }
    static any(l) { var s = new AbortSignal(net); l = Array.from(l); for (var x of l) if (x.aborted) { corta(s, x.reason); return s; } l.forEach(function (x) { x._f.push(function () { corta(s, x.reason); }); }); return s; }
  }
  function corta(s, r) {
    if (s._r.aborted) return;
    s._r.aborted = true; s._r.reason = r === undefined ? DE('signal is aborted without reason', 'AbortError') : r;
    var f = s._f; hide(s, '_f', []); f.forEach(function (x) { x(); });
    s.dispatchEvent(new g.Event('abort'));
  }
  lee(AbortSignal, ['aborted', 'reason']); evento(AbortSignal, ['abort']);
  class AbortController { constructor() { hide(this, '_r', { signal: new AbortSignal(net) }); } abort(r) { corta(this._r.signal, r); } }
  lee(AbortController, ['signal']); nombre(AbortSignal, 'AbortSignal'); nombre(AbortController, 'AbortController');

  // ------------------------------------------------------------ Headers
  var NOMV = /^[!#$%&'*+\-.^_`|~0-9A-Za-z]+$/;
  var nk = function (k) { k = String(k); if (!NOMV.test(k)) throw new TypeError("Failed to execute on 'Headers': Invalid name"); return k.toLowerCase(); };
  var nv = function (v) { v = String(v).replace(/^[\t\r\n ]+|[\t\r\n ]+$/g, ''); if (/[\0\r\n]/.test(v)) throw new TypeError("Failed to execute on 'Headers': Invalid value"); return v; };
  class Headers {
    constructor(i) {
      hide(this, '_m', new Map());
      if (i === undefined || i === null) return;
      if (typeof i != 'object' && typeof i != 'function') throw new TypeError("Failed to construct 'Headers': The provided value is not of type '(record<ByteString, ByteString> or sequence<sequence<ByteString>>)'.");
      if (typeof i[Symbol.iterator] == 'function') for (var p of i) { p = Array.from(p); if (p.length != 2) throw new TypeError("Failed to construct 'Headers': Invalid value"); this.append(p[0], p[1]); }
      else for (var k of Object.keys(i)) this.append(k, i[k]);
    }
    append(k, v) { k = nk(k); v = nv(v); if (k == 'set-cookie') { var l = this._m.get(k) || []; l.push(v); this._m.set(k, l); return; } var a = this._m.get(k); this._m.set(k, a === undefined ? v : a + ', ' + v); }
    set(k, v) { k = nk(k); v = nv(v); this._m.set(k, k == 'set-cookie' ? [v] : v); }
    get(k) { var v = this._m.get(nk(k)); return v === undefined ? null : Array.isArray(v) ? v.join(', ') : v; }
    has(k) { return this._m.has(nk(k)); }
    delete(k) { this._m.delete(nk(k)); }
    getSetCookie() { return (this._m.get('set-cookie') || []).slice(); }
    forEach(f, t) { for (var e of this) f.call(t, e[1], e[0], this); }
    *entries() { for (var k of Array.from(this._m.keys()).sort()) { var v = this._m.get(k); if (Array.isArray(v)) for (var x of v) yield [k, x]; else if (v !== undefined) yield [k, v]; } }
    *keys() { for (var e of this.entries()) yield e[0]; }
    *values() { for (var e of this.entries()) yield e[1]; }
  }
  hide(Headers.prototype, Symbol.iterator, Headers.prototype.entries); nombre(Headers, 'Headers');

  // ------------------------------------------------------------ FormData (con archivos)
  class FormData {
    constructor(form, sub) {
      hide(this, '_l', []);
      if (!form) return;
      if (!form.elements) throw new TypeError("Failed to construct 'FormData': parameter 1 is not of type 'HTMLFormElement'.");
      for (var i = 0; i < form.elements.length; i++) {
        var e = form.elements[i], n = e.name, t = (e.type || '').toLowerCase();
        if (!n || e.disabled || (e.closest && e.closest('fieldset[disabled]')) || e.tagName == 'FIELDSET' || e.tagName == 'OUTPUT') continue;
        if (t == 'submit' || t == 'button' || t == 'reset' || t == 'image') { if (e === sub && t != 'button' && t != 'reset') this._l.push([n, e.value || '']); continue; }
        if ((t == 'checkbox' || t == 'radio') && !e.checked) continue;
        if (t == 'file') { var fs = e.files || []; if (!fs.length) this._l.push([n, new g.File([], '', { type: 'application/octet-stream' })]); for (var j = 0; j < fs.length; j++) this._l.push([n, fs[j]]); continue; }
        if (e.tagName == 'SELECT') { for (var o = 0; o < e.options.length; o++) if (e.options[o].selected && !e.options[o].disabled) this._l.push([n, e.options[o].value]); continue; }
        this._l.push([n, String(e.value === undefined || e.value === null ? '' : e.value)]);
      }
      if (form.dispatchEvent && g.FormDataEvent) form.dispatchEvent(new g.FormDataEvent('formdata', { bubbles: true, formData: this }));      // SOMA_1316: la pagina puede anadir lo suyo
    }
    append(k, v, f) { this._l.push(par(k, v, f)); }
    set(k, v, f) { k = String(k); var p = par(k, v, f), i = this._l.findIndex(function (x) { return x[0] === k; }); if (i < 0) { this._l.push(p); return; } this._l[i] = p; hide(this, '_l', this._l.filter(function (x, j) { return j <= i || x[0] !== k; })); }
    get(k) { k = String(k); for (var x of this._l) if (x[0] === k) return x[1]; return null; }
    getAll(k) { k = String(k); return this._l.filter(function (x) { return x[0] === k; }).map(function (x) { return x[1]; }); }
    has(k) { k = String(k); return this._l.some(function (x) { return x[0] === k; }); }
    delete(k) { k = String(k); hide(this, '_l', this._l.filter(function (x) { return x[0] !== k; })); }
    forEach(f, t) { for (var x of this._l) f.call(t, x[1], x[0], this); }
    *entries() { for (var i = 0; i < this._l.length; i++) yield [this._l[i][0], this._l[i][1]]; }
    *keys() { for (var x of this.entries()) yield x[0]; }
    *values() { for (var x of this.entries()) yield x[1]; }
    _encode() { return new g.URLSearchParams(this._l.map(function (x) { return [x[0], typeof x[1] == 'string' ? x[1] : x[1].name]; })).toString(); }
  }
  function par(k, v, f) { if (v instanceof g.Blob) { if (!(v instanceof g.File) || f !== undefined) v = new g.File([v], f === undefined ? 'blob' : String(f), { type: v.type }); return [String(k), v]; } return [String(k), String(v)]; }
  hide(FormData.prototype, Symbol.iterator, FormData.prototype.entries); nombre(FormData, 'FormData');
  function junta(l) { var n = 0, o = 0; if (l.length == 1) return l[0]; for (var x of l) n += x.length; var r = new U8(n); for (x of l) { r.set(x, o); o += x.length; } return r; }
  function multiparte(f) {
    var b = '----SOMAFormBoundary' + g.crypto.randomUUID().replace(/-/g, '').slice(0, 16), l = [], q = function (s) { return s.replace(/\r?\n/g, '%0D%0A').replace(/"/g, '%22'); };
    for (var x of f._l) {
      if (typeof x[1] == 'string') l.push(utf8enc('--' + b + '\r\nContent-Disposition: form-data; name="' + q(x[0]) + '"\r\n\r\n' + x[1].replace(/\r?\n|\r/g, '\r\n') + '\r\n'));
      else { l.push(utf8enc('--' + b + '\r\nContent-Disposition: form-data; name="' + q(x[0]) + '"; filename="' + q(x[1].name) + '"\r\nContent-Type: ' + (x[1].type || 'application/octet-stream') + '\r\n\r\n')); l.push(x[1]._u); l.push(utf8enc('\r\n')); }
    }
    l.push(utf8enc('--' + b + '--\r\n')); return [junta(l), 'multipart/form-data; boundary=' + b];
  }
  function demultiparte(u, b) {
    var s = utf8dec(u, false, true, 3), sep = '--' + b, f = new FormData(), i = s.indexOf(sep);
    while (i >= 0) {
      i += sep.length; if (s.substr(i, 2) == '--') return f;
      i = s.indexOf('\r\n', i) + 2; var h = s.indexOf('\r\n\r\n', i), e = s.indexOf('\r\n' + sep, h + 2); if (h < 0 || e < 0) break;
      var cab = utf8dec(u.subarray(i, h), false, true, 0), d = u.slice(h + 4, e), n = /name="([^"]*)"/i.exec(cab), a = /filename="([^"]*)"/i.exec(cab), t = /content-type:\s*([^\r\n]*)/i.exec(cab);
      if (n) f.append(n[1].replace(/%22/g, '"'), a ? new g.File([d], a[1], { type: t ? t[1] : 'text/plain' }) : utf8dec(d, false, true, 0));
      i = e + 2;
    }
    throw new TypeError('Failed to fetch');
  }

  // ------------------------------------------------------------ cuerpo: trozos que se guardan y se leen desde varios sitios (clone)
  function Fuente() { this.c = []; this.fin = false; this.err = null; this.w = []; }
  Fuente.prototype = {
    mete: function (u) { this.c.push(u); this.avisa(); }, acaba: function () { this.fin = true; this.avisa(); }, falla: function (e) { this.err = e; this.fin = true; this.avisa(); },
    avisa: function () { var w = this.w; this.w = []; w.forEach(function (f) { f(); }); },
    lee: function (i) { var t = this; return new Promise(function (si, no) { (function mira() { if (i < t.c.length) si(t.c[i]); else if (t.err) no(t.err); else if (t.fin) si(null); else t.w.push(mira); })(); }); },
    todo: function () { var t = this; return new Promise(function (si, no) { (function mira() { if (t.err) no(t.err); else if (t.fin) si(junta(t.c.length ? t.c : [new U8(0)])); else t.w.push(mira); })(); }); }
  };
  function deStream(s) { var f = new Fuente(), r = s.getReader(); (function sigue() { r.read().then(function (x) { if (x.done) { f.acaba(); return; } var v = x.value; if (typeof v == 'string') v = utf8enc(v); if (!(v instanceof U8)) { f.falla(new TypeError('Received non-Uint8Array chunk')); return; } f.mete(v); sigue(); }, function (e) { f.falla(e); }); })(); return f; }
  function entera(u) { var f = new Fuente(); if (u.length) f.c.push(u); f.fin = true; return f; }
  function cuerpo(b) {
    if (b === undefined || b === null) return [null, null];
    if (typeof b == 'string') return [entera(utf8enc(b)), 'text/plain;charset=UTF-8'];
    if (b instanceof g.URLSearchParams) return [entera(utf8enc(b.toString())), 'application/x-www-form-urlencoded;charset=UTF-8'];
    if (b instanceof g.Blob) return [entera(b._u), b.type || null];
    if (b instanceof FormData) { var m = multiparte(b); return [entera(m[0]), m[1]]; }
    if (b instanceof g.ReadableStream) { if (b.locked) throw new TypeError('ReadableStream is locked'); return [deStream(b), null]; }
    if (b instanceof g.ArrayBuffer) return [entera(new U8(b.slice(0))), null];
    if (g.ArrayBuffer.isView(b)) return [entera(new U8(b.buffer, b.byteOffset, b.byteLength).slice()), null];
    return [entera(utf8enc(String(b))), 'text/plain;charset=UTF-8'];
  }
  class Body {
    get body() {
      var r = this._r, t = this; if (!r.f) return null; if (r.s) return r.s;
      var i = 0; r.s = new g.ReadableStream({ pull: function (c) { return r.f.lee(i).then(function (u) { if (u === null) { c.close(); return; } i++; c.enqueue(u.slice()); }); }, cancel: function () { if (r.corta) r.corta(); } }, { highWaterMark: 0 });
      return r.s;
    }
    get bodyUsed() { var r = this._r; return !!(r.usado || (r.s && r.s._s && r.s._s.disturbed)); }
    arrayBuffer() { return toma(this).then(function (u) { return u.slice().buffer; }); }
    bytes() { return toma(this).then(function (u) { return u.slice(); }); }
    text() { return toma(this).then(function (u) { return utf8dec(u, false, false, 0); }); }
    json() { return this.text().then(JSON.parse); }
    blob() { var ty = this.headers.get('content-type') || ''; return toma(this).then(function (u) { return new g.Blob([u], { type: ty.toLowerCase() }); }); }
    formData() { var ty = this.headers.get('content-type') || ''; return toma(this).then(function (u) { var b = /boundary="?([^";]+)"?/i.exec(ty); if (/^multipart\/form-data/i.test(ty) && b) return demultiparte(u, b[1]); var f = new FormData(); new g.URLSearchParams(utf8dec(u, false, false, 0)).forEach(function (v, k) { f.append(k, v); }); return f; }); }
  }
  function toma(t) {
    var r = t._r; if (t.bodyUsed || (r.s && r.s.locked)) return Promise.reject(new TypeError("Failed to execute on '" + (t instanceof Request ? 'Request' : 'Response') + "': body stream already read"));
    if (!r.f) return Promise.resolve(new U8(0));
    r.usado = true; return r.f.todo();
  }
  class Response extends Body {
    constructor(b, i) {
      super(); i = i || {}; var c = cuerpo(b), st = i.status === undefined ? 200 : +i.status | 0;
      if (i !== net && (st < 200 || st > 599)) throw new RangeError("Failed to construct 'Response': The status provided (" + i.status + ') is outside the range [200, 599].');
      if (c[0] && (st == 204 || st == 205 || st == 304)) throw new TypeError("Failed to construct 'Response': Response with null body status cannot have body");
      hide(this, '_r', { f: c[0], s: b instanceof g.ReadableStream ? null : null, usado: false, status: st, statusText: i.statusText === undefined ? '' : String(i.statusText), headers: new Headers(i.headers), url: '', type: 'default', redirected: false });
      if (c[1] && !this._r.headers.has('content-type')) this._r.headers.set('content-type', c[1]);
    }
    get ok() { return this._r.status >= 200 && this._r.status < 300; }
    clone() { if (this.bodyUsed) throw new TypeError("Failed to execute 'clone' on 'Response': Response body is already used"); var n = new Response(null), r = this._r; Object.assign(n._r, r); n._r.headers = new Headers(r.headers); n._r.s = null; n._r.usado = false; return n; }
    static error() { var r = new Response(null); r._r.status = 0; r._r.type = 'error'; return r; }
    static json(d, i) { var t = JSON.stringify(d); if (t === undefined) throw new TypeError('The data is not JSON serializable'); var r = new Response(t, i); if (!(i && i.headers && new Headers(i.headers).has('content-type'))) r._r.headers.set('content-type', 'application/json'); return r; }
    static redirect(u, s) { s = s === undefined ? 302 : s; if ([301, 302, 303, 307, 308].indexOf(s) < 0) throw new RangeError("Failed to execute 'redirect' on 'Response': Invalid status code"); var r = new Response(null, { status: s }); r._r.headers.set('location', new g.URL(u, g.location.href).href); return r; }
  }
  lee(Response, ['status', 'statusText', 'headers', 'url', 'type', 'redirected']); nombre(Response, 'Response');
  var PROHIBIDAS = /^(accept-charset|accept-encoding|access-control-request-.*|connection|content-length|cookie2?|date|dnt|expect|host|keep-alive|origin|referer|set-cookie|te|trailer|transfer-encoding|upgrade|via|proxy-.*|sec-.*)$/;
  class Request extends Body {
    constructor(x, i) {
      super(); i = i || {}; var o = x instanceof Request ? x : null, r = o ? Object.assign({}, o._r) : { method: 'GET', mode: 'cors', credentials: 'same-origin', cache: 'default', redirect: 'follow', referrer: 'about:client', referrerPolicy: '', integrity: '', keepalive: false, signal: null, destination: '', duplex: 'half', f: null };
      if (!o) { var u; try { u = new g.URL(String(x), (g.document && g.document.baseURI) || g.location.href); } catch (e) { throw new TypeError("Failed to construct 'Request': Failed to parse URL from " + x); } if (u.username || u.password) throw new TypeError('Request cannot be constructed from a URL that includes credentials: ' + x); r.url = u.href; }
      ['mode', 'credentials', 'cache', 'redirect', 'integrity', 'keepalive', 'referrerPolicy'].forEach(function (k) { if (i[k] !== undefined) r[k] = k == 'keepalive' ? !!i[k] : String(i[k]); });
      if (r.cache == 'only-if-cached' && r.mode != 'same-origin') throw new TypeError("Failed to construct 'Request': 'only-if-cached' can be set only with 'same-origin' mode");
      if (i.referrer !== undefined) r.referrer = String(i.referrer);
      if (i.method !== undefined) { var m = String(i.method); if (!NOMV.test(m)) throw new TypeError("Failed to construct 'Request': '" + m + "' is not a valid HTTP method."); if (/^(delete|get|head|options|post|put)$/i.test(m)) m = m.toUpperCase(); if (/^(connect|trace|track)$/i.test(m)) throw new TypeError("Failed to construct 'Request': '" + m + "' HTTP method is unsupported."); r.method = m; }
      if (i.signal !== undefined && i.signal !== null && !(i.signal instanceof AbortSignal)) throw new TypeError("Failed to construct 'Request': member signal is not of type AbortSignal.");
      r.signal = AbortSignal.any((i.signal !== undefined ? i.signal ? [i.signal] : [] : o ? [o._r.signal] : []));
      r.headers = new Headers(i.headers !== undefined ? i.headers : o ? o._r.headers : undefined);
      Array.from(r.headers._m.keys()).forEach(function (k) { if (PROHIBIDAS.test(k)) r.headers._m.delete(k); });
      if (i.body !== undefined && i.body !== null) { if (r.method == 'GET' || r.method == 'HEAD') throw new TypeError("Failed to construct 'Request': Request with GET/HEAD method cannot have body."); var c = cuerpo(i.body); r.f = c[0]; if (c[1] && !r.headers.has('content-type')) r.headers.set('content-type', c[1]); }
      else if (o && r.f) { if (o.bodyUsed) throw new TypeError("Failed to construct 'Request': Cannot construct a Request with a Request object that has already been used."); o._r.usado = true; }
      r.s = null; r.usado = false; hide(this, '_r', r);
    }
    clone() { if (this.bodyUsed) throw new TypeError("Failed to execute 'clone' on 'Request': Request body is already used"); var n = Object.create(Request.prototype); hide(n, '_r', Object.assign({}, this._r, { headers: new Headers(this._r.headers), s: null })); return n; }
  }
  lee(Request, ['url', 'method', 'mode', 'credentials', 'cache', 'redirect', 'referrer', 'referrerPolicy', 'integrity', 'keepalive', 'signal', 'destination', 'headers', 'duplex']); nombre(Request, 'Request');

  // ------------------------------------------------------------ peticiones en marcha
  var vivas = new Map();
  var vent = null; hide(g, '__ventEv', function (f) { vent = f; });      // SOMA_984: web_js_ventana.js
  g.__netEv = function (id, clase, num, a, b) { if (clase >= 20) { if (vent) vent(id, clase, a, b); return; } var h = vivas.get(id); if (!h) return; if (clase == 3 || clase == 4 || clase == 14) vivas.delete(id); h(clase, num, a, b); };
  var SEGURA = /^(accept|accept-language|content-language|content-type|range)$/, VISIBLE = /^(cache-control|content-language|content-length|content-type|expires|last-modified|pragma)$/;
  function cabeceras(t, propia, cred) {
    var h = new Headers(), ls = t.split(/\r?\n/), ex = {}, todas = false;
    if (!propia) ls.forEach(function (l) { var m = /^access-control-expose-headers:(.*)$/i.exec(l); if (m) m[1].split(',').forEach(function (x) { x = x.trim().toLowerCase(); if (x == '*' && !cred) todas = true; ex[x] = 1; }); });
    for (var i = 1; i < ls.length; i++) { var p = ls[i].indexOf(':'); if (p < 1) continue; var k = ls[i].slice(0, p).trim().toLowerCase(); if (k == 'set-cookie' || k == 'set-cookie2' || (!propia && !todas && !ex[k] && !VISIBLE.test(k))) continue; try { h.append(k, ls[i].slice(p + 1)); } catch (e) {} }
    return h;
  }
  // pide(url, metodo, u8|null, Headers, modo, cred, redir, oyente, cache) -> numero, o -1
  var CACHES = ['default', 'no-store', 'reload', 'no-cache', 'force-cache', 'only-if-cached'];      // SOMA_1111_FETCH_CACHE
  function pide(url, m, u, h, modo, cred, redir, oye, cache) {
    var cab = '', tipo = '', simple = m == 'GET' || m == 'HEAD' || m == 'POST';
    for (var e of h.entries()) { if (e[0] == 'content-type') { tipo = e[1]; if (!/^(text\/plain|application\/x-www-form-urlencoded|multipart\/form-data)/i.test(tipo)) simple = false; continue; } if (!SEGURA.test(e[0])) simple = false; cab += e[0] + ': ' + e[1] + '\r\n'; }
    var id = net(url, m, u && u.length ? rawstr(u) : '', cab, tipo, modo == 'no-cors' ? 1 : modo == 'same-origin' ? 2 : 0, cred == 'omit' ? 0 : cred == 'include' ? 2 : 1, redir == 'error' ? 1 : redir == 'manual' ? 2 : 0, simple ? 1 : 0, Math.max(0, CACHES.indexOf(cache)));
    if (id > 0) vivas.set(id, oye); return id;
  }
  var texto = function (t) { var m = /^HTTP\/\S+ \d+ ?([^\r\n]*)/.exec(t); return m ? m[1] : ''; };
  function trae(req) {
    return new Promise(function (si, no) {
      var q = req._r, sg = q.signal;
      if (sg.aborted) { no(sg.reason); return; }
      if (!/^https?:/i.test(q.url)) { viejo.call(g, q.url).then(function (r) { return r.arrayBuffer().then(function (b) { var n = new Response(b); n._r.status = r.status; n._r.url = q.url; n._r.type = 'basic'; n._r.headers = new Headers(); var ty = r.headers.get('content-type'); if (ty) n._r.headers.set('content-type', ty); si(n); }); }, function () { no(new TypeError('Failed to fetch')); }); return; }
      (q.f ? q.f.todo() : Promise.resolve(null)).then(function (u) {
        if (sg.aborted) { no(sg.reason); return; }
        var f = new Fuente(), resp = null, id;
        var oye = function (c, n, a, b) {
          if (c == 1) {
            var st = n & 0xffff, pr = n >> 16; resp = new Response(null); var r = resp._r;
            if (pr >= 2) { r.status = 0; r.type = pr == 2 ? 'opaque' : 'opaqueredirect'; if (pr == 3) r.url = q.url; r.f = null; si(resp); return; }
            r.status = st; r.statusText = texto(a); r.headers = cabeceras(a, pr == 1, q.credentials == 'include'); r.url = b.split('#')[0]; r.redirected = r.url != q.url.split('#')[0]; r.type = pr == 1 ? 'basic' : 'cors';
            r.f = st == 204 || st == 205 || st == 304 || q.method == 'HEAD' ? null : f; r.corta = function () { net2(1, id); vivas.delete(id); f.acaba(); }; si(resp);
          } else if (c == 2) f.mete(rawbytes(a));
          else if (c == 3) { if (!resp) no(new TypeError('Failed to fetch')); f.acaba(); }
          else { var e = new TypeError(resp ? 'network error' : 'Failed to fetch'); no(e); f.falla(e); }
        };
        id = pide(q.url, q.method, u, q.headers, q.mode, q.credentials, q.redirect, oye, q.cache);
        if (id < 0) { no(new TypeError('Failed to fetch')); return; }
        sg._f.push(function () { if (!vivas.has(id)) return; net2(1, id); vivas.delete(id); no(sg.reason); f.falla(sg.reason); });
      }, no);
    });
  }
  var fetch = { fetch(x, i) { try { return trae(new Request(x, i)); } catch (e) { return Promise.reject(e); } } }.fetch;
  Object.defineProperty(g, 'fetch', { value: fetch, writable: true, configurable: true, enumerable: true });
  if (g.__modRed) g.__modRed(fetch);                                     // SOMA_999: los modulos se piden con el de verdad, no con el que ponga la pagina

  // ------------------------------------------------------------ XMLHttpRequest
  class XMLHttpRequestEventTarget extends g.EventTarget {}
  evento(XMLHttpRequestEventTarget, ['loadstart', 'progress', 'abort', 'error', 'load', 'timeout', 'loadend']); nombre(XMLHttpRequestEventTarget, 'XMLHttpRequestEventTarget');
  class XMLHttpRequestUpload extends XMLHttpRequestEventTarget {} nombre(XMLHttpRequestUpload, 'XMLHttpRequestUpload');
  var vacio = function () { return { readyState: 0, status: 0, statusText: '', responseURL: '', h: null, c: [], n: 0, u: null, tx: null, resp: undefined }; };
  class XMLHttpRequest extends XMLHttpRequestEventTarget {
    constructor() { super(); hide(this, '_r', vacio()); hide(this, '_c', { upload: new XMLHttpRequestUpload(), responseType: '', timeout: 0, withCredentials: false, mime: null, id: 0, enviada: false, async: true, vez: 0 }); }
    open(m, u, a) {
      var c = this._c; if (c.id > 0) { net2(1, c.id); vivas.delete(c.id); c.id = 0; }
      m = String(m); if (!NOMV.test(m)) throw DE("Failed to execute 'open' on 'XMLHttpRequest': '" + m + "' is not a valid HTTP method.", 'SyntaxError');
      if (/^(delete|get|head|options|post|put)$/i.test(m)) m = m.toUpperCase();
      try { c.url = new g.URL(String(u), g.document.baseURI || g.location.href).href; } catch (e) { throw DE("Failed to execute 'open' on 'XMLHttpRequest': Invalid URL", 'SyntaxError'); }
      c.metodo = m; c.async = a === undefined ? true : !!a; c.cab = new Headers(); c.enviada = false; c.vez++; hide(this, '_r', vacio()); this._r.readyState = 1; this.dispatchEvent(new g.Event('readystatechange'));
    }
    setRequestHeader(k, v) { if (this._r.readyState != 1 || this._c.enviada) throw DE("Failed to execute 'setRequestHeader' on 'XMLHttpRequest': The object's state must be OPENED.", 'InvalidStateError'); k = nk(k); if (!PROHIBIDAS.test(k)) this._c.cab.append(k, v); }
    overrideMimeType(m) { this._c.mime = String(m); }
    getResponseHeader(k) { return this._r.h ? this._r.h.get(k) : null; }
    getAllResponseHeaders() { var o = ''; if (this._r.h) for (var e of this._r.h.entries()) o += e[0] + ': ' + e[1] + '\r\n'; return o; }
    abort() {
      var c = this._c, r = this._r, iba = c.enviada && r.readyState < 4; if (c.id > 0) { net2(1, c.id); vivas.delete(c.id); c.id = 0; } c.vez++; c.enviada = false;
      if (iba) { hide(this, '_r', vacio()); this._r.readyState = 4; this.dispatchEvent(new g.Event('readystatechange')); prog(this, 'abort'); prog(this, 'loadend'); }
      this._r.readyState = 0;
    }
    send(b) {
      var t = this, c = this._c, r = this._r, vez = c.vez; if (r.readyState != 1 || c.enviada) throw DE("Failed to execute 'send' on 'XMLHttpRequest': The object's state must be OPENED.", 'InvalidStateError');
      var q = c.metodo == 'GET' || c.metodo == 'HEAD' ? [null, null] : b && b.nodeType == 9 ? cuerpo(new g.XMLSerializer().serializeToString(b)) : cuerpo(b), u = q[0] ? junta(q[0].c.length ? q[0].c : [new U8(0)]) : null;
      if (q[1] && !c.cab.has('content-type')) c.cab.set('content-type', q[1]);
      c.enviada = true; var reloj = 0;
      var estado = function (n) { r.readyState = n; t.dispatchEvent(new g.Event('readystatechange')); };
      var acaba = function (ev) { c.enviada = false; c.id = 0; if (reloj) clearTimeout(reloj); estado(4); if (c.vez != vez) return; if (ev != 'load' && u) { prog(c.upload, ev); prog(c.upload, 'loadend'); } prog(t, ev, r.n, r.total); prog(t, 'loadend', r.n, r.total); };
      var oye = function (cl, n, a, d) {
        if (c.vez != vez) return;
        if (cl == 1) { r.status = (n >> 16) >= 2 ? 0 : n & 0xffff; r.statusText = texto(a); r.h = cabeceras(a, (n >> 16) == 1, c.withCredentials); r.responseURL = d.split('#')[0]; r.total = +r.h.get('content-length') || 0; if (r.h.has('content-encoding')) r.total = 0; if (c.async && u) { prog(c.upload, 'progress', u.length, u.length); prog(c.upload, 'load', u.length, u.length); prog(c.upload, 'loadend', u.length, u.length); } estado(2); }
        else if (cl == 2) { var x = rawbytes(a); r.c.push(x); r.n += x.length; r.u = null; r.tx = null; if (c.async) { if (c.vez == vez) estado(3); if (c.vez == vez) prog(t, 'progress', r.n, r.total); } }
        else if (cl == 3) acaba('load');
        else { r.status = 0; r.statusText = ''; r.h = null; r.c = []; r.n = 0; r.u = null; r.tx = null; r.fallo = true; acaba('error'); }
      };
      if (!/^https?:/i.test(c.url)) { viejo.call(g, c.url).then(function (x) { return x.arrayBuffer().then(function (ab) { oye(1, x.status | 1 << 16, 'HTTP/1.1 200 OK\r\ncontent-type: ' + (x.headers.get('content-type') || '') + '\r\n', c.url); oye(2, 0, rawstr(new U8(ab)), ''); oye(3, 0, '', ''); }); }).catch(function () { oye(4, 0, '', ''); }); return; }
      if (c.async) { prog(t, 'loadstart'); if (c.vez != vez) return; if (u) prog(c.upload, 'loadstart', 0, u.length); }
      c.id = pide(c.url, c.metodo, u, c.cab, 'cors', c.withCredentials ? 'include' : 'same-origin', 'follow', oye);
      if (c.id < 0) { if (c.async) setTimeout(function () { oye(4, 0, '', ''); }, 0); else throw DE("Failed to execute 'send' on 'XMLHttpRequest': Failed to load '" + c.url + "'.", 'NetworkError'); return; }
      if (!c.async) { net2(2, c.id); if (r.readyState != 4 || r.fallo) { r.readyState = 4; throw DE("Failed to execute 'send' on 'XMLHttpRequest': Failed to load '" + c.url + "'.", 'NetworkError'); } return; }
      if (c.timeout > 0) reloj = setTimeout(function () { if (c.vez != vez || r.readyState == 4) return; net2(1, c.id); vivas.delete(c.id); r.status = 0; r.h = null; r.c = []; r.n = 0; r.fallo = true; acaba('timeout'); }, c.timeout);
    }
    get upload() { return this._c.upload; }
    get responseType() { return this._c.responseType; } set responseType(v) { v = String(v); if (['', 'text', 'json', 'arraybuffer', 'blob', 'document'].indexOf(v) < 0) return; if (this._r.readyState >= 3) throw DE('The response type cannot be set if the object\'s state is LOADING or DONE.', 'InvalidStateError'); this._c.responseType = v; }
    get timeout() { return this._c.timeout; } set timeout(v) { this._c.timeout = +v || 0; }
    get withCredentials() { return this._c.withCredentials; } set withCredentials(v) { this._c.withCredentials = !!v; }
    get responseText() { if (this._c.responseType != '' && this._c.responseType != 'text') throw DE("Failed to read the 'responseText' property from 'XMLHttpRequest': The value is only accessible if the object's 'responseType' is '' or 'text' (was '" + this._c.responseType + "').", 'InvalidStateError'); return tx(this); }
    get responseXML() { var ty = this._c.mime || (this._r.h && this._r.h.get('content-type')) || ''; if (this._r.readyState != 4 || !(this._c.responseType == 'document' || /xml/i.test(ty))) return null; if (!this._r.xml) this._r.xml = new g.DOMParser().parseFromString(tx(this), /html/i.test(ty) && !/xml/i.test(ty) ? 'text/html' : 'text/xml'); return this._r.xml; }
    get response() {
      var r = this._r, k = this._c.responseType; if (k == '' || k == 'text') return tx(this);
      if (r.readyState != 4 || r.fallo) return null; if (r.resp !== undefined) return r.resp;
      if (k == 'json') { try { r.resp = JSON.parse(tx(this)); } catch (e) { r.resp = null; } } else if (k == 'document') r.resp = this.responseXML;
      else { var u = junta(r.c.length ? r.c : [new U8(0)]); r.resp = k == 'arraybuffer' ? u.slice().buffer : new g.Blob([u], { type: this._c.mime || (r.h && r.h.get('content-type')) || '' }); } return r.resp;
    }
  }
  function tx(x) { var r = x._r; if (r.tx !== null) return r.tx; if (!r.c.length) return ''; var cs = /charset="?([\w-]+)/i.exec(x._c.mime || (r.h && r.h.get('content-type')) || ''), d; if (r.c.length > 1) r.c = [junta(r.c)]; try { d = new g.TextDecoder(cs ? cs[1] : 'utf-8'); } catch (e) { d = new g.TextDecoder(); } return r.tx = d.decode(r.c[0], { stream: r.readyState < 4 }); }
  function prog(o, n, a, b) { o.dispatchEvent(new g.ProgressEvent(n, { loaded: a || 0, total: b || 0, lengthComputable: !!b })); }
  lee(XMLHttpRequest, ['readyState', 'status', 'statusText', 'responseURL']); evento(XMLHttpRequest, ['readystatechange']);
  ['UNSENT', 'OPENED', 'HEADERS_RECEIVED', 'LOADING', 'DONE'].forEach(function (k, i) { [XMLHttpRequest, XMLHttpRequest.prototype].forEach(function (o) { Object.defineProperty(o, k, { value: i, enumerable: true }); }); });
  nombre(XMLHttpRequest, 'XMLHttpRequest');

  // ------------------------------------------------------------ EventSource (texto que va llegando)
  class EventSource extends g.EventTarget {
    constructor(u, i) {
      super(); var t = this, r = { url: '', readyState: 0, withCredentials: !!(i && i.withCredentials) }; hide(this, '_r', r); hide(this, '_c', { id: 0, rel: 0, ult: '', espera: 3000 });
      try { r.url = new g.URL(String(u), g.document.baseURI || g.location.href).href; } catch (e) { throw DE("Failed to construct 'EventSource': Cannot open an EventSource to '" + u + "'. The URL is invalid.", 'SyntaxError'); }
      setTimeout(function () { conecta(t); }, 0);
    }
    close() { var c = this._c; this._r.readyState = 2; if (c.rel) clearTimeout(c.rel); if (c.id > 0) { net2(1, c.id); vivas.delete(c.id); c.id = 0; } }
  }
  function conecta(t) {
    var r = t._r, c = t._c; if (r.readyState == 2) return;
    var h = new Headers({ accept: 'text/event-stream', 'cache-control': 'no-cache' }), dec = new g.TextDecoder(), buf = '', dat = [], tipo = '', ult = c.ult; if (c.ult) h.set('last-event-id', c.ult);
    var otra = function () { c.id = 0; if (r.readyState == 2) return; r.readyState = 0; t.dispatchEvent(new g.Event('error')); if (r.readyState == 2) return; c.rel = setTimeout(function () { conecta(t); }, c.espera); };
    var muere = function () { t.close(); t.dispatchEvent(new g.Event('error')); };
    h._m.delete('cache-control');
    c.id = pide(r.url, 'GET', null, h, 'cors', r.withCredentials ? 'include' : 'same-origin', 'follow', function (k, n, a, b) {
      if (r.readyState == 2) return;
      if (k == 1) { var cb = cabeceras(a, true, false); if ((n & 0xffff) != 200 || !/^text\/event-stream/i.test(cb.get('content-type') || '')) { muere(); return; } c.origen = new g.URL(b).origin; r.readyState = 1; t.dispatchEvent(new g.Event('open')); return; }
      if (k >= 3) { otra(); return; }
      buf += dec.decode(rawbytes(a), { stream: true }); var i;
      while ((i = buf.search(/\r\n|\n|\r(?!$)/)) >= 0) {
        var l = buf.slice(0, i); buf = buf.slice(i + (buf.substr(i, 2) == '\r\n' ? 2 : 1));
        if (l === '') { c.ult = ult; if (dat.length) { var e = new g.MessageEvent(tipo || 'message', { data: dat.join('\n'), lastEventId: ult, origin: c.origen }); dat = []; tipo = ''; t.dispatchEvent(e); if (r.readyState == 2) return; } tipo = ''; continue; }
        if (l[0] == ':') continue;
        var p = l.indexOf(':'), f = p < 0 ? l : l.slice(0, p), v = p < 0 ? '' : l.slice(p + 1); if (v[0] == ' ') v = v.slice(1);
        if (f == 'data') dat.push(v); else if (f == 'event') tipo = v; else if (f == 'id') { if (v.indexOf('\0') < 0) ult = v; } else if (f == 'retry' && /^\d+$/.test(v)) c.espera = +v;
      }
    });
    if (c.id < 0) muere();
  }
  lee(EventSource, ['url', 'readyState', 'withCredentials']); evento(EventSource, ['open', 'message', 'error']);
  ['CONNECTING', 'OPEN', 'CLOSED'].forEach(function (k, i) { [EventSource, EventSource.prototype].forEach(function (o) { Object.defineProperty(o, k, { value: i, enumerable: true }); }); });
  nombre(EventSource, 'EventSource');

  hide(g.navigator, 'sendBeacon', function (u, d) { try { var c = cuerpo(d), h = new Headers(); if (c[1]) h.set('content-type', c[1]); return pide(new g.URL(String(u), g.location.href).href, 'POST', c[0] ? junta(c[0].c.length ? c[0].c : [new U8(0)]) : null, h, 'no-cors', 'include', 'follow', function () {}) > 0; } catch (e) { return false; } });

  // ------------------------------------------------------------ WebSocket (SOMA_982): 11 abierta, 12 texto, 13 binario, 14 cerrada
  class CloseEvent extends g.Event { constructor(t, o) { super(t, o); o = o || {}; hide(this, '_r', { code: (o.code || 0) & 65535, reason: o.reason === undefined ? '' : String(o.reason), wasClean: !!o.wasClean }); } }
  lee(CloseEvent, ['code', 'reason', 'wasClean']); nombre(CloseEvent, 'CloseEvent');
  class WebSocket extends g.EventTarget {
    constructor(u, protos) {
      super(); if (!arguments.length) throw new TypeError("Failed to construct 'WebSocket': 1 argument required, but only 0 present.");
      var url; try { url = new g.URL(String(u), g.document.baseURI || g.location.href); } catch (e) { throw DE("Failed to construct 'WebSocket': The URL '" + u + "' is invalid.", 'SyntaxError'); }
      var h = url.href; if (/^http/i.test(h)) h = 'ws' + h.slice(4);
      if (!/^wss?:/i.test(h)) throw DE("Failed to construct 'WebSocket': The URL's scheme must be either 'http', 'https', 'ws', or 'wss'. '" + url.protocol + "' is not allowed.", 'SyntaxError');
      if (h.indexOf('#') >= 0) throw DE("Failed to construct 'WebSocket': The URL contains a fragment identifier.", 'SyntaxError');
      var l = protos === undefined ? [] : typeof protos == 'object' && protos ? Array.from(protos, String) : [String(protos)];
      l.forEach(function (p, i) { if (!NOMV.test(p) || l.indexOf(p) != i) throw DE("Failed to construct 'WebSocket': The subprotocol '" + p + "' is invalid.", 'SyntaxError'); });
      if (/^ws:/i.test(h) && g.location.protocol == 'https:' && !/^(localhost|127\.\d+\.\d+\.\d+|\[::1\])$/.test(url.hostname)) throw DE("Failed to construct 'WebSocket': An insecure WebSocket connection may not be initiated from a page loaded over HTTPS.", 'SecurityError');
      hide(this, '_r', { url: h, readyState: 0, bufferedAmount: 0, extensions: '', protocol: '' }); hide(this, '_b', 'blob'); var t = this, r = this._r, id = net3(3, 0, h, l.join(', '), '', 0);
      var fin = function (c, z, bien) { var antes = r.readyState; r.readyState = 3; if (!bien && !antes) t.dispatchEvent(new g.Event('error')); t.dispatchEvent(new CloseEvent('close', { code: c, reason: z, wasClean: bien })); };
      hide(this, '_i', id); if (id < 0) { setTimeout(function () { fin(1006, '', false); }, 0); return; }
      vivas.set(id, function (c, n, a, b) {
        if (c == 11) { if (r.readyState) return; r.readyState = 1; r.protocol = a; t.dispatchEvent(new g.Event('open')); }
        else if (c == 12 || c == 13) { if (r.readyState != 1 && r.readyState != 2) return; var d = c == 12 ? utf8dec(rawbytes(a), false, true, 0) : rawbytes(a); if (c == 13) d = t._b == 'arraybuffer' ? d.buffer : new g.Blob([d]); t.dispatchEvent(new g.MessageEvent('message', { data: d, origin: url.origin.replace(/^http/, 'ws') })); }
        else if (c == 14) fin(n & 65535, b, !!(n >> 16));
      });
    }
    get binaryType() { return this._b; }
    set binaryType(v) { if (v == 'blob' || v == 'arraybuffer') this._b = v; }
    send(d) {
      var r = this._r, t = this; if (!r.readyState) throw DE("Failed to execute 'send' on 'WebSocket': Still in CONNECTING state.", 'InvalidStateError');
      if (r.readyState != 1) return;
      if (d instanceof g.Blob) { this._f = (this._f || Promise.resolve()).then(function () { return d.arrayBuffer(); }).then(function (b) { net3(4, t._i, '', '', rawstr(new U8(b)), 1); }); return; }
      var bin = d instanceof g.ArrayBuffer || g.ArrayBuffer.isView(d), m = bin ? rawstr(d instanceof g.ArrayBuffer ? new U8(d) : new U8(d.buffer, d.byteOffset, d.byteLength)) : rawstr(utf8enc(String(d)));
      if (this._f) { this._f = this._f.then(function () { net3(4, t._i, '', '', m, bin); }); return; }
      net3(4, this._i, '', '', m, bin);
    }
    close(c, z) {
      if (c !== undefined) { c = c >>> 0 & 65535; if (c != 1000 && (c < 3000 || c > 4999)) throw DE("Failed to execute 'close' on 'WebSocket': The close code must be either 1000, or between 3000 and 4999. " + c + ' is neither.', 'InvalidAccessError'); }
      var u = z === undefined ? new U8(0) : utf8enc(String(z)); if (u.length > 123) throw DE("Failed to execute 'close' on 'WebSocket': The close reason must not be greater than 123 UTF-8 bytes.", 'SyntaxError');
      var r = this._r; if (r.readyState > 1) return;
      r.readyState = 2; var b = new U8(c === undefined ? 0 : 2 + u.length); if (b.length) { b[0] = c >> 8; b[1] = c & 255; b.set(u, 2); }
      var i = this._i; if (this._f) this._f.then(function () { net3(5, i, '', '', rawstr(b), 0); }); else net3(5, i, '', '', rawstr(b), 0);
    }
  }
  lee(WebSocket, ['url', 'readyState', 'bufferedAmount', 'extensions', 'protocol']); evento(WebSocket, ['open', 'message', 'error', 'close']);
  ['CONNECTING', 'OPEN', 'CLOSING', 'CLOSED'].forEach(function (k, i) { [WebSocket, WebSocket.prototype].forEach(function (o) { Object.defineProperty(o, k, { value: i, enumerable: true }); }); });
  nombre(WebSocket, 'WebSocket');
  // SOMA_1316: en Response y en Request, no en una clase de la que heredan: hay quien los busca ahi para envolverlos
  [g.Response, g.Request].forEach(function (C) { var q = Object.getPrototypeOf(C.prototype); if (q !== Object.prototype) Object.getOwnPropertyNames(q).forEach(function (k) { if (k != 'constructor' && k[0] != '_' && !Object.prototype.hasOwnProperty.call(C.prototype, k)) Object.defineProperty(C.prototype, k, Object.getOwnPropertyDescriptor(q, k)); }); });
})(this);
