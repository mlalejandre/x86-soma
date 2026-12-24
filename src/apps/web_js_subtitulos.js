// SOMA_1039: subtitulos: <track>, video.textTracks, TextTrack, VTTCue y los archivos WebVTT. Antes habia unas pistas de mentira, sin sus avisos ni VTTCue: el
// reproductor de Vimeo daba por hecho que no se podia ver el video. La pista que esta en "showing" la pinta SOMA encima de la imagen: __medio(23, el, arriba, ..., texto).
(function (g) {
  'use strict';
  var M = g.__medioSub, doc = g.document, HM = g.HTMLMediaElement, TE = g.HTMLTrackElement, ET = g.EventTarget; delete g.__medioSub; if (!M || !HM || !TE) return;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); };
  var acc = function (o, k, f, s) { Object.defineProperty(o, k, { get: f, set: s, configurable: true, enumerable: true }); };
  var ve = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: true }); };
  var err = function (m, n) { return new g.DOMException(m, n); }, FE = g.fetch, ya = false, haz = function (C, f) { ya = true; try { var o = new C(); f(o); return o; } finally { ya = false; } };
  var pon = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); hide(g, n, C); };
  var on = function (C, l) { l.split(' ').forEach(function (k) { acc(C.prototype, 'on' + k, function () { return this['_on' + k] || null; }, function (f) { hide(this, '_on' + k, typeof f == 'function' ? f : null); }); }); };
  var avisa = function (o, t, x) { g.setTimeout(function () { var e = new g.Event(t); if (x !== undefined) Object.defineProperty(e, 'track', { value: x, enumerable: true }); o.dispatchEvent(e); }, 0); };
  var solo = function () { if (!ya) throw new TypeError('Illegal constructor'); };

  // ------------------------------------------------------------ las frases
  class TextTrackCue extends ET {
    constructor() { super(); if (new.target === TextTrackCue) throw new TypeError('Illegal constructor'); hide(this, '_t', null); hide(this, '_v', false); }
    get track() { return this._t; }
  }
  var num = function (v, q, k) { v = +v; if (v !== v || (v == -Infinity)) throw new TypeError("Failed to " + q + " '" + k + "' on 'VTTCue': The provided double value is non-finite."); return v; };
  class VTTCue extends TextTrackCue {
    constructor(a, b, t) { super(); if (arguments.length < 3) throw new TypeError("Failed to construct 'VTTCue': 3 arguments required, but only " + arguments.length + ' present.'); hide(this, '_a', num(a, 'construct', 'startTime')); hide(this, '_b', num(b, 'construct', 'endTime')); hide(this, '_x', String(t)); hide(this, '_p', { id: '', pauseOnExit: false, region: null, vertical: '', snapToLines: true, line: 'auto', position: 'auto', size: 100, align: 'center' }); }
    get startTime() { return this._a; } set startTime(v) { this._a = num(v, 'set', 'startTime'); cambia(this); }
    get endTime() { return this._b; } set endTime(v) { this._b = num(v, 'set', 'endTime'); cambia(this); }
    get text() { return this._x; } set text(v) { this._x = String(v); cambia(this); }
    getCueAsHTML() { return arbol(this._x); }
  }
  ['id', 'pauseOnExit', 'region', 'vertical', 'snapToLines', 'line', 'position', 'size', 'align'].forEach(function (k) { acc(VTTCue.prototype, k, function () { return this._p[k]; }, function (v) {
    if (k == 'align' && !/^(start|center|end|left|right)$/.test(v) || k == 'vertical' && !/^(|rl|lr)$/.test(v)) return; if ((k == 'size' || k == 'position' && v != 'auto') && !(+v >= 0 && +v <= 100)) throw err("Failed to set the '" + k + "' property on 'VTTCue': The value provided (" + v + ') is outside the range [0, 100].', 'IndexSizeError');
    this._p[k] = k == 'id' ? String(v) : k == 'pauseOnExit' || k == 'snapToLines' ? !!v : k == 'size' ? +v : v; cambia(this); }); });
  on(TextTrackCue, 'enter exit'); pon(TextTrackCue, 'TextTrackCue'); pon(VTTCue, 'VTTCue');
  class VTTRegion { constructor() { this.id = ''; this.width = 100; this.lines = 3; this.regionAnchorX = 0; this.regionAnchorY = 100; this.viewportAnchorX = 0; this.viewportAnchorY = 100; this.scroll = ''; } } pon(VTTRegion, 'VTTRegion');
  var ENT = { amp: '&', lt: '<', gt: '>', nbsp: '\u00a0', lrm: '\u200e', rlm: '\u200f', quot: '"' };
  var ent = function (s) { return s.replace(/&(?:#(\d+)|#x([\da-f]+)|(\w+));/gi, function (t, d, x, n) { if (n) return n in ENT ? ENT[n] : t; try { return String.fromCodePoint(d ? +d : parseInt(x, 16)); } catch (e) { return t; } }); };
  function arbol(s) {
    var f = doc.createDocumentFragment(), p = f, r = /<(\/?)([a-z]+)((?:\.[^\s<>.]+)*)(?:\s+([^>]*))?>|<[\d:.]*>|[^<]+|</gi, m, n, T = { b: 'b', i: 'i', u: 'u', ruby: 'ruby', rt: 'rt', c: 'span', v: 'span', lang: 'span' };
    while ((m = r.exec(s))) {
      if (m[2] === undefined || m[0][0] != '<' || m[0] == '<') { if ((n = /^<(?:(\d{2,}):)?(\d\d):(\d\d)\.(\d{3})>$/.exec(m[0]))) p.appendChild(doc.createProcessingInstruction('timestamp', (n[1] || '00') + ':' + n[2] + ':' + n[3] + '.' + n[4])); else if (!/^<[\d:.]*>$/.test(m[0])) p.appendChild(doc.createTextNode(ent(m[0]))); continue; }
      n = m[2].toLowerCase(); if (!(n in T)) continue;
      if (m[1]) { var q = p; while (q !== f && q._vtt != n) q = q.parentNode; if (q !== f) p = q.parentNode; continue; }
      var e = doc.createElement(T[n]); hide(e, '_vtt', n); if (m[3]) e.className = m[3].slice(1).replace(/\./g, ' '); if (m[4] && n == 'v') e.title = ent(m[4].trim()); if (m[4] && n == 'lang') e.lang = m[4].trim(); p.appendChild(e); p = e;
    }
    return f;
  }
  var llano = function (s) { return ent(s.replace(/<[^<>]*>/g, '')); };

  // ------------------------------------------------------------ WebVTT
  var HORA = /^\s*(?:(\d{2,}):)?([0-5]\d):([0-5]\d)[.,](\d{3})\s*-->\s*(?:(\d{2,}):)?([0-5]\d):([0-5]\d)[.,](\d{3})(?:\s+(.*))?$/;
  function lee(s) {                                                       // null: no es un WebVTT
    s = s.replace(/^\uFEFF/, '').replace(/\r\n?/g, '\n').replace(/\0/g, '\uFFFD'); if (!/^WEBVTT(?:[ \t\n]|$)/.test(s)) return null;
    var o = [], L = s.split('\n'), i = 1; while (i < L.length && L[i].trim() !== '' && L[i].indexOf('-->') < 0) i++;
    while (i < L.length) {
      while (i < L.length && L[i].trim() === '') i++; if (i >= L.length) break;
      var id = '', m; if (L[i].indexOf('-->') < 0) { if (/^(NOTE|STYLE|REGION)(\s|$)/.test(L[i])) { while (i < L.length && L[i].trim() !== '') i++; continue; } id = L[i++]; }
      if (i >= L.length || !(m = HORA.exec(L[i]))) { while (i < L.length && L[i].trim() !== '') i++; continue; }
      i++; var t = []; while (i < L.length && L[i] !== '' && L[i].indexOf('-->') < 0) t.push(L[i++]);
      var c = new VTTCue((+m[1] || 0) * 3600 + +m[2] * 60 + +m[3] + m[4] / 1000, (+m[5] || 0) * 3600 + +m[6] * 60 + +m[7] + m[8] / 1000, t.join('\n')); c._p.id = id;
      (m[9] || '').split(/\s+/).forEach(function (x) { var k = x.indexOf(':'); if (k < 1) return; var n = x.slice(0, k), v = x.slice(k + 1).split(',')[0]; try {
        if (n == 'line') { var pc = /%$/.test(v); if (/^-?[\d.]+%?$/.test(v)) { c._p.line = parseFloat(v); c._p.snapToLines = !pc; } } else if (n == 'position' || n == 'size') { if (/^[\d.]+%$/.test(v)) c[n] = parseFloat(v); } else if (n == 'align' || n == 'vertical') c[n] = v; } catch (e) {} });
      o.push(c);
    }
    return o;
  }

  // ------------------------------------------------------------ las listas y la pista
  class TextTrackCueList { constructor() { solo(); hide(this, '_l', []); } get length() { return this._l.length; } getCueById(i) { i = String(i); if (!i) return null; return this._l.find(function (c) { return c.id == i; }) || null; } [Symbol.iterator]() { return this._l[Symbol.iterator](); } }
  var orden = function (l) { var a = l._n || 0; for (var i = 0; i < Math.max(a, l._l.length); i++) { if (i < l._l.length) { if (l[i] !== l._l[i]) Object.defineProperty(l, i, { value: l._l[i], configurable: true, enumerable: true }); } else delete l[i]; } hide(l, '_n', l._l.length); return l; };
  var MODOS = { disabled: 1, hidden: 1, showing: 1 };
  class TextTrack extends ET {
    constructor() { super(); solo(); hide(this, '_m', 'disabled'); hide(this, '_c', haz(TextTrackCueList, function () {})); hide(this, '_ac', haz(TextTrackCueList, function () {})); hide(this, '_e', null); hide(this, '_d', null); hide(this, '_k', 'subtitles'); hide(this, '_lb', ''); hide(this, '_lg', ''); hide(this, '_i', ''); }
    get kind() { if (!this._e) return this._k; var k = (this._e.getAttribute('kind') || '').toLowerCase(); return k == '' ? 'subtitles' : /^(subtitles|captions|descriptions|chapters|metadata)$/.test(k) ? k : 'metadata'; }
    get label() { return this._e ? this._e.getAttribute('label') || '' : this._lb; } get language() { return this._e ? this._e.getAttribute('srclang') || '' : this._lg; } get id() { return this._e ? this._e.id : this._i; } get inBandMetadataTrackDispatchType() { return ''; }
    get mode() { return this._m; } set mode(v) { v = String(v); if (!(v in MODOS) || v == this._m) return; this._m = v; if (this._e && v != 'disabled') carga(this._e); var h = this._d; if (h) { if (h._tt) avisa(h._tt, 'change'); mira(h); } }
    get cues() { return this._m == 'disabled' ? null : this._c; } get activeCues() { return this._m == 'disabled' ? null : this._ac; }
    addCue(c) { if (!(c instanceof TextTrackCue)) throw new TypeError("Failed to execute 'addCue' on 'TextTrack': parameter 1 is not of type 'TextTrackCue'."); if (c._t) c._t.removeCue(c); c._t = this; mete(this, c); orden(this._c); if (this._d) mira(this._d); }
    removeCue(c) { var i = this._c._l.indexOf(c); if (i < 0) throw err("Failed to execute 'removeCue' on 'TextTrack': The specified cue is not listed in the TextTrack's list of cues.", 'NotFoundError'); this._c._l.splice(i, 1); c._t = null; c._v = false; orden(this._c); if (this._d) mira(this._d); }
  }
  function mete(t, c) { var l = t._c._l, a = 0, b = l.length; while (a < b) { var m = (a + b) >> 1; if (l[m]._a < c._a || (l[m]._a == c._a && l[m]._b >= c._b)) a = m + 1; else b = m; } l.splice(a, 0, c); }
  function cambia(c) { var t = c._t; if (!t) return; var i = t._c._l.indexOf(c); if (i >= 0) { t._c._l.splice(i, 1); mete(t, c); orden(t._c); } if (t._d) mira(t._d); }
  class TextTrackList extends ET { constructor() { super(); solo(); hide(this, '_l', []); } get length() { sinc(this._d); return this._l.length; } getTrackById(i) { sinc(this._d); i = String(i); return this._l.find(function (t) { return t.id == i; }) || null; } [Symbol.iterator]() { sinc(this._d); return this._l[Symbol.iterator](); } }
  on(TextTrack, 'cuechange'); on(TextTrackList, 'change addtrack removetrack'); pon(TextTrackCueList, 'TextTrackCueList'); pon(TextTrack, 'TextTrack'); pon(TextTrackList, 'TextTrackList');

  // ------------------------------------------------------------ <track>
  function pista(e) { if (!e._p1039) hide(e, '_p1039', haz(TextTrack, function (t) { t._e = e; })); return e._p1039; }
  function carga(e) {
    var u = e.getAttribute('src'), t = pista(e); if (!u || t._d === null || t._m == 'disabled') return; try { u = new g.URL(u, doc.baseURI).href; } catch (x) { return; }
    if (e._u1039 == u) return; hide(e, '_u1039', u); hide(e, '_r1039', 1); t._c._l.forEach(function (c) { c._t = null; }); t._c._l.length = 0; orden(t._c);
    var mal = function () { if (e._u1039 != u) return; hide(e, '_r1039', 3); avisa(e, 'error'); };
    FE.call(g, u, { credentials: t._d.crossOrigin == 'use-credentials' ? 'include' : 'same-origin' }).then(function (r) { if (!r.ok) throw 0; return r.arrayBuffer(); }).then(function (b) { if (e._u1039 != u) return; var l = lee(new g.TextDecoder().decode(b)); if (!l) { mal(); return; } l.forEach(function (c) { c._t = t; mete(t, c); }); orden(t._c); hide(e, '_r1039', 2); avisa(e, 'load'); if (t._d) mira(t._d); }).catch(mal);
  }
  acc(TE.prototype, 'track', function () { var t = pista(this), p = this.parentNode; if (p instanceof HM) lista(p); return t; }, undefined);
  acc(TE.prototype, 'kind', function () { return pista(this).kind; }, function (v) { this.setAttribute('kind', v); });
  acc(TE.prototype, 'readyState', function () { return this._r1039 || 0; }, undefined);
  var AT = TE.prototype.setAttribute || g.Element.prototype.setAttribute; hide(TE.prototype, 'setAttribute', function setAttribute(k) { var r = AT.apply(this, arguments); if (String(k).toLowerCase() == 'src') carga(this); return r; });
  acc(TE.prototype, 'src', function () { var v = this.getAttribute('src'); if (!v) return ''; try { return new g.URL(v, doc.baseURI).href; } catch (e) { return v; } }, function (v) { this.setAttribute('src', v); });

  // ------------------------------------------------------------ las pistas de un elemento
  function sinc(h) {                                                      // la lista al dia con sus <track>, y la que hay que ensenar de entrada
    var L = h._tt, hijos = [], c = h.firstElementChild; for (; c; c = c.nextElementSibling) if (c.tagName == 'TRACK') hijos.push(pista(c)); var nue = hijos.concat(h._ex), v = L._l;
    if (nue.length == v.length && nue.every(function (t, i) { return t === v[i]; })) return; L._l = nue; orden(L);
    v.forEach(function (t) { if (nue.indexOf(t) < 0) { t._d = null; avisa(L, 'removetrack', t); } }); nue.forEach(function (t) { if (v.indexOf(t) >= 0) return; t._d = h; avisa(L, 'addtrack', t); if (t._e && t._m == 'disabled' && t._e.hasAttribute('default') && !nue.some(function (x) { return x !== t && x._m == 'showing' && /^(sub|cap)/.test(x.kind); })) t.mode = /^(sub|cap)/.test(t.kind) ? 'showing' : 'hidden'; else if (t._e) carga(t._e); });
    if (nue.length && !h._oi) { hide(h, '_oi', true); ['timeupdate', 'seeked', 'playing', 'pause', 'ended', 'emptied', 'loadedmetadata'].forEach(function (k) { h.addEventListener(k, function () { if (k == 'playing') h._su = null; sinc(h); mira(h); }); }); }
  }
  function lista(h) { if (!h._tt) { hide(h, '_ex', []); hide(h, '_tt', haz(TextTrackList, function (l) { hide(l, '_d', h); })); } sinc(h); return h._tt; }
  acc(HM.prototype, 'textTracks', function () { return lista(this); }, undefined);
  ve(HM.prototype, 'addTextTrack', function addTextTrack(k, lb, lg) { k = String(k); if (!/^(subtitles|captions|descriptions|chapters|metadata)$/.test(k)) throw new TypeError("Failed to execute 'addTextTrack' on 'HTMLMediaElement': The provided value '" + k + "' is not a valid enum value of type TextTrackKind."); lista(this); var t = haz(TextTrack, function (t) { t._k = k; t._lb = lb === undefined ? '' : String(lb); t._lg = lg === undefined ? '' : String(lg); t._m = 'hidden'; }); this._ex.push(t); sinc(this); return t; });
  ['HTMLVideoElement', 'HTMLAudioElement'].forEach(function (n) { var p = g[n] && g[n].prototype; if (p) ['textTracks', 'addTextTrack'].forEach(function (k) { if (Object.prototype.hasOwnProperty.call(p, k)) delete p[k]; }); });

  // que frases tocan ahora: enter, exit, cuechange, y lo que se ve
  function mira(h) {
    if (h._mi) return; hide(h, '_mi', true);
    try {
      var t = h.currentTime, sig = Infinity, tx = [], arriba = 0, anda = !h.paused && !h.ended && h.readyState > 1, hay = h.readyState > 0;
      h._tt._l.forEach(function (p) {
        if (p._m == 'disabled') { if (p._ac._l.length) { p._ac._l.forEach(function (c) { c._v = false; }); p._ac._l = []; orden(p._ac); } return; }
        var l = p._c._l, ac = [], ca = false; for (var i = 0; i < l.length; i++) { var c = l[i]; if (c._a > t) { sig = Math.min(sig, c._a); break; } if (hay && c._b > t) { ac.push(c); sig = Math.min(sig, c._b); } }
        p._ac._l.forEach(function (c) { if (ac.indexOf(c) < 0) { c._v = false; ca = true; avisa(c, 'exit'); if (c._p && c._p.pauseOnExit && anda) h.pause(); } }); ac.forEach(function (c) { if (!c._v) { c._v = true; ca = true; avisa(c, 'enter'); } });
        if (ca) { p._ac._l = ac; orden(p._ac); avisa(p, 'cuechange'); if (p._e) avisa(p._e, 'cuechange'); }
        if (p._m == 'showing' && /^(sub|cap)/.test(p.kind)) ac.forEach(function (c) { tx.push(llano(c._x)); var q = c._p; if (q && q.line !== 'auto' && (q.snapToLines ? q.line >= 0 && q.line < 6 : q.line < 50)) arriba = 1; });
      });
      var s = tx.join('\n'); if (s !== (h._su || '')) { hide(h, '_su', s); M(23, h, arriba, 0, 0, 0, 0, s); }
      if (h._re) { g.clearTimeout(h._re); h._re = 0; } if (anda && sig - t < 1) hide(h, '_re', g.setTimeout(function () { h._re = 0; mira(h); }, Math.max(10, (sig - t) * 1000 + 5)));
    } finally { h._mi = false; }
  }
  // los que traen su <track default> de la pagina, sin que nadie pregunte
  M.sub = function (h) { if (h.getElementsByTagName('track').length) lista(h); };
})(this);
