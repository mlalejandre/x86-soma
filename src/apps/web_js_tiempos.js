// SOMA_1001_TIEMPOS: performance con datos de verdad: navigation, resource, paint, largest-contentful-paint, first-input, marcas y medidas, y PerformanceObserver.
// __tpo(op, i): 0 [cabeceras, fin, octetos, http/2, estado] del documento; 1 la peticion i o la siguiente [i, t0, cabeceras, t1, octetos, estado, http/2, tipo, url];
// 2 cuando se pinto algo por primera vez (0 = aun no); 3 avisame (1 peticiones y pintado, 2 tambien cuando cambie la maquetacion)
(function (g) {
  'use strict';
  var T = g.__tpo, P = g.performance, doc = g.document; delete g.__tpo; if (!T || !P || !doc) return;
  var now = P.now, E = [], iR = 0, tope = 250, nR = 0, pin = 0, O = new Set(), TI = {}, lleno = 0;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); };
  var ilegal = function () { throw new TypeError('Illegal constructor'); };
  class PerformanceEntry { constructor() { ilegal(); } toJSON() { var o = {}; for (var k in this) if (typeof this[k] != 'function' && k != 'detail' && k != 'element' && k != 'target') o[k] = this[k]; return o; } }
  var hija = function (n, B) { var C = { [n]: class extends B { constructor() { ilegal(); } } }[n]; hide(g, n, C); return C; };
  hide(g, 'PerformanceEntry', PerformanceEntry);
  var Res = hija('PerformanceResourceTiming', PerformanceEntry), Nav = hija('PerformanceNavigationTiming', Res), Pin = hija('PerformancePaintTiming', PerformanceEntry), Lcp = hija('LargestContentfulPaint', PerformanceEntry), Ent = hija('PerformanceEventTiming', PerformanceEntry);
  var haz = function (C, n, t, s, d, mas) { var e = Object.create(C.prototype); e.name = String(n); e.entryType = t; e.startTime = s; e.duration = d; for (var k in mas) e[k] = mas[k]; return e; };
  class PerformanceMark extends PerformanceEntry { constructor(n, o) { if (!arguments.length) throw new TypeError("Failed to construct 'PerformanceMark': 1 argument required, but only 0 present."); var e = marca(n, o); return e; } }
  class PerformanceMeasure extends PerformanceEntry { constructor() { ilegal(); } }
  hide(g, 'PerformanceMark', PerformanceMark); hide(g, 'PerformanceMeasure', PerformanceMeasure);
  var NT = 'fetchStart domainLookupStart domainLookupEnd connectStart connectEnd secureConnectionStart requestStart responseStart responseEnd'.split(' ');
  var ERR = function (m, n) { return new g.DOMException(m, n); };
  function detalle(o) { return o && o.detail !== undefined && o.detail !== null ? (g.structuredClone ? g.structuredClone(o.detail) : o.detail) : null; }
  function marca(n, o) { var s = o && o.startTime !== undefined ? +o.startTime : now(); if (s < 0) throw new TypeError("Failed to execute 'mark' on 'Performance': '" + n + "' cannot have a negative start time."); return haz(PerformanceMark, n, 'mark', s, 0, { detail: detalle(o) }); }

  // --- el documento
  var nav = haz(Nav, '', 'navigation', 0, 0, { initiatorType: 'navigation', nextHopProtocol: '', workerStart: 0, redirectStart: 0, redirectEnd: 0 }), d0 = T(0) || [0, 0, 0, 0, 200];
  Object.defineProperty(nav, 'name', { enumerable: true, configurable: true, get: function () { return String(g.location.href); } });
  NT.forEach(function (k) { nav[k] = k == 'responseStart' ? d0[0] : k == 'responseEnd' ? d0[1] : 0; });
  Object.assign(nav, { transferSize: d0[2] ? d0[2] + 300 : 0, encodedBodySize: d0[2], decodedBodySize: d0[2], serverTiming: [], responseStatus: d0[4], renderBlockingStatus: 'non-blocking', unloadEventStart: 0, unloadEventEnd: 0, domInteractive: 0, domContentLoadedEventStart: 0, domContentLoadedEventEnd: 0, domComplete: 0, loadEventStart: 0, loadEventEnd: 0, type: 'navigate', redirectCount: 0, activationStart: 0 });
  nav.nextHopProtocol = d0[3] ? 'h2' : 'http/1.1'; E.push(nav);
  doc.addEventListener('readystatechange', function () { if (doc.readyState == 'interactive' && !nav.domInteractive) nav.domInteractive = now(); if (doc.readyState == 'complete' && !nav.domComplete) nav.domComplete = now(); });
  doc.addEventListener('DOMContentLoaded', function () { if (!nav.domInteractive) nav.domInteractive = now(); nav.domContentLoadedEventStart = now(); });
  g.addEventListener('DOMContentLoaded', function () { nav.domContentLoadedEventEnd = now(); });
  g.addEventListener('load', function (e) { if (nav.loadEventStart || (e.target !== doc && e.target !== g)) return; nav.loadEventStart = now(); g.setTimeout(function () { nav.loadEventEnd = nav.duration = now(); avisa(nav); }, 0); });

  // --- las peticiones y el pintado
  function tipo(c, u) { return c == 'fetch' || c == 'xmlhttprequest' ? c : /^image\//.test(c) ? 'img' : /css/.test(c) ? 'link' : /javascript|ecmascript/.test(c) ? 'script' : /font/.test(c) || /\.woff2?(\?|$)/.test(u) ? 'css' : /^(audio|video)\//.test(c) ? 'video' : /html/.test(c) ? 'iframe' : 'other'; }
  function recoge() {
    for (var a; (a = T(1, iR)); ) {
      iR = a[0] + 1; if (nR >= tope) { if (!lleno) { lleno = 1; P.dispatchEvent(new g.Event('resourcetimingbufferfull')); } if (nR >= tope) break; }
      var u = a[8], suyo = 0; try { suyo = new g.URL(u).origin == g.location.origin; } catch (e) { }
      var o = { initiatorType: tipo(a[7], u), nextHopProtocol: suyo ? (a[6] ? 'h2' : 'http/1.1') : '', workerStart: 0, redirectStart: 0, redirectEnd: 0 };
      NT.forEach(function (k) { o[k] = k == 'responseEnd' ? a[3] : k == 'fetchStart' ? a[1] : !suyo ? 0 : k == 'responseStart' ? a[2] || a[3] : a[1]; });
      o.transferSize = suyo && a[4] ? a[4] + 300 : 0; o.encodedBodySize = o.decodedBodySize = suyo ? a[4] : 0; o.serverTiming = []; o.responseStatus = suyo ? a[5] : 0; o.renderBlockingStatus = 'non-blocking';
      nR++; mete(haz(Res, u, 'resource', a[1], a[3] - a[1], o));
    }
    if (!pin && (pin = T(2))) { mete(haz(Pin, 'first-paint', 'paint', pin, 0)); mete(haz(Pin, 'first-contentful-paint', 'paint', pin, 0)); }
  }
  function mete(e) { if (e.entryType == 'mark' || e.entryType == 'measure') { if (E.length > 6000) E.splice(1, 1000); } E.push(e); avisa(e); return e; }

  // --- lo mas grande que se ve (hasta que la persona toque algo): solo si alguien lo pide
  var mL = 0, mE = 0, mT = -1e9, toca = 0, caja = function (e) { var r = e.getBoundingClientRect(), w = Math.min(r.right, g.innerWidth) - Math.max(r.left, 0), h = Math.min(r.bottom, g.innerHeight) - Math.max(r.top, 0); return w > 0 && h > 0 ? w * h : 0; };
  function mayor() {
    if (toca || !pin || now() - mT < 250) return; mT = now(); var b = mL, x = null, v = g.innerWidth * g.innerHeight * .98;
    Array.prototype.forEach.call(doc.images, function (i) { if (!i.complete || !i.naturalWidth) return; var s = caja(i); if (s > b && s < v) { b = s; x = i; } });
    Array.prototype.forEach.call(doc.querySelectorAll('h1,h2,h3,p,blockquote,video'), function (i) { var s = caja(i); if (s > b && s < v && (i.localName == 'video' || i.textContent.trim())) { b = s; x = i; } });
    if (!x || x === mE) return; mL = b; mE = x; var t = mT, im = x.localName == 'img';
    mete(haz(Lcp, '', 'largest-contentful-paint', t, 0, { size: Math.round(b), renderTime: t, loadTime: im ? t : 0, id: x.id, url: im ? x.currentSrc || x.src : '', element: x }));
  }
  var primera = function (e) {
    if (!e.isTrusted) return; if (e.type != 'pointermove') toca = 1; if (e.type == 'scroll') return;
    ['pointerdown', 'mousedown', 'keydown', 'click'].forEach(function (t) { g.removeEventListener(t, primera, true); }); var t = now(), s = e.timeStamp, q = e.target;
    g.setTimeout(function () { var f = now(); mete(haz(Ent, e.type, 'first-input', s, Math.max(8, Math.round((f - s) / 8) * 8), { processingStart: t, processingEnd: f, cancelable: e.cancelable, target: q, interactionId: 1 })); }, 0);
  };
  ['pointerdown', 'mousedown', 'keydown', 'click'].forEach(function (t) { g.addEventListener(t, primera, true); });

  // --- quien escucha
  var TIPOS = ['first-input', 'largest-contentful-paint', 'mark', 'measure', 'navigation', 'paint', 'resource'], orden = function (a, b) { return a.startTime - b.startTime; }, pend = 0;
  class PerformanceObserverEntryList { constructor() { ilegal(); } getEntries() { return this._l.slice(); } getEntriesByType(t) { return this._l.filter(function (e) { return e.entryType == t; }); } getEntriesByName(n, t) { return this._l.filter(function (e) { return e.name == n && (t === undefined || e.entryType == t); }); } }
  function avisa(e) { O.forEach(function (o) { if (o._t.has(e.entryType)) { o._q.push(e); reparte(); } }); }
  function reparte() {
    if (pend) return; pend = 1;
    g.setTimeout(function () { pend = 0; O.forEach(function (o) { if (!o._q.length) return; var l = Object.create(PerformanceObserverEntryList.prototype); hide(l, '_l', o.takeRecords().sort(orden)); try { o._f.call(o, l, o, { droppedEntriesCount: 0 }); } catch (x) { g.reportError ? g.reportError(x) : console.error(x); } }); }, 0);
  }
  class PerformanceObserver {
    constructor(f) { if (typeof f != 'function') throw new TypeError("Failed to construct 'PerformanceObserver': parameter 1 is not of type 'Function'."); hide(this, '_f', f); hide(this, '_t', new Set()); hide(this, '_q', []); }
    observe(o) {
      if (!o || (o.entryTypes === undefined && o.type === undefined)) throw new TypeError("Failed to execute 'observe' on 'PerformanceObserver': An observe() call must include either entryTypes or type arguments.");
      if (o.entryTypes !== undefined && o.type !== undefined) throw new TypeError("Failed to execute 'observe' on 'PerformanceObserver': An observe() call must not include both entryTypes and type arguments.");
      var t = (o.entryTypes ? Array.from(o.entryTypes) : [String(o.type)]).filter(function (x) { return TIPOS.indexOf(x) >= 0; }), s = this; if (!t.length) return;
      if (o.entryTypes) this._t.clear(); recoge(); t.forEach(function (x) { s._t.add(x); }); O.add(this);
      if (t.indexOf('largest-contentful-paint') >= 0) T(3, 2); else if (t.indexOf('resource') >= 0 || t.indexOf('paint') >= 0) T(3, 1);
      if (o.buffered && !o.entryTypes) { E.forEach(function (e) { if (e.entryType == t[0] && (e !== nav || nav.loadEventEnd)) s._q.push(e); }); if (s._q.length) reparte(); }
    }
    disconnect() { O.delete(this); this._t.clear(); this._q.length = 0; } takeRecords() { return this._q.splice(0); }
    static get supportedEntryTypes() { return TIPOS_; }
  }
  var TIPOS_ = Object.freeze(TIPOS.slice()); hide(g, 'PerformanceObserver', PerformanceObserver); hide(g, 'PerformanceObserverEntryList', PerformanceObserverEntryList);
  var ce = g.__cuadroEv; g.__cuadroEv = function (que) { if (que & 16) { recoge(); O.forEach(function (o) { if (o._t.has('largest-contentful-paint')) mayor(); }); } ce(que); };

  // --- performance
  var cuando = function (x, d, m) {
    if (x === undefined) return d; if (typeof x == 'number') { if (x < 0) throw new TypeError("Failed to execute 'measure' on 'Performance': '" + m + "' cannot have a negative time stamp."); return x; }
    x = String(x); for (var i = E.length - 1; i >= 0; i--) if (E[i].entryType == 'mark' && E[i].name === x) return E[i].startTime;
    if (x in TI) return x == 'navigationStart' ? 0 : TI[x] ? TI[x] - Math.round(P.timeOrigin) : 0; throw ERR("Failed to execute 'measure' on 'Performance': The mark '" + x + "' does not exist.", 'SyntaxError');
  };
  var lista = function (f) { recoge(); return E.filter(f).sort(orden); }, quita = function (t, n) { E = E.filter(function (e) { return e.entryType != t || (n !== undefined && e.name !== String(n)); }); };
  var M = {
    mark(n, o) { if (!arguments.length) throw new TypeError("Failed to execute 'mark' on 'Performance': 1 argument required, but only 0 present."); if (typeof n != 'symbol' && String(n) in TI) throw ERR("Failed to execute 'mark' on 'Performance': '" + n + "' is part of the PerformanceTiming interface, and cannot be used as a mark name.", 'SyntaxError'); return mete(marca(n, o)); },
    measure(n, a, b) {
      var s, f, o = a && typeof a == 'object' ? a : null, d = null;
      if (o && (o.start !== undefined || o.end !== undefined || o.duration !== undefined || o.detail !== undefined)) { if (b !== undefined) throw new TypeError("Failed to execute 'measure' on 'Performance': If a non-empty PerformanceMeasureOptions object was passed, |end_mark| must not be passed."); d = detalle(o); f = o.end !== undefined ? cuando(o.end, 0, n) : o.start !== undefined && o.duration !== undefined ? cuando(o.start, 0, n) + +o.duration : now(); s = o.start !== undefined ? cuando(o.start, 0, n) : o.duration !== undefined ? f - o.duration : 0; }
      else { f = b === undefined ? now() : cuando(b, 0, n); s = o || a === undefined ? 0 : cuando(a, 0, n); }
      return mete(haz(PerformanceMeasure, n, 'measure', s, f - s, { detail: d }));
    },
    getEntries() { return lista(function () { return true; }); }, getEntriesByType(t) { t = String(t); return lista(function (e) { return e.entryType === t && t != 'largest-contentful-paint'; }); }, getEntriesByName(n, t) { n = String(n); return lista(function (e) { return e.name === n && (t === undefined || e.entryType === t); }); },
    clearMarks(n) { quita('mark', n); }, clearMeasures(n) { quita('measure', n); }, clearResourceTimings() { recoge(); quita('resource'); nR = 0; lleno = 0; }, setResourceTimingBufferSize(n) { tope = n >>> 0; lleno = 0; },
    toJSON() { return { timeOrigin: P.timeOrigin, timing: TI.toJSON(), navigation: { type: 0, redirectCount: 0 } }; }
  };
  Object.keys(M).forEach(function (k) { P[k] = M[k]; }); var eb = new g.EventTarget(); ['addEventListener', 'removeEventListener', 'dispatchEvent'].forEach(function (k) { P[k] = eb[k].bind(eb); });
  ('navigationStart unloadEventStart unloadEventEnd redirectStart redirectEnd ' + NT.join(' ') + ' domLoading domInteractive domContentLoadedEventStart domContentLoadedEventEnd domComplete loadEventStart loadEventEnd').split(' ').forEach(function (k) {
    Object.defineProperty(TI, k, { enumerable: true, configurable: true, get: function () { var v = k == 'navigationStart' || k == 'fetchStart' ? 0 : k == 'domLoading' ? nav.responseStart : nav[k], b = Math.round(P.timeOrigin); return v || /^(navigationStart|fetchStart|domainLookup|connect|requestStart|domLoading)/.test(k) ? b + Math.round(v || 0) : 0; } }); });
  hide(TI, 'toJSON', function toJSON() { var o = {}; for (var k in TI) o[k] = TI[k]; return o; }); P.timing = TI;
})(this);
