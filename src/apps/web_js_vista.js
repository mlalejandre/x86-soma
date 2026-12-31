// SOMA_962_VISTA: lo que las paginas miran de la pantalla: cuadros (requestAnimationFrame), desplazamiento, tamano de la ventana,
// IntersectionObserver, ResizeObserver y matchMedia. Lo mueve cuadro() en web_page.c llamando a __cuadroEv(que).
(function (g) {
  'use strict';
  var caja = g.__caja, medios = g.__medios, pide = g.__cuadro, rodo = g.__rodo, doc = g.document; if (!caja || !doc) return;
  ['__caja', '__medios', '__cuadro', '__rodo'].forEach(function (k) { delete g[k]; });
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var nombre = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); Object.defineProperty(g, n, { value: C, writable: true, configurable: true, enumerable: false }); };
  var lee = function (C, ks) { ks.forEach(function (k) { Object.defineProperty(C.prototype, k, { configurable: true, enumerable: true, get: function () { return this._r[k]; } }); }); };
  var falla = function (e) { if (g.reportError) g.reportError(e); else setTimeout(function () { throw e; }, 0); };
  var ahora = function () { return g.performance.now(); };

  // ------------------------------------------------------------ requestAnimationFrame: todos los de un cuadro, con la misma hora
  var cola = new Map(), curso = null, num = 0;
  Object.defineProperty(g, 'requestAnimationFrame', { configurable: true, writable: true, enumerable: true, value: function requestAnimationFrame(f) { if (typeof f != 'function') throw new TypeError("Failed to execute 'requestAnimationFrame' on 'Window': parameter 1 is not of type 'Function'."); cola.set(++num, f); pide(1); return num; } });
  Object.defineProperty(g, 'cancelAnimationFrame', { configurable: true, writable: true, enumerable: true, value: function cancelAnimationFrame(i) { cola.delete(i); if (curso) curso.delete(i); } });
  g.webkitRequestAnimationFrame = g.requestAnimationFrame; g.webkitCancelAnimationFrame = g.cancelAnimationFrame;

  // ------------------------------------------------------------ medidas
  class DOMRectReadOnly {
    constructor(x, y, w, h) { hide(this, '_d', [+x || 0, +y || 0, +w || 0, +h || 0]); }
    get x() { return this._d[0]; } get y() { return this._d[1]; } get width() { return this._d[2]; } get height() { return this._d[3]; }
    get left() { return Math.min(this._d[0], this._d[0] + this._d[2]); } get right() { return Math.max(this._d[0], this._d[0] + this._d[2]); }
    get top() { return Math.min(this._d[1], this._d[1] + this._d[3]); } get bottom() { return Math.max(this._d[1], this._d[1] + this._d[3]); }
    toJSON() { return { x: this.x, y: this.y, width: this.width, height: this.height, top: this.top, right: this.right, bottom: this.bottom, left: this.left }; }
    static fromRect(r) { r = r || {}; return new this(r.x, r.y, r.width, r.height); }
  }
  class DOMRect extends DOMRectReadOnly {}
  ['x', 'y', 'width', 'height'].forEach(function (k, i) { Object.defineProperty(DOMRect.prototype, k, { configurable: true, enumerable: true, get: function () { return this._d[i]; }, set: function (v) { this._d[i] = +v; } }); });
  nombre(DOMRectReadOnly, 'DOMRectReadOnly'); nombre(DOMRect, 'DOMRect');
  hide(g.Element.prototype, 'getBoundingClientRect', { getBoundingClientRect() { var c = caja(this); return c ? new DOMRect(c[0], c[1], c[2], c[3]) : new DOMRect(0, 0, 0, 0); } }.getBoundingClientRect);
  hide(g.Element.prototype, 'getClientRects', { getClientRects() { var c = caja(this); return c ? [new DOMRect(c[0], c[1], c[2], c[3])] : []; } }.getClientRects);

  [g.document, g.DocumentFragment.prototype].forEach(function (d) { hide(d, 'elementsFromPoint', function (x, y) { var l = [], e = this.elementFromPoint(x, y); for (; e; e = e.parentElement) l.push(e); return l; }); });

  // ------------------------------------------------------------ desplazarse
  // el primer antepasado que se desplaza por si mismo; null = la pagina
  var rueda = function (e) { for (e = e.parentElement; e && e !== doc.body && e !== doc.documentElement; e = e.parentElement) if (e.scrollHeight > e.clientHeight + 1) { var o = g.getComputedStyle(e).overflowY; if (o == 'auto' || o == 'scroll' || o == 'hidden') return e; } return null; };
  var suave = new Map();                                                   // elemento (o window) -> { de, a, t0 }
  // SOMA_1124: con scroll-snap se va derecho al punto de enganche; en una caja, scrollTop = v tambien es suave si lo dice scroll-behavior
  var rued = g.__rueda; delete g.__rueda;
  function lleva(q, y, modo, x, dir) {
    var de = q === g ? g.scrollY : q.scrollTop, pon = function (v, anda) { if (q === g) g.__scrollTo(x === undefined ? g.scrollX : x, v); else rued(q, 0, v, anda ? 1 : 0); };
    if (q !== g) y = rued(q, 0, Math.max(0, Math.min(y, q.scrollHeight - q.clientHeight)), 2, dir || 0);
    if (modo == 'smooth' || (modo != 'instant' && g.getComputedStyle(q === g ? doc.documentElement : q).scrollBehavior == 'smooth')) {
      var m = q === g ? doc.documentElement.scrollHeight - g.innerHeight : q.scrollHeight - q.clientHeight; y = Math.max(0, Math.min(y, m)); suave.set(q, { de: de, a: y, t0: ahora(), pon: pon, d: Math.min(600, 180 + Math.abs(y - de) / 4) }); pide(1);
    } else { suave.delete(q); pon(Math.max(0, y)); }
  }
  var ejeX = new WeakMap(); function llevaX(q, x, modo, dir) {                   // SOMA_988: a lo ancho, dentro de una caja
    var k = ejeX.get(q), pon = function (v, anda) { rued(q, 1, v, anda ? 1 : 0); }; if (!k) ejeX.set(q, k = {}); x = rued(q, 1, Math.max(0, Math.min(x, q.scrollWidth - q.clientWidth)), 2, dir || 0);
    if (modo == 'smooth' || (modo != 'instant' && g.getComputedStyle(q).scrollBehavior == 'smooth')) { suave.set(k, { de: q.scrollLeft, a: x, t0: ahora(), pon: pon, d: Math.min(600, 180 + Math.abs(x - q.scrollLeft) / 4) }); pide(1); } else { suave.delete(k); pon(x); }
  }
  function opc(a, b, q, rel) {
    var x, y, m; if (a && typeof a == 'object') { x = a.left; y = a.top; m = a.behavior; } else { x = a; y = b; }
    var y0 = q === g ? g.scrollY : q.scrollTop, x0 = q === g ? g.scrollX : q.scrollLeft; y = y === undefined ? y0 : (rel ? y0 : 0) + (+y || 0); x = x === undefined ? x0 : (rel ? x0 : 0) + (+x || 0);
    if (q !== g && x != x0) llevaX(q, x, m, rel ? x - x0 : 0); lleva(q, y, m, q === g ? x : undefined, rel ? y - y0 : 0);
  }
  hide(g, '__desliza', function (q, eje, v) { v = +v || 0; if (eje) llevaX(q, v); else lleva(q, v); });
  g.scrollTo = g.scroll = function scrollTo(a, b) { opc(a, b, g, false); }; g.scrollBy = function scrollBy(a, b) { opc(a, b, g, true); };
  var EP = g.Element.prototype, raiz = function (e) { return e === doc.documentElement || e === doc.body ? g : e; };
  hide(EP, 'scrollTo', { scrollTo(a, b) { opc(a, b, raiz(this), false); } }.scrollTo); hide(EP, 'scroll', EP.scrollTo); hide(EP, 'scrollBy', { scrollBy(a, b) { opc(a, b, raiz(this), true); } }.scrollBy);
  hide(EP, 'scrollIntoView', { scrollIntoView(o) {
    var bl = o === false ? 'end' : o && typeof o == 'object' ? o.block || 'start' : 'start', m = o && typeof o == 'object' ? o.behavior : undefined, e = this, cs = g.getComputedStyle(e), mt = parseFloat(cs.scrollMarginTop) || 0, mb = parseFloat(cs.scrollMarginBottom) || 0;
    var c = caja(e); if (!c) return; var y = c[1] - mt, h = c[3] + mt + mb, bi = o && typeof o == 'object' && o.inline || 'nearest', ml = parseFloat(cs.scrollMarginLeft) || 0, x = c[0] - ml, w = c[2] + ml;
    for (var f = e.parentElement; f && f !== doc.body && f !== doc.documentElement; f = f.parentElement) if (f.scrollWidth > f.clientWidth + 1 && g.getComputedStyle(f).overflowX != 'visible') {   /* SOMA_988: tambien a lo ancho */
      var fb = caja(f), iz = fb[0] + f.clientLeft + (parseFloat(g.getComputedStyle(f).scrollPaddingLeft) || 0), an = f.clientWidth, dx = bi == 'start' ? x - iz : bi == 'center' ? x + w / 2 - iz - an / 2 : bi == 'end' ? x + w - iz - an : x < iz ? x - iz : x + w > iz + an ? Math.min(x + w - iz - an, x - iz) : 0, a0 = f.scrollLeft;
      if (Math.abs(dx) >= 1) { llevaX(f, a0 + dx, m); x -= Math.max(0, Math.min(a0 + dx, f.scrollWidth - an)) - a0; }
    }
    for (var s = rueda(e); ; s = rueda(s)) {
      var b = s ? caja(s) : null, pad = parseFloat(g.getComputedStyle(s || doc.documentElement).scrollPaddingTop) || 0, top = (s ? b[1] + s.clientTop : 0) + pad, alto = (s ? s.clientHeight : g.innerHeight) - pad, d = 0, cerca = bl == 'nearest';
      if (cerca) d = y < top ? y - top : y + h > top + alto ? Math.min(y + h - top - alto, y - top) : 0; else d = bl == 'center' ? y + h / 2 - top - alto / 2 : bl == 'end' ? y + h - top - alto : y - top;
      var q = s || g, antes = s ? s.scrollTop : g.scrollY, tope = s ? s.scrollHeight - s.clientHeight : doc.documentElement.scrollHeight - g.innerHeight, fin = Math.max(0, Math.min(antes + d, tope)); if (Math.abs(fin - antes) >= 1) lleva(q, fin, m);
      if (!s) break; y -= fin - antes;
    }
  } }.scrollIntoView);
  hide(EP, 'scrollIntoViewIfNeeded', { scrollIntoViewIfNeeded() { var c = caja(this); if (c && (c[9] >= c[11] || c[1] < 0 || c[1] + c[3] > g.innerHeight)) this.scrollIntoView({ block: 'center' }); } }.scrollIntoViewIfNeeded);

  // ------------------------------------------------------------ matchMedia
  class MediaQueryList extends g.EventTarget {
    constructor(q) { super(); hide(this, '_r', { media: q, matches: medios(q) }); listas.push(this); if (listas.length > 400) listas = listas.filter(function (m) { return m._oye; }); }
    addListener(f) { if (f) this.addEventListener('change', f); } removeListener(f) { if (f) this.removeEventListener('change', f); }
    addEventListener(t, f, o) { hide(this, '_oye', true); super.addEventListener(t, f, o); }
    get onchange() { return this._oc || null; } set onchange(f) { hide(this, '_oc', typeof f == 'function' ? f : null); hide(this, '_oye', true); }
  }
  var listas = []; lee(MediaQueryList, ['media']); Object.defineProperty(MediaQueryList.prototype, 'matches', { configurable: true, enumerable: true, get: function () { return medios(this._r.media); } });
  nombre(MediaQueryList, 'MediaQueryList');
  class MediaQueryListEvent extends g.Event { constructor(t, o) { super(t, o); o = o || {}; hide(this, '_r', { media: o.media || '', matches: !!o.matches }); } }
  lee(MediaQueryListEvent, ['media', 'matches']); nombre(MediaQueryListEvent, 'MediaQueryListEvent');
  g.matchMedia = function matchMedia(q) { return new MediaQueryList(String(q).trim().replace(/\s+/g, ' ')); };
  function repasaMedios() { listas.slice().forEach(function (m) { var a = medios(m._r.media); if (a !== m._r.matches) { m._r.matches = a; if (m._oye) m.dispatchEvent(new MediaQueryListEvent('change', { media: m.media, matches: a })); } }); }

  // ------------------------------------------------------------ IntersectionObserver
  var obsI = new Set(), obsR = new Set(), mira = function () { pide(obsI.size || obsR.size ? 2 : 3); if (obsI.size || obsR.size) pide(1); };
  class IntersectionObserverEntry { constructor(r) { hide(this, '_r', r); } }
  lee(IntersectionObserverEntry, ['time', 'target', 'rootBounds', 'boundingClientRect', 'intersectionRect', 'isIntersecting', 'intersectionRatio']); nombre(IntersectionObserverEntry, 'IntersectionObserverEntry');
  class IntersectionObserver {
    constructor(f, o) {
      if (typeof f != 'function') throw new TypeError("Failed to construct 'IntersectionObserver': parameter 1 is not of type 'Function'."); o = o || {};
      var um = o.threshold === undefined ? [0] : Array.isArray(o.threshold) ? o.threshold.map(Number) : [+o.threshold]; if (!um.length) um = [0]; um.sort(function (a, b) { return a - b; });
      um.forEach(function (u) { if (!(u >= 0 && u <= 1)) throw new RangeError("Failed to construct 'IntersectionObserver': Threshold values must be numbers between 0 and 1"); });
      var ms = String(o.rootMargin === undefined || o.rootMargin === '' ? '0px' : o.rootMargin).trim().split(/\s+/).map(function (x) { var m = /^(-?[\d.]+)(px|%)$/.exec(x) || (x == '0' ? [0, '0', 'px'] : null); if (!m) throw new g.DOMException("Failed to construct 'IntersectionObserver': rootMargin must be specified in pixels or percent.", 'SyntaxError'); return [+m[1], m[2]]; });
      ms = [ms[0], ms[1] || ms[0], ms[2] || ms[0], ms[3] || ms[1] || ms[0]];
      hide(this, '_f', f); hide(this, '_t', new Map()); hide(this, '_q', []); hide(this, '_m', ms); hide(this, '_r', { root: o.root || null, rootMargin: ms.map(function (m) { return m[0] + m[1]; }).join(' '), scrollMargin: '0px 0px 0px 0px', thresholds: Object.freeze(um) });
    }
    observe(e) { if (!(e instanceof g.Element)) throw new TypeError("Failed to execute 'observe' on 'IntersectionObserver': parameter 1 is not of type 'Element'."); if (this._t.has(e)) return; this._t.set(e, { i: -1, d: null }); obsI.add(this); mira(); }
    unobserve(e) { this._t.delete(e); if (!this._t.size) { obsI.delete(this); mira(); } }
    disconnect() { this._t.clear(); this._q.length = 0; obsI.delete(this); mira(); }
    takeRecords() { return this._q.splice(0); }
  }
  lee(IntersectionObserver, ['root', 'rootMargin', 'scrollMargin', 'thresholds']); nombre(IntersectionObserver, 'IntersectionObserver');
  function repasaI() {
    obsI.forEach(function (o) {
      var R = o.root && o.root.nodeType == 1 ? o.root : null, b; if (R) { var k = caja(R); b = k ? [k[0] + R.clientLeft, k[1] + R.clientTop, k[0] + R.clientLeft + R.clientWidth, k[1] + R.clientTop + R.clientHeight] : [0, 0, 0, 0]; } else b = [0, 0, g.innerWidth, g.innerHeight];
      var w = b[2] - b[0], h = b[3] - b[1], M = o._m, mm = function (m, n) { return m[1] == '%' ? m[0] * n / 100 : m[0]; }; b = [b[0] - mm(M[3], w), b[1] - mm(M[0], h), b[2] + mm(M[1], w), b[3] + mm(M[2], h)];
      o._t.forEach(function (s, e) {
        var c = e.isConnected && (!R || R.contains(e)) ? caja(e) : null, x0 = 0, y0 = 0, x1 = 0, y1 = 0, toca = false, ratio = 0;
        if (c) { x0 = Math.max(R ? c[0] : c[8], b[0]); y0 = Math.max(R ? c[1] : c[9], b[1]); x1 = Math.min(R ? c[0] + c[2] : c[10], b[2]); y1 = Math.min(R ? c[1] + c[3] : c[11], b[3]); toca = x1 >= x0 && y1 >= y0; }
        if (!toca) x0 = y0 = x1 = y1 = 0; else { var a = c[2] * c[3]; ratio = a ? Math.min(1, (x1 - x0) * (y1 - y0) / a) : 1; }
        var th = o.thresholds, i = 0; if (toca) { while (i < th.length && th[i] <= ratio) i++; i++; }
        if (i === s.i) return; s.i = i;
        o._q.push(new IntersectionObserverEntry({ time: ahora(), target: e, rootBounds: new DOMRectReadOnly(b[0], b[1], b[2] - b[0], b[3] - b[1]), boundingClientRect: c ? new DOMRectReadOnly(c[0], c[1], c[2], c[3]) : new DOMRectReadOnly(0, 0, 0, 0), intersectionRect: new DOMRectReadOnly(x0, y0, x1 - x0, y1 - y0), isIntersecting: toca && (ratio >= th[0] || (th[0] == 0)), intersectionRatio: ratio }));
      });
      if (o._q.length) { var l = o._q.splice(0); try { o._f.call(o, l, o); } catch (e) { falla(e); } }
    });
  }

  // ------------------------------------------------------------ ResizeObserver
  class ResizeObserverSize { constructor(w, h) { hide(this, '_r', { inlineSize: w, blockSize: h }); } } lee(ResizeObserverSize, ['inlineSize', 'blockSize']); nombre(ResizeObserverSize, 'ResizeObserverSize');
  class ResizeObserverEntry { constructor(r) { hide(this, '_r', r); } } lee(ResizeObserverEntry, ['target', 'contentRect', 'borderBoxSize', 'contentBoxSize', 'devicePixelContentBoxSize']); nombre(ResizeObserverEntry, 'ResizeObserverEntry');
  class ResizeObserver {
    constructor(f) { if (typeof f != 'function') throw new TypeError("Failed to construct 'ResizeObserver': parameter 1 is not of type 'Function'."); hide(this, '_f', f); hide(this, '_t', new Map()); }
    observe(e, o) { if (!(e instanceof g.Element)) throw new TypeError("Failed to execute 'observe' on 'ResizeObserver': parameter 1 is not of type 'Element'."); this._t.set(e, { b: (o && o.box) || 'content-box', w: -1, h: -1 }); obsR.add(this); mira(); }
    unobserve(e) { this._t.delete(e); if (!this._t.size) { obsR.delete(this); mira(); } }
    disconnect() { this._t.clear(); obsR.delete(this); mira(); }
  }
  nombre(ResizeObserver, 'ResizeObserver');
  function repasaR() {
    var hubo = false;
    obsR.forEach(function (o) {
      var l = [];
      o._t.forEach(function (s, e) {
        var c = caja(e), w = c ? c[4] : 0, h = c ? c[5] : 0, bw = c ? c[12] : 0, bh = c ? c[13] : 0, nw = s.b == 'border-box' ? bw : w, nh = s.b == 'border-box' ? bh : h;
        if (s.w === nw && s.h === nh) return; if (s.w < 0 && !nw && !nh) { s.w = s.h = 0; return; } s.w = nw; s.h = nh;
        var cs = Object.freeze([new ResizeObserverSize(w, h)]); l.push(new ResizeObserverEntry({ target: e, contentRect: new DOMRectReadOnly(c ? c[6] : 0, c ? c[7] : 0, w, h), borderBoxSize: Object.freeze([new ResizeObserverSize(bw, bh)]), contentBoxSize: cs, devicePixelContentBoxSize: cs }));
      });
      if (l.length) { hubo = true; try { o._f.call(o, l, o); } catch (e) { falla(e); } }
    });
    return hubo;
  }

  // ------------------------------------------------------------ visualViewport y el cuadro
  // SOMA_1338: la ventana que se ve dentro de la de colocar, con la pagina ampliada con los dedos
  var leeV = g.__vv, vv = new g.EventTarget(); delete g.__vv; ['width', 'height', 'pageLeft', 'pageTop', 'offsetLeft', 'offsetTop'].forEach(function (k, i) { Object.defineProperty(vv, k, { configurable: true, enumerable: true, get: function () { return leeV()[[4, 5, 2, 3, 0, 1][i]]; } }); });
  Object.defineProperty(vv, 'scale', { configurable: true, enumerable: true, get: function () { return leeV()[6] / 100; } });
  vv.onresize = null; vv.onscroll = null; Object.defineProperty(g, 'visualViewport', { value: vv, configurable: true, enumerable: true });
  var finD = 0, quietos = new Set(), manda = function (q, t, b) { try { q.dispatchEvent(new g.Event(t, { bubbles: !!b })); } catch (e) { falla(e); } };
  function avisaFin(q) { quietos.add(q); if (finD) clearTimeout(finD); finD = setTimeout(function () { finD = 0; var l = Array.from(quietos); quietos.clear(); l.forEach(function (x) { manda(x, 'scrollend', x === doc); }); }, 120); }
  g.__cuadroEv = function (que) {
    var t = ahora();
    if (que & 2) { manda(g, 'resize'); manda(vv, 'resize'); repasaMedios(); }
    if (suave.size) suave.forEach(function (s, q) { var k = Math.min(1, (t - s.t0) / s.d), e = k < .5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2; s.pon(Math.round(s.de + (s.a - s.de) * e), k < 1); if (k >= 1) suave.delete(q); else pide(1); });
    if (que & 32) { manda(vv, 'resize'); manda(vv, 'scroll'); }
    if (que & 1) { manda(doc, 'scroll', true); avisaFin(doc); }
    if (que & 8) rodo().forEach(function (e) { manda(e, 'scroll'); avisaFin(e); });
    if (cola.size) { curso = cola; cola = new Map(); curso.forEach(function (f) { try { f(t); } catch (e) { falla(e); } }); curso = null; }
    if (obsR.size) for (var v = 0; v < 4 && repasaR(); v++);
    if (obsI.size) repasaI();
  };
})(this);
