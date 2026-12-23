// SOMA_1010_LETRAS: document.fonts y FontFace de verdad. __fte(op, i, x): 0 [familia, w0, w1, sin grosor, cursiva, estado, rango, se ve] de la fuente i o null;
// 1 pidela; 2 pon una (x: el cuerpo de un @font-face), escondida: devuelve su numero o -1; 3 escondela (x) o ensenala. Estado: 0 sin pedir, 1 en camino, 2 puesta, 3 fallo
(function (g) {
  'use strict';
  var N = g.__fte, doc = g.document; delete g.__fte; if (!doc) return;
  var SIN = !N; if (SIN) N = function (op) { return op == 0 ? null : op == 2 ? -2 : 0; };                                    // SOMA_1014: sin maquetador (jsrun): no hay fuentes que cargar; las que se crean se dan por cargadas
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); };
  var D = new WeakMap(), css = [], mias = new Set(), mirando = false, esperan = [], enCamino = new Set(), listo = null, ES = ['unloaded', 'loading', 'loaded', 'error'];
  var fallo = function (n, m) { return new DOMException(m, n); };
  var d = function (f) { var r = D.get(f); if (!r) throw new TypeError('Illegal invocation'); return r; };
  var nueva = function (F, i) { var r = { i: i, st: 'unloaded', desc: { style: 'normal', weight: 'normal', stretch: 'normal', unicodeRange: 'U+0-10FFFF', variant: 'normal', featureSettings: 'normal', variationSettings: 'normal', display: 'auto', ascentOverride: 'normal', descentOverride: 'normal', lineGapOverride: 'normal', sizeAdjust: '100%' }, fam: '', src: '' }; r.p = new Promise(function (a, b) { r.ok = a; r.mal = b; }); r.p.catch(function () {}); D.set(F, r); return r; };
  var base = null;
  class FontFace {
    constructor(familia, fuente, desc) {
      if (familia === D) { base = nueva(this, fuente); return; }
      if (arguments.length < 2) throw new TypeError("Failed to construct 'FontFace': 2 arguments required, but only " + arguments.length + ' present.');
      var r = nueva(this, -1); r.fam = String(familia); for (var k in r.desc) if (desc && desc[k] !== undefined) r.desc[k] = String(desc[k]);
      if (fuente instanceof ArrayBuffer || ArrayBuffer.isView(fuente)) { var u = fuente instanceof ArrayBuffer ? new Uint8Array(fuente) : new Uint8Array(fuente.buffer, fuente.byteOffset, fuente.byteLength); r.src = 'url("data:font/sfnt;base64,' + u.toBase64() + '")'; r.dato = 1; carga(this, r); if (N(0, r.i) && N(0, r.i)[5] == 2) fin(this, r, 2); }
      else { r.src = String(fuente); if (!/(url|local)\(/i.test(r.src)) { r.st = 'error'; r.mal(fallo('SyntaxError', "The source provided ('" + r.src + "') could not be parsed as a value list.")); } }
    }
    get family() { return d(this).fam; } set family(v) { d(this).fam = String(v); }
    get status() { return d(this).st; }
    get loaded() { return d(this).p; }
    load() { var r = d(this); if (r.st == 'unloaded') carga(this, r); return r.p; }
  }
  Object.keys(nueva({}, -1).desc).forEach(function (k) { Object.defineProperty(FontFace.prototype, k, { get: Object.getOwnPropertyDescriptor({ get [k]() { return d(this).desc[k]; } }, k).get, set: function (v) { d(this).desc[k] = String(v); }, enumerable: true, configurable: true }); });
  Object.defineProperty(FontFace.prototype, Symbol.toStringTag, { value: 'FontFace', configurable: true }); hide(g, 'FontFace', FontFace);
  // da de alta en el motor una creada con new FontFace
  function alta(f, r) {
    if (r.i >= 0 || r.st == 'error') return r.i >= 0;
    var a = doc.createElement('a'), s = r.src.replace(/url\(\s*(?:"([^"]*)"|'([^']*)'|([^)]*?))\s*\)/gi, function (t, x, y, z) { var u = x || y || z || ''; if (/^data:/i.test(u)) return 'url("' + u + '")' + (r.dato ? ' format("truetype")' : ''); a.href = u; return 'url("' + a.href + '")' + (/^blob:/i.test(u) ? ' format("truetype")' : ''); });
    if (!/format\(/i.test(s)) s = s.replace(/(url\("[^"]*"\))/g, '$1 format("woff2")');
    r.i = N(2, 0, 'font-family:"' + r.fam.replace(/^(["'])(.*)\1$/, '$2').replace(/["\\]/g, '') + '";src:' + s + ';font-weight:' + r.desc.weight + ';font-style:' + r.desc.style + (/^U\+0+-10FFFF$/i.test(r.desc.unicodeRange) ? '' : ';unicode-range:' + r.desc.unicodeRange)); return r.i >= 0;
  }
  function carga(f, r) { if (r.st == 'error') return; if (SIN) { fin(f, r, 2); return; } if (r.i < 0 && !alta(f, r)) { r.st = 'loading'; setTimeout(function () { fin(f, r, 3); }, 0); return; } N(1, r.i); pasa(f, r); if (!de(f)) esperan.push([f, r]); mira(); }
  function pasa(f, r) { if (r.st != 'unloaded') return; r.st = 'loading'; if (de(f)) { if (!enCamino.size) aviso('loading', []); enCamino.add(f); } }
  function fin(f, r, e) { if (r.st == 'loaded' || (r.st == 'error' && e == 3)) return; r.st = ES[e]; if (e == 2) r.ok(f); else r.mal(r.dato ? fallo('SyntaxError', 'Invalid font data in ArrayBuffer.') : fallo('NetworkError', 'A network error occurred.')); }
  var S, C = [], Cm = [];
  function de(f) { return mias.has(f) || css[d(f).i] === f; }
  // las de las hojas, al dia
  function pon() {
    for (var i = 0, q; (q = N(0, i)); i++) {
      if (q[8]) continue; var f = css[i];
      if (!f) { f = css[i] = new FontFace(D, i); var r = base; r.fam = q[0]; r.desc.weight = q[3] ? 'normal' : q[1] == q[2] ? String(q[1]) : q[1] + ' ' + q[2]; r.desc.style = q[4] ? 'italic' : 'normal'; if (q[6]) r.desc.unicodeRange = q[6].replace(/\s+/g, '').toUpperCase().replace(/(U\+|-)0+(?=[0-9A-F])/g, '$1').replace(/,/g, ', '); }
      D.get(f).ve = q[7];
    }
  }
  function lista() { pon(); return css.filter(function (f) { return f && D.get(f).ve; }).concat([...mias]); }
  function repasa() {
    var h = 0, v = lista(); mias.size; v.concat([...enCamino]).forEach(function (f) { var r = D.get(f); if (r.i < 0 || r.st == 'loaded' || r.st == 'error') return; var e = N(0, r.i)[5]; if (e == 1) { pasa(f, r); h = 1; } else if (e >= 2) fin(f, r, e); else if (r.st == 'loading') h = 1; });
    esperan = esperan.filter(function (x) { var e = N(0, x[1].i)[5]; if (e >= 2) { fin(x[0], x[1], e); return false; } h = 1; return true; });
    return h;
  }
  function acaba() {
    if (!enCamino.size) return; var b = [], m = []; enCamino.forEach(function (f) { (D.get(f).st == 'error' ? m : b).push(f); }); enCamino.clear(); aviso('loadingdone', b); if (m.length) aviso('loadingerror', m);
  }
  function mira() { if (mirando || SIN) return; mirando = true; setTimeout(vuelta, 4); }
  function vuelta() {
    var h = repasa(); if (!h) acaba();
    if (listo && !h && doc.readyState != 'loading' && hojas()) { var l = listo; listo = null; l(S); }
    if (h || listo) setTimeout(vuelta, 16); else mirando = false;
  }
  function hojas() { if (!doc.body) return doc.readyState == 'complete'; void doc.body.offsetWidth; return !repasa(); }
  class FontFaceSetLoadEvent extends g.Event { constructor(t, o) { super(t, o); hide(this, 'fontfaces', Object.freeze([].slice.call(o && o.fontfaces || []))); } }
  hide(g, 'FontFaceSetLoadEvent', FontFaceSetLoadEvent);
  function aviso(t, l) { setTimeout(function () { S.dispatchEvent(new FontFaceSetLoadEvent(t, { fontfaces: l })); }, 0); }
  // de un font abreviado: [familias, grosor, cursiva]
  function parte(x) {
    var e = doc.createElement('i').style; e.font = String(x); if (!e.fontSize) throw fallo('SyntaxError', "Could not resolve '" + x + "' as a font."); var w = e.fontWeight;
    return [(e.fontFamily.match(/"[^"]*"|'[^']*'|[^,]+/g) || []).map(function (s) { return s.trim().replace(/^["']|["']$/g, '').toLowerCase(); }), w == 'bold' ? 700 : +w || 400, /italic|oblique/.test(e.fontStyle)];
  }
  function tiene(u, t) { if (/^U\+0-10FFFF$/i.test(u)) return true; var R = u.split(',').map(function (s) { s = s.trim().slice(2); var p = s.split('-'); return s.indexOf('?') >= 0 ? [parseInt(s.replace(/\?/g, '0'), 16), parseInt(s.replace(/\?/g, 'F'), 16)] : [parseInt(p[0], 16), parseInt(p[1] || p[0], 16)]; }); for (var c of t) { c = c.codePointAt(0); if (R.some(function (r) { return c >= r[0] && c <= r[1]; })) return true; } return false; }
  function busca(x, t) {
    var q = parte(x), v = lista(), s = []; t = t === undefined ? ' ' : String(t);
    q[0].forEach(function (n) {
      var c = v.filter(function (f) { return D.get(f).fam.replace(/^["']|["']$/g, '').toLowerCase() == n; }), m = Infinity;
      c = c.map(function (f) { var r = D.get(f).desc, w = r.weight == 'normal' || r.weight == 'auto' ? [400, 400] : r.weight == 'bold' ? [700, 700] : r.weight.split(' ').map(Number), a = w[0], b = w[1] || a, k = q[1], l = k >= a && k <= b ? 0 : k >= 400 && k <= 500 ? (a > k && a <= 500 ? a - k : b < k ? 1000 + k - b : 2000 + a - k) : k < 400 ? (b < k ? k - b : 1000 + a - k) : a > k ? a - k : 1000 + k - b; l += /italic|oblique/.test(r.style) != q[2] ? 10000 : 0; if (l < m) m = l; return [f, l]; });
      c.forEach(function (p) { if (p[1] == m && tiene(D.get(p[0]).desc.unicodeRange, t)) s.push(p[0]); });
    });
    return s;
  }
  class FontFaceSet extends g.EventTarget {
    constructor() { if (S) throw new TypeError('Illegal constructor'); super(); }
    get size() { return lista().length; }
    get status() { repasa(); return enCamino.size ? 'loading' : 'loaded'; }
    get ready() { if (SIN) return Promise.resolve(this); if (!listo) this._p = new Promise(function (r) { listo = r; }); mira(); return this._p; }
    add(f) { var r = d(f); if (css[r.i] === f && r.i >= 0) throw fallo('InvalidModificationError', "Cannot add a CSS-connected FontFace."); if (mias.has(f)) return this; mias.add(f); if (alta(f, r)) N(3, r.i, 0); if (r.st == 'loading') enCamino.add(f); mira(); return this; }
    delete(f) { var r = D.get(f); if (!r || !mias.delete(f)) return false; enCamino.delete(f); if (r.i >= 0) N(3, r.i, 1); return true; }
    clear() { mias.forEach(function (f) { this.delete(f); }, this); }
    has(f) { return mias.has(f) || lista().indexOf(f) >= 0; }
    load(x, t) { try { var v = busca(x, t); } catch (e) { return Promise.reject(e); } return Promise.all(v.map(function (f) { return f.load(); })); }
    check(x, t) { repasa(); return busca(x, t).every(function (f) { return D.get(f).st == 'loaded'; }); }
    forEach(f, t) { lista().forEach(function (x) { f.call(t, x, x, this); }, this); }
    values() { return new Set(lista()).values(); } keys() { return this.values(); } entries() { return new Set(lista()).entries(); }
  }
  Object.defineProperty(FontFaceSet.prototype, Symbol.iterator, { value: FontFaceSet.prototype.values, writable: true, configurable: true }); Object.defineProperty(FontFaceSet.prototype, Symbol.toStringTag, { value: 'FontFaceSet', configurable: true });
  ['loading', 'loadingdone', 'loadingerror'].forEach(function (t) { var h = null; Object.defineProperty(FontFaceSet.prototype, 'on' + t, { get: function () { return h; }, set: function (f) { if (h) this.removeEventListener(t, h); h = typeof f == 'function' ? f : null; if (h) this.addEventListener(t, h); mira(); }, enumerable: true, configurable: true }); });
  S = new FontFaceSet(); hide(S, '_p', null); var ael = S.addEventListener; hide(S, 'addEventListener', function (t) { ael.apply(this, arguments); mira(); }); hide(g, 'FontFaceSet', FontFaceSet);
  Object.defineProperty(doc, 'fonts', { value: S, configurable: true });
})(this);
