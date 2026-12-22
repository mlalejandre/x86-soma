// SOMA_964_ANIMACIONES: Web Animations API (element.animate, Animation, KeyframeEffect, getAnimations). El reloj y los estados van aqui;
// quien pone los valores en cada cuadro es web_anim.inc, a traves de __anima(el, op, id, fotogramas, curva, datos) y __animas(el).
(function (g) {
  'use strict';
  var anima = g.__anima, animas = g.__animas, doc = g.document; if (!anima || !doc) return; delete g.__anima; delete g.__animas;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var saca = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); hide(g, n, C); };
  var ahora = function () { return g.performance.now(); };
  var DIR = { normal: 0, reverse: 1, alternate: 2, 'alternate-reverse': 3 }, FILL = { none: 0, auto: 0, backwards: 1, forwards: 2, both: 3 };
  var CURVA = /^(linear|ease|ease-in|ease-out|ease-in-out|step-start|step-end|cubic-bezier\([^)]*\)|steps\([^)]*\)|linear\([^)]*\))$/i;
  var curva = function (e) { e = e === undefined ? 'linear' : String(e).trim(); if (!CURVA.test(e)) throw new TypeError("'" + e + "' is not a valid value for easing"); return e; };
  var css = function (k) { return k == 'cssFloat' ? 'float' : k == 'cssOffset' ? 'offset' : k.slice(0, 2) == '--' ? k : k.replace(/[A-Z]/g, function (c) { return '-' + c.toLowerCase(); }).replace(/^(webkit|moz|ms)-/, '-$1-'); };

  // ------------------------------------------------------------ fotogramas
  var fijos = { offset: 1, easing: 1, composite: 1 };
  function fotogramas(k) {                                                   // -> [{ offset, computedOffset, easing, composite, ...propiedades }]
    var l = []; if (k === null || k === undefined) return l;
    if (typeof k != 'object') throw new TypeError('Keyframes must be an object, or null or undefined');
    if (typeof k[Symbol.iterator] == 'function') {
      for (var f of k) { var r = { offset: null, easing: 'linear', composite: 'auto' }; if (f) for (var q in f) if (f[q] !== undefined) r[q] = q == 'easing' ? curva(f[q]) : q == 'offset' ? (f[q] === null ? null : +f[q]) : String(f[q]); l.push(r); }
      var ant = -1; l.forEach(function (f) { if (f.offset !== null) { if (!(f.offset >= 0 && f.offset <= 1)) throw new TypeError('Offsets must be null or in the range [0,1].'); if (f.offset < ant) throw new TypeError('Offsets must be monotonically non-decreasing.'); ant = f.offset; } });
      var n = l.length; l.forEach(function (f) { f.computedOffset = f.offset; }); if (n) { if (l[n - 1].computedOffset === null) l[n - 1].computedOffset = 1; if (n > 1 && l[0].computedOffset === null) l[0].computedOffset = 0; }
      for (var i = 1; i < n; i++) if (l[i].computedOffset === null) { var j = i; while (l[j].computedOffset === null) j++; for (var a = l[i - 1].computedOffset, b = l[j].computedOffset, c = i; c < j; c++) l[c].computedOffset = a + (b - a) * (c - i + 1) / (j - i + 1); }
      return l;
    }
    var m = new Map(), off = k.offset === undefined ? null : [].concat(k.offset), eas = k.easing === undefined ? ['linear'] : [].concat(k.easing).map(curva); if (!eas.length) eas = ['linear'];
    for (var p in k) if (!fijos[p] && k[p] !== undefined) { var v = [].concat(k[p]); v.forEach(function (x, i) { var o = off && off[i] !== undefined && off[i] !== null ? +off[i] : v.length == 1 ? 1 : i / (v.length - 1), f = m.get(o); if (!f) m.set(o, f = { offset: null, computedOffset: o, easing: 'linear', composite: 'auto' }); f[p] = String(x); }); }
    l = Array.from(m.values()).sort(function (a, b) { return a.computedOffset - b.computedOffset; }); l.forEach(function (f, i) { f.easing = eas[i % eas.length]; }); return l;
  }
  function texto(l) {
    return l.map(function (f) { var s = +(f.computedOffset * 100).toFixed(5) + '%{'; for (var p in f) if (!fijos[p] && p != 'computedOffset') s += css(p) + ':' + String(f[p]).replace(/[;{}]/g, ' ') + ';'; return s + 'animation-timing-function:' + f.easing + '}'; }).join('');
  }

  // ------------------------------------------------------------ el efecto: a quien, que y cuanto
  function tiempos(o, b) {
    var t = b ? Object.assign({}, b) : { delay: 0, direction: 'normal', duration: 'auto', easing: 'linear', endDelay: 0, fill: 'auto', iterationStart: 0, iterations: 1 };
    if (typeof o == 'number') o = { duration: o }; o = o || {};
    ['delay', 'direction', 'duration', 'easing', 'endDelay', 'fill', 'iterationStart', 'iterations'].forEach(function (k) { if (o[k] === undefined) return; t[k] = k == 'easing' ? curva(o[k]) : k == 'direction' || k == 'fill' || (k == 'duration' && o[k] == 'auto') ? String(o[k]) : +o[k]; });
    if (t.duration !== 'auto' && !(t.duration >= 0)) throw new TypeError('duration must be non-negative or auto'); if (!(t.iterations >= 0)) throw new TypeError('iterationCount must be non-negative.');
    if (!(t.direction in DIR)) throw new TypeError("The provided value '" + t.direction + "' is not a valid enum value of type PlaybackDirection."); if (!(t.fill in FILL)) throw new TypeError("The provided value '" + t.fill + "' is not a valid enum value of type FillMode."); return t;
  }
  class AnimationEffect {
    constructor() { throw new TypeError('Illegal constructor'); }
    getTiming() { return Object.assign({}, this._t); }
    getComputedTiming() {
      var t = this._t, d = t.duration == 'auto' ? 0 : t.duration, act = d && t.iterations ? d * t.iterations : 0, a = this._a, l = a ? a.currentTime : null, p = null, n = null;
      if (l !== null) { var x = l - t.delay, f = x < 0 ? 0 : x >= act ? 2 : 1, q = FILL[t.fill]; if (f == 1 || (f == 0 && (q & 1)) || (f == 2 && (q & 2))) { var v = f == 0 ? 0 : f == 2 ? t.iterations : x / d; n = Math.floor(v); p = v - n; if (f == 2 && !p && n > 0) { n--; p = 1; } var r = DIR[t.direction]; if ((r & 1) ^ ((r & 2) && n % 2 ? 1 : 0)) p = 1 - p; } }
      return Object.assign({}, t, { duration: d, fill: t.fill == 'auto' ? 'none' : t.fill, activeDuration: act, endTime: Math.max(0, t.delay + act + t.endDelay), localTime: l, progress: p, currentIteration: n });
    }
    updateTiming(o) { this._t = tiempos(o, this._t); if (this._a) this._a._pon(); }
  }
  class KeyframeEffect extends AnimationEffect {
    constructor(el, k, o) {
      var s = Object.create(new.target.prototype); if (el instanceof KeyframeEffect) { hide(s, '_e', el._e); hide(s, '_k', el._k); hide(s, '_t', Object.assign({}, el._t)); } else { hide(s, '_e', el || null); hide(s, '_k', fotogramas(k)); hide(s, '_t', tiempos(o)); }
      hide(s, '_a', null); hide(s, '_ps', o && o.pseudoElement || null); hide(s, '_co', o && o.composite || 'replace'); return s;
    }
    get target() { return this._e; } set target(e) { var a = this._a; if (a) a._saca(); this._e = e; if (a) a._pon(true); }
    get pseudoElement() { return this._ps; } get composite() { return this._co; } set composite(v) { this._co = v; } get iterationComposite() { return 'replace'; }
    getKeyframes() { return this._k.map(function (f) { return Object.assign({}, f); }); }
    setKeyframes(k) { this._k = fotogramas(k); if (this._a) this._a._pon(true); }
  }
  class AnimationTimeline { get currentTime() { return ahora(); } get duration() { return null; } }
  class DocumentTimeline extends AnimationTimeline {}
  var linea = new DocumentTimeline(); Object.defineProperty(doc, 'timeline', { configurable: true, enumerable: true, get: function () { return linea; } });
  class AnimationPlaybackEvent extends g.Event { constructor(t, o) { super(t, o); o = o || {}; this.currentTime = o.currentTime === undefined ? null : o.currentTime; this.timelineTime = o.timelineTime === undefined ? null : o.timelineTime; } }

  // ------------------------------------------------------------ la animacion
  var suyas = new WeakMap(), fallo = function (m, n) { return new g.DOMException(m, n); };
  class Animation extends g.EventTarget {
    constructor(ef, tl) { super(); hide(this, '_f', null); hide(this, '_ini', null); hide(this, '_ret', null); hide(this, '_r', 1); hide(this, '_n', 0); hide(this, '_z', 0); hide(this, '_rs', 'active'); hide(this, '_tl', tl === undefined ? linea : tl); hide(this, '_on', {}); hide(this, '_dn', false); this.id = ''; this._nueva(); this._f = ef || null; if (ef) ef._a = this; }
    _nueva() { var s = this; hide(this, '_dn', false); hide(this, '_pr', new Promise(function (a, b) { hide(s, '_si', a); hide(s, '_no', b); })); this._pr.catch(function () {}); }
    _fin() { return this._f ? this._f.getComputedTiming().endTime : 0; }
    get effect() { return this._f; } set effect(f) { this._saca(); if (this._f) this._f._a = null; this._f = f; if (f) { if (f._a && f._a !== this) f._a.effect = null; f._a = this; this._pon(true); } }
    get timeline() { return this._tl; } set timeline(t) { this._tl = t; }
    get pending() { return false; } get replaceState() { return this._rs; } get ready() { return Promise.resolve(this); } get finished() { return this._pr; }
    get startTime() { return this._ini; } set startTime(v) { var c = this.currentTime; if (v === null) { this._ini = null; this._ret = c; } else { this._ini = +v; this._ret = null; } this._pon(); }
    get currentTime() { if (this._ret !== null) return this._ret; return this._ini === null ? null : (ahora() - this._ini) * this._r; }
    set currentTime(v) { if (v === null) { if (this.currentTime !== null) throw new TypeError('currentTime may not be changed from resolved to unresolved'); return; } v = +v; if (this._ini === null || this._ret !== null && !this._dn) this._ret = v; else { this._ret = null; this._ini = ahora() - v / (this._r || 1); } if (this._dn) { var f = this._fin(); if (v < f) this._nueva(); } this._pon(); }
    get playbackRate() { return this._r; } set playbackRate(v) { var c = this.currentTime; this._r = +v; if (c !== null) this.currentTime = c; }
    updatePlaybackRate(v) { this.playbackRate = v; }
    get playState() { var c = this.currentTime; if (c === null) return 'idle'; if (this._ini === null) return 'paused'; return (this._r > 0 && c >= this._fin()) || (this._r < 0 && c <= 0) ? 'finished' : 'running'; }
    play() {
      var c = this.currentTime, f = this._fin(); if (this._r >= 0 && (c === null || c < 0 || c >= f)) c = 0; else if (this._r < 0 && (c === null || c <= 0 || c > f)) { if (f == Infinity) throw fallo("Failed to execute 'play' on 'Animation': Cannot play reversed Animation with infinite target effect end.", 'InvalidStateError'); c = f; }
      if (this._dn) this._nueva(); this._rs = 'active'; this._ret = null; this._ini = ahora() - c / (this._r || 1); this._pon();
    }
    pause() { if (this.playState == 'paused') return; var c = this.currentTime; this._ret = c === null ? (this._r < 0 ? this._fin() : 0) : c; this._ini = null; if (this._dn) this._nueva(); this._pon(); }
    reverse() { this.playbackRate = -this._r; this.play(); }
    finish() { var f = this._fin(); if (!this._r || (this._r > 0 && f == Infinity)) throw fallo("Failed to execute 'finish' on 'Animation': Cannot finish Animation with an infinite target effect end.", 'InvalidStateError'); var c = this._r > 0 ? f : 0; this._ret = c; this._ini = ahora() - c / this._r; this._acaba(); }
    cancel() { clearTimeout(this._z); var i = this.playState == 'idle'; this._saca(); this._ini = this._ret = null; if (i) return; var no = this._no, dn = this._dn; if (!dn) no(fallo('The user aborted a request.', 'AbortError')); this._nueva(); this._da('cancel', null); }
    persist() { this._rs = 'persisted'; }
    commitStyles() { var e = this._f && this._f._e; if (!e) return; var s = g.getComputedStyle(e), v = {}; this._props().forEach(function (p) { v[p] = s.getPropertyValue(p); }); for (var p in v) e.style.setProperty(p, v[p]); }
    _props() { var o = {}; this._f._k.forEach(function (f) { for (var p in f) if (!fijos[p] && p != 'computedOffset') o[css(p)] = 1; }); return Object.keys(o); }
    _da(t, c) { var s = this; Promise.resolve().then(function () { s.dispatchEvent(new AnimationPlaybackEvent(t, { currentTime: c, timelineTime: ahora() })); }); }
    _saca() { var e = this._f && this._f._e; if (this._n && e) { anima(e, 1, this._n, null, null, null); } this._n = 0; var m = e && suyas.get(e); if (m) m.delete(this); }
    _pon(otros) {                                                            // cuenta al motor como esta ahora
      clearTimeout(this._z); var f = this._f, e = f && f._e, c = this.currentTime; if (!e || c === null) return; var t = f._t, d = t.duration == 'auto' ? 0 : t.duration, fin = this._fin(), pa = this._ini === null, ac = !pa && ((this._r > 0 && c >= fin) || (this._r < 0 && c <= 0));
      if (ac) { this._acaba(); return; }
      this._motor(c, pa, otros); var m = suyas.get(e); if (!m) suyas.set(e, m = new Set()); m.add(this);
      if (!pa && this._r && (this._r < 0 || fin < Infinity)) { var s = this; this._z = setTimeout(function () { var c = s.currentTime; if (s._ini !== null && c !== null) { if (s._r > 0 ? c >= s._fin() - 0.5 : c <= 0.5) s._acaba(); else s._pon(); } }, Math.min(2e9, Math.ceil(this._r > 0 ? (fin - c) / this._r : c / -this._r))); }
    }
    _motor(c, pa, otros) {
      var f = this._f, t = f._t, d = t.duration == 'auto' ? 0 : t.duration, lim = function (v) { return Math.max(-1e9, Math.min(1e9, Math.round(v))); };
      this._n = anima(f._e, 0, this._n, this._n && !otros ? null : texto(f._k), t.easing, [lim(c), lim(this._r * 1000), pa ? 1 : 0, lim(d), lim(t.delay), t.iterations == Infinity ? -1 : lim(t.iterations * 65536), DIR[t.direction], FILL[t.fill]]);
    }
    _acaba() {
      clearTimeout(this._z); var f = this._f, e = f && f._e, c = this._r > 0 ? this._fin() : 0; this._ret = c; if (this._ini === null) this._ini = ahora();
      var q = f ? FILL[f._t.fill] : 0;
      if (e && (this._r > 0 ? q & 2 : q & 1)) {
        this._motor(this._r > 0 ? c : -1, true, false); var m = suyas.get(e); if (!m) suyas.set(e, m = new Set()); m.add(this);
        var mias = this._props(), s = this; m.forEach(function (o) { if (o !== s && o._dn && o._rs == 'active' && o._n && o._n < s._n && o._props().every(function (p) { return mias.indexOf(p) >= 0; })) { o._saca(); o._rs = 'removed'; o._da('remove', o._ret); } });
      } else this._saca();
      if (this._dn) return; this._dn = true; this._si(this); this._da('finish', c);
    }
  }
  ['finish', 'cancel', 'remove'].forEach(function (k) { Object.defineProperty(Animation.prototype, 'on' + k, { configurable: true, enumerable: true, get: function () { return this._on[k] || null; }, set: function (f) { if (this._on[k]) this.removeEventListener(k, this._on[k]); this._on[k] = typeof f == 'function' ? f : null; if (this._on[k]) this.addEventListener(k, f); } }); });

  // ------------------------------------------------------------ las de la hoja de estilos, vistas desde JavaScript
  class CSSAnimation extends Animation {} class CSSTransition extends Animation {}
  var delCss = new WeakMap(), PS = Animation.prototype;
  function viva(a) { return animas(a._f._e).split('\n').some(function (l) { return parseInt(l, 10) == a._c; }); }
  function deCss(e, l) {
    var v = l.split(' '), id = +v[0], m = delCss.get(e), a; if (!m) delCss.set(e, m = new Map()); a = m.get(id); if (a) return a;
    var an = v[1] == '2', it = +v[5] < 0 ? Infinity : v[5] / 65536, f = new KeyframeEffect(e, null, { duration: +v[3], delay: +v[4], iterations: it, fill: an ? 'none' : 'backwards' }); a = Reflect.construct(Animation, [f], an ? CSSAnimation : CSSTransition);
    hide(a, '_c', id); a._ini = ahora() - v[2]; if (an) a.animationName = v.slice(6).join(' '); else a.transitionProperty = v[6].split(',')[0]; m.set(id, a);
    hide(a, '_pon', function () {}); hide(a, '_saca', function () { m.delete(id); });
    a.finish = function () { anima(e, 2, id, null, null, [1]); PS._acaba.call(a); }; a.cancel = function () { anima(e, 2, id, null, null, [0]); PS.cancel.call(a); };
    a.pause = function () { if (an) e.style.animationPlayState = 'paused'; PS.pause.call(a); }; a.play = function () { if (an) e.style.animationPlayState = 'running'; PS.play.call(a); };
    if (it < Infinity) { var mira = function () { if (a._dn || a.playState == 'idle') return; if (a._ini === null || (a.currentTime < a._fin() - 1 && viva(a))) { setTimeout(mira, Math.max(16, a._fin() - (a.currentTime || 0))); return; } if (a.currentTime < a._fin() - 1) PS.cancel.call(a); else { a._acaba(); } }; setTimeout(mira, Math.max(0, a._fin() - a.currentTime)); e.addEventListener(an ? 'animationcancel' : 'transitioncancel', function () { if (!a._dn && a.playState != 'idle' && !viva(a)) PS.cancel.call(a); }); }
    return a;
  }
  function de(e) { var l = [], t = animas(e); if (t) t.split('\n').forEach(function (x) { if (x) l.push(deCss(e, x)); }); var m = suyas.get(e); if (m) m.forEach(function (a) { if (a._rs != 'removed') l.push(a); }); return l; }
  var EP = g.Element.prototype;
  hide(EP, 'getAnimations', { getAnimations(o) { var l = de(this); if (o && o.subtree) this.querySelectorAll('*').forEach(function (e) { l = l.concat(de(e)); }); return l; } }.getAnimations);
  hide(EP, 'animate', { animate(k, o) { var ef = new KeyframeEffect(this, k, o), a = new Animation(ef, o && typeof o == 'object' && o.timeline !== undefined ? o.timeline : linea); if (o && o.id) a.id = String(o.id); a.play(); return a; } }.animate);
  doc.getAnimations = function getAnimations() { var l = []; doc.querySelectorAll('*').forEach(function (e) { l = l.concat(de(e)); }); return l; };
  saca(AnimationEffect, 'AnimationEffect'); saca(KeyframeEffect, 'KeyframeEffect'); saca(AnimationTimeline, 'AnimationTimeline'); saca(DocumentTimeline, 'DocumentTimeline'); saca(AnimationPlaybackEvent, 'AnimationPlaybackEvent'); saca(Animation, 'Animation'); saca(CSSAnimation, 'CSSAnimation'); saca(CSSTransition, 'CSSTransition');
})(globalThis);
