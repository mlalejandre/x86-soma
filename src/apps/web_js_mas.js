// SOMA_985: lo que faltaba de la caja de herramientas: document.doctype, CompressionStream, navigator.storage, locks, mediaDevices, cookieStore,
// startViewTransition, ClipboardItem, DisposableStack, Element.part y un AudioContext mudo (con su reloj y sus avisos). Se ejecuta antes de web_js_clases.js.
(function (g) {
  'use strict';
  var N = g.navigator, D = g.document, EP = g.Element.prototype, zip = g.__zip, U8 = g.Uint8Array; delete g.__zip;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var nombre = function (C, n) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); if (!g[n]) hide(g, n, C); return C; };
  var DE = function (m, n) { return new g.DOMException(m, n); }, lee = function (P, k, f) { Object.defineProperty(P, k, { configurable: true, enumerable: true, get: f }); };
  // ---- <!doctype html>
  if (g.DocumentType && D.compatMode == 'CSS1Compat') { var dt = Object.create(g.DocumentType.prototype), dv = { name: 'html', publicId: '', systemId: '', nodeType: 10, nodeName: 'html', nodeValue: null, textContent: null, ownerDocument: D, parentNode: D, parentElement: null, isConnected: true, childNodes: [], firstChild: null, lastChild: null, nextSibling: null, previousSibling: null }; Object.keys(dv).forEach(function (k) { Object.defineProperty(dt, k, { value: dv[k], configurable: true, enumerable: true }); }); Object.defineProperty(D, 'doctype', { configurable: true, enumerable: true, get: function () { return dt; } }); }
  // ---- adoptNode: antes no hacia nada (y no devolvia el nodo)
  for (var o = D; o; o = Object.getPrototypeOf(o)) if (Object.prototype.hasOwnProperty.call(o, 'adoptNode')) hide(o, 'adoptNode', function adoptNode(n) { if (!n || !n.nodeType) throw new TypeError("Failed to execute 'adoptNode' on 'Document': parameter 1 is not of type 'Node'."); if (n.nodeType == 9) throw DE('The node provided is of type \'#document\', which may not be adopted.', 'NotSupportedError'); if (n.parentNode) n.parentNode.removeChild(n); return n; });
  // ---- SOMA_989: canvas.toDataURL y toBlob dan la imagen de verdad (PNG o, desde SOMA_1011, JPEG: para las demas, PNG, como manda la norma)
  var CVN = g.__cv, CP = g.HTMLCanvasElement && g.HTMLCanvasElement.prototype, foto = function (c) { if (!c.width || !c.height) return null; var x = c.getContext('2d') || c.__copia2d && c.__copia2d(), d = x && x.getImageData(0, 0, c.width, c.height); return d ? zip(true, 3, new U8(d.data.buffer), c.width, c.height) : null; };
  if (CP && zip) {
    var b64 = function (u) { var s = ''; for (var i = 0; i < u.length; i += 6144) s += btoa(String.fromCharCode.apply(null, u.subarray(i, i + 6144))); return s; };
    var enc = function (c, t, q) { if (/^image\/jpe?g$/i.test(t) && CVN && (c.getContext('2d') || c.__copia2d)) { q = +q; if (!(q >= 0 && q <= 1)) q = 0.92; var x = c.getContext('2d') || c.__copia2d(), u = c.width && c.height ? CVN(x.canvas, 61, Math.max(1, Math.round(q * 100))) : null; if (u) return [u, 'image/jpeg']; } var p = foto(c); return p && [p, 'image/png']; };
    hide(CP, 'toDataURL', function toDataURL(t, q) { var u = enc(this, t, q); return u ? 'data:' + u[1] + ';base64,' + b64(u[0]) : 'data:,'; });
    hide(CP, 'toBlob', function toBlob(f, t, q) { if (typeof f != 'function') throw new TypeError("Failed to execute 'toBlob' on 'HTMLCanvasElement': parameter 1 is not of type 'Function'."); var u = enc(this, t, q), b = u ? new g.Blob([u[0]], { type: u[1] }) : null; setTimeout(function () { f(b); }, 0); });
    hide(CP, 'convertToBlob', function convertToBlob(o) { var u = enc(this, o && o.type, o && o.quality); return u ? Promise.resolve(new g.Blob([u[0]], { type: u[1] })) : Promise.reject(DE('The canvas is empty', 'IndexSizeError')); });
  }
  // ---- CompressionStream: junta lo que llega y lo entrega al cerrar
  if (zip && g.TransformStream) [['CompressionStream', 1], ['DecompressionStream', 0]].forEach(function (z) {
    var C = z[1] ? class CompressionStream { constructor(f) { monta(this, f); } } : class DecompressionStream { constructor(f) { monta(this, f); } };
    function monta(t, f) {
      f = String(f); var k = { 'deflate-raw': 0, deflate: 1, gzip: 2 }[f]; if (k === undefined) throw new TypeError("Failed to construct '" + z[0] + "': Unsupported compression format: '" + f + "'");
      var l = [], n = 0, ts = new g.TransformStream({ transform: function (x) { var u = x instanceof g.ArrayBuffer ? new U8(x) : g.ArrayBuffer.isView(x) ? new U8(x.buffer, x.byteOffset, x.byteLength) : null; if (!u) throw new TypeError('The provided value is not of type \'(ArrayBuffer or ArrayBufferView)\'.'); l.push(u.slice()); n += u.length; },
        flush: function (c) { var u = new U8(n), o = 0; l.forEach(function (x) { u.set(x, o); o += x.length; }); var r = zip(z[1], k, u); if (!r) throw new TypeError('The compressed data was not valid.'); for (o = 0; o < r.length; o += 65536) c.enqueue(r.slice(o, o + 65536)); } });
      hide(t, '_t', ts);
    }
    lee(C.prototype, 'readable', function () { return this._t.readable; }); lee(C.prototype, 'writable', function () { return this._t.writable; }); nombre(C, z[0]);
  });
  // ---- navigator
  var pon = function (k, v) { if (N[k] === undefined) Object.defineProperty(N, k, { value: v, configurable: true, enumerable: true }); };
  class StorageManager { estimate() { return Promise.resolve({ quota: 1e9, usage: 1e5, usageDetails: {} }); } persist() { return Promise.resolve(true); } persisted() { return Promise.resolve(true); } getDirectory() { return Promise.reject(DE('It was determined that certain files are unsafe for access within a Web application', 'SecurityError')); } }
  nombre(StorageManager, 'StorageManager'); pon('storage', new StorageManager());
  class Lock { constructor(n, m) { hide(this, '_n', n); hide(this, '_m', m); } get name() { return this._n; } get mode() { return this._m; } } nombre(Lock, 'Lock');
  class LockManager {
    constructor() { hide(this, '_c', []); hide(this, '_t', []); }
    request(n, o, f) {
      if (typeof o == 'function') { f = o; o = {}; } o = o || {}; n = String(n); var T = this, modo = o.mode || 'exclusive', sg = o.signal;
      return new Promise(function (si, no) {
        if (n[0] == '-') { no(DE("Names cannot start with '-'.", 'NotSupportedError')); return; } if (sg && sg.aborted) { no(sg.reason); return; }
        var p = { n: n, m: modo, f: f, si: si, no: no }; if (o.steal) T._t.filter(function (x) { return x.n == n; }).forEach(function (x) { x.no(DE('Lock broken by another request with the \'steal\' option.', 'AbortError')); T._t.splice(T._t.indexOf(x), 1); });
        if (o.ifAvailable && !cabe(T, p)) { Promise.resolve().then(function () { return f(null); }).then(si, no); return; }
        T._c.push(p); if (sg) sg.addEventListener('abort', function () { var i = T._c.indexOf(p); if (i >= 0) { T._c.splice(i, 1); no(sg.reason); } }); da(T);
      });
    }
    query() { var q = function (x) { return { name: x.n, mode: x.m, clientId: 'soma' }; }; return Promise.resolve({ held: this._t.map(q), pending: this._c.map(q) }); }
  }
  function cabe(T, p) { return !T._t.some(function (x) { return x.n == p.n && (x.m == 'exclusive' || p.m == 'exclusive'); }) && !T._c.some(function (x) { return x !== p && x.n == p.n && T._c.indexOf(x) < (T._c.indexOf(p) < 0 ? 1e9 : T._c.indexOf(p)); }); }
  function da(T) { T._c.slice().forEach(function (p) { if (!cabe(T, p)) return; T._c.splice(T._c.indexOf(p), 1); T._t.push(p); var fin = function () { var i = T._t.indexOf(p); if (i >= 0) T._t.splice(i, 1); da(T); }; Promise.resolve().then(function () { return p.f(new Lock(p.n, p.m)); }).then(function (v) { fin(); p.si(v); }, function (e) { fin(); p.no(e); }); }); }
  nombre(LockManager, 'LockManager'); pon('locks', new LockManager());
  class MediaDevices extends g.EventTarget { enumerateDevices() { return Promise.resolve([]); } getUserMedia() { return Promise.reject(DE('Requested device not found', 'NotFoundError')); } getDisplayMedia() { return Promise.reject(DE('Permission denied', 'NotAllowedError')); } getSupportedConstraints() { return {}; } }
  nombre(MediaDevices, 'MediaDevices'); pon('mediaDevices', new MediaDevices());
  class NetworkInformation extends g.EventTarget { get effectiveType() { return '4g'; } get rtt() { return 50; } get downlink() { return 10; } get saveData() { return false; } } nombre(NetworkInformation, 'NetworkInformation'); pon('connection', new NetworkInformation());
  pon('wakeLock', { request: function () { return Promise.reject(DE('Wake Lock permission request denied', 'NotAllowedError')); } }); pon('getGamepads', function () { return [null, null, null, null]; });
  // ---- cookieStore
  if (!g.cookieStore) {
    var todas = function () { return D.cookie ? D.cookie.split('; ').map(function (x) { var i = x.indexOf('='); return { name: x.slice(0, i), value: x.slice(i + 1) }; }) : []; }, nom = function (n) { return typeof n == 'object' && n ? n.name : n; };
    class CookieStore extends g.EventTarget {
      get(n) { n = nom(n); return Promise.resolve(todas().find(function (c) { return c.name === n; }) || null); } getAll(n) { n = nom(n); return Promise.resolve(todas().filter(function (c) { return n === undefined || c.name === n; })); }
      set(n, v) { var o = typeof n == 'object' ? n : { name: n, value: v }; D.cookie = o.name + '=' + o.value + '; path=' + (o.path || '/') + (o.domain ? '; domain=' + o.domain : '') + (o.expires ? '; expires=' + new Date(+o.expires).toUTCString() : '') + '; samesite=' + (o.sameSite || 'strict') + (g.location.protocol == 'https:' ? '; secure' : ''); return Promise.resolve(); }
      delete(n) { var o = typeof n == 'object' ? n : { name: n }; D.cookie = o.name + '=; path=' + (o.path || '/') + (o.domain ? '; domain=' + o.domain : '') + '; expires=Thu, 01 Jan 1970 00:00:00 GMT'; return Promise.resolve(); }
    }
    nombre(CookieStore, 'CookieStore'); hide(g, 'cookieStore', new CookieStore());
  }
  // ---- transiciones de vista: el cambio se hace, sin la animacion
  if (!D.startViewTransition) { class ViewTransition { constructor(p) { hide(this, '_p', p); } get updateCallbackDone() { return this._p; } get ready() { return this._p.then(function () {}); } get finished() { return this._p.then(function () {}); } skipTransition() {} } nombre(ViewTransition, 'ViewTransition');
    hide(g.Document.prototype, 'startViewTransition', function startViewTransition(f) { if (f && typeof f == 'object') f = f.update; return new ViewTransition(new Promise(function (s) { requestAnimationFrame(s); }).then(function () { return f && f(); })); }); }
  // ---- ClipboardItem
  class ClipboardItem { constructor(o) { if (!o || !Object.keys(o).length) throw new TypeError("Failed to construct 'ClipboardItem': Empty dictionary argument"); hide(this, '_o', o); } get types() { return Object.keys(this._o); } get presentationStyle() { return 'unspecified'; } getType(t) { var o = this._o; return t in o ? Promise.resolve(o[t]).then(function (v) { return typeof v == 'string' ? new g.Blob([v], { type: t }) : v; }) : Promise.reject(DE("The type was not found", 'NotFoundError')); } static supports(t) { return /^text\/(plain|html)$/.test(t); } }
  nombre(ClipboardItem, 'ClipboardItem'); var cb = N.clipboard;
  if (cb) { hide(cb, 'write', function (l) { l = Array.from(l); if (!l.length || l[0].types.indexOf('text/plain') < 0) return Promise.reject(DE('Type not supported on write.', 'NotAllowedError')); return l[0].getType('text/plain').then(function (b) { return b.text(); }).then(function (t) { return cb.writeText(t); }); }); hide(cb, 'read', function () { return cb.readText().then(function (t) { return [new ClipboardItem({ 'text/plain': t })]; }); }); }
  // ---- using / DisposableStack
  ['dispose', 'asyncDispose'].forEach(function (k) { if (!Symbol[k]) Object.defineProperty(Symbol, k, { value: Symbol('Symbol.' + k) }); });
  var pila = function (n, as) {
    if (g[n]) return; var s = as ? Symbol.asyncDispose : Symbol.dispose;
    var C = class { constructor() { hide(this, '_l', []); hide(this, '_x', false); } get disposed() { return this._x; } use(v) { if (v !== null && v !== undefined) { var f = v[s] || v[Symbol.dispose]; if (typeof f != 'function') throw new TypeError('The value is not disposable'); this._l.push(function () { return f.call(v); }); } return v; } adopt(v, f) { this._l.push(function () { return f(v); }); return v; } defer(f) { this._l.push(function () { return f(); }); } move() { var o = new C(); o._l = this._l; this._l = []; this._x = true; return o; } };
    var fin = as ? async function () { if (this._x) return; this._x = true; var e, hay = false; while (this._l.length) try { await this._l.pop()(); } catch (y) { e = y; hay = true; } if (hay) throw e; } : function () { if (this._x) return; this._x = true; var e, hay = false; while (this._l.length) try { this._l.pop()(); } catch (y) { e = y; hay = true; } if (hay) throw e; };
    hide(C.prototype, as ? 'disposeAsync' : 'dispose', fin); hide(C.prototype, s, fin); Object.defineProperty(C, 'name', { value: n }); nombre(C, n);
  };
  pila('DisposableStack', false); pila('AsyncDisposableStack', true);
  // ---- Element.part
  if (!('part' in EP)) Object.defineProperty(EP, 'part', { configurable: true, enumerable: true, get: function () { var e = this, l = function () { return (e.getAttribute('part') || '').split(/\s+/).filter(Boolean); }, w = function (x) { e.setAttribute('part', x.join(' ')); };
    return { add: function () { var x = l(); Array.prototype.forEach.call(arguments, function (a) { if (x.indexOf(a) < 0) x.push(a); }); w(x); }, remove: function () { var q = Array.from(arguments); w(l().filter(function (a) { return q.indexOf(a) < 0; })); }, contains: function (a) { return l().indexOf(a) >= 0; }, toggle: function (a, f) { var h = this.contains(a); if (f === undefined ? h : !f) { this.remove(a); return false; } this.add(a); return true; }, get length() { return l().length; }, get value() { return e.getAttribute('part') || ''; }, toString: function () { return this.value; } }; }, set: function (v) { this.setAttribute('part', String(v)); } });
  // ---- AudioContext: todo en su sitio, sin sonido
  if (!g.AudioContext) {
    class AudioParam { constructor(v) { this.value = v; hide(this, 'defaultValue', v); } setValueAtTime(v) { this.value = v; return this; } linearRampToValueAtTime(v) { this.value = v; return this; } exponentialRampToValueAtTime(v) { this.value = v; return this; } setTargetAtTime(v) { this.value = v; return this; } setValueCurveAtTime(c) { this.value = c[c.length - 1]; return this; } cancelScheduledValues() { return this; } cancelAndHoldAtTime() { return this; } } nombre(AudioParam, 'AudioParam');
    class AudioNode extends g.EventTarget { constructor(c) { super(); hide(this, 'context', c); this.channelCount = 2; this.numberOfInputs = 1; this.numberOfOutputs = 1; } connect(d) { return d instanceof AudioNode ? d : undefined; } disconnect() {} } nombre(AudioNode, 'AudioNode');
    class AudioBuffer { constructor(o) { this.sampleRate = o.sampleRate; this.length = o.length; this.numberOfChannels = o.numberOfChannels || 1; this.duration = o.length / o.sampleRate; hide(this, '_c', []); } getChannelData(i) { return this._c[i] || (this._c[i] = new g.Float32Array(this.length)); } copyToChannel(s, i, o) { this.getChannelData(i).set(s.subarray(0, this.length - (o || 0)), o || 0); } copyFromChannel(d, i, o) { d.set(this.getChannelData(i).subarray(o || 0, (o || 0) + d.length)); } } nombre(AudioBuffer, 'AudioBuffer');
    var tipo = function (n, pars, mas) { var C = class extends AudioNode { constructor(c, o) { super(c); for (var k in pars) this[k] = new AudioParam(pars[k]); if (mas) mas(this); if (o) for (k in o) { if (this[k] instanceof AudioParam) this[k].value = o[k]; else this[k] = o[k]; } } }; Object.defineProperty(C, 'name', { value: n }); return nombre(C, n); };
    var suena = function (t) { t.onended = null; hide(t, '_e', false); t.start = function (q, o, d) { if (t._e) throw DE("cannot call start more than once.", 'InvalidStateError'); t._e = true; var s = t.buffer && !t.loop ? d === undefined ? t.buffer.duration - (o || 0) : d : -1; if (s >= 0) t._r = setTimeout(acaba, (Math.max(0, (q || 0) - t.context.currentTime) + s) * 1000); }; t.stop = function (q) { clearTimeout(t._r); setTimeout(acaba, Math.max(0, (q || 0) - t.context.currentTime) * 1000); }; var acaba = function () { t.dispatchEvent(new g.Event('ended')); }; };
    var G = { Gain: tipo('GainNode', { gain: 1 }), Oscillator: tipo('OscillatorNode', { frequency: 440, detune: 0 }, function (t) { t.type = 'sine'; suena(t); t.setPeriodicWave = function () {}; }), BufferSource: tipo('AudioBufferSourceNode', { playbackRate: 1, detune: 0 }, function (t) { t.buffer = null; t.loop = false; t.loopStart = t.loopEnd = 0; suena(t); }), ConstantSource: tipo('ConstantSourceNode', { offset: 1 }, suena), BiquadFilter: tipo('BiquadFilterNode', { frequency: 350, Q: 1, gain: 0, detune: 0 }, function (t) { t.type = 'lowpass'; t.getFrequencyResponse = function () {}; }), Delay: tipo('DelayNode', { delayTime: 0 }), StereoPanner: tipo('StereoPannerNode', { pan: 0 }), Panner: tipo('PannerNode', { positionX: 0, positionY: 0, positionZ: 0, orientationX: 1, orientationY: 0, orientationZ: 0 }, function (t) { t.setPosition = t.setOrientation = function () {}; }), DynamicsCompressor: tipo('DynamicsCompressorNode', { threshold: -24, knee: 30, ratio: 12, attack: .003, release: .25 }, function (t) { t.reduction = 0; }), Convolver: tipo('ConvolverNode', {}, function (t) { t.buffer = null; t.normalize = true; }), WaveShaper: tipo('WaveShaperNode', {}, function (t) { t.curve = null; t.oversample = 'none'; }), ChannelSplitter: tipo('ChannelSplitterNode', {}), ChannelMerger: tipo('ChannelMergerNode', {}), MediaElementSource: tipo('MediaElementAudioSourceNode', {}), MediaStreamDestination: tipo('MediaStreamAudioDestinationNode', {}),
      Analyser: tipo('AnalyserNode', {}, function (t) { t.fftSize = 2048; t.minDecibels = -100; t.maxDecibels = -30; t.smoothingTimeConstant = .8; Object.defineProperty(t, 'frequencyBinCount', { get: function () { return t.fftSize / 2; } }); t.getByteFrequencyData = function (a) { a.fill(0); }; t.getByteTimeDomainData = function (a) { a.fill(128); }; t.getFloatFrequencyData = function (a) { a.fill(-Infinity); }; t.getFloatTimeDomainData = function (a) { a.fill(0); }; }) };
    var destino = tipo('AudioDestinationNode', {}, function (t) { t.maxChannelCount = 2; });
    class BaseAudioContext extends g.EventTarget {
      constructor(o) { super(); this.sampleRate = o && o.sampleRate || 48000; hide(this, '_s', 'running'); hide(this, '_t0', g.performance.now()); hide(this, '_ac', 0); this.destination = new destino(this); this.listener = { setPosition: function () {}, setOrientation: function () {}, positionX: new AudioParam(0), positionY: new AudioParam(0), positionZ: new AudioParam(0), forwardX: new AudioParam(0), forwardY: new AudioParam(0), forwardZ: new AudioParam(-1), upX: new AudioParam(0), upY: new AudioParam(1), upZ: new AudioParam(0) }; this.audioWorklet = { addModule: function () { return Promise.reject(DE('AudioWorklet no disponible', 'NotSupportedError')); } }; this.onstatechange = null; }
      get state() { return this._s; } get currentTime() { return this._s == 'running' ? (g.performance.now() - this._t0) / 1000 : this._ac; }
      createBuffer(c, l, r) { return new AudioBuffer({ numberOfChannels: c, length: l, sampleRate: r }); } createPeriodicWave() { return {}; } createScriptProcessor() { return new G.Gain(this); }
      decodeAudioData(b, si, no) { var c = this, p = new Promise(function (s, n) { if (!b || !b.byteLength) { n(DE('Unable to decode audio data', 'EncodingError')); return; } s(new AudioBuffer({ numberOfChannels: 2, length: Math.max(1, Math.round(b.byteLength / 16000 * c.sampleRate)), sampleRate: c.sampleRate })); }); if (si) p.then(si, no || function () {}); return p; }
    }
    Object.keys(G).forEach(function (k) { hide(BaseAudioContext.prototype, 'create' + k, function (a) { return new G[k](this, k == 'MediaElementSource' ? { mediaElement: a } : undefined); }); }); nombre(BaseAudioContext, 'BaseAudioContext');
    var pasa = function (c, s) { if (c._s != s && c._s != 'closed') { if (s == 'running') c._t0 = g.performance.now() - c._ac * 1000; else c._ac = c.currentTime; c._s = s; setTimeout(function () { c.dispatchEvent(new g.Event('statechange')); }, 0); } return Promise.resolve(); };
    class AudioContext extends BaseAudioContext { get baseLatency() { return .01; } get outputLatency() { return .02; } resume() { return pasa(this, 'running'); } suspend() { return pasa(this, 'suspended'); } close() { return pasa(this, 'closed'); } getOutputTimestamp() { return { contextTime: this.currentTime, performanceTime: g.performance.now() }; } } nombre(AudioContext, 'AudioContext'); hide(g, 'webkitAudioContext', AudioContext);
    class OfflineAudioContext extends BaseAudioContext { constructor(c, l, r) { var o = typeof c == 'object' ? c : { numberOfChannels: c, length: l, sampleRate: r }; super(o); this.length = o.length; hide(this, '_o', o); } startRendering() { return Promise.resolve(new AudioBuffer(this._o)); } } nombre(OfflineAudioContext, 'OfflineAudioContext');
  }
})(this);
