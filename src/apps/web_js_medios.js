// SOMA_1032_VIDEO: <video> y <audio> de verdad, y MediaSource: play, pause, currentTime, duration, volumen, los avisos en su orden, buffered y readyState.
// Quien decodifica y suena es el reproductor de SOMA, en otro proceso; esto lleva la cuenta de como esta cada elemento y le pide las cosas a __medio
// (web_medios.inc). Suena un elemento a la vez en todo el sistema: al poner otro, el de antes se pausa.
// __medio(op, el, a, b, c, d, e, datos): 1 suena una direccion, 2 un flujo, 3 pausa, 4 volumen, 5 saltar, 6 soltar, 7 cuanto dura un archivo, 8 es el que
// suena (y lo que dura, en ms), 9 ha tocado algo la persona (2: ahora mismo), 10 a 19 MediaSource, 22 un archivo entero, 23 el subtitulo que se ve, 24 un trozo de un archivo a un SourceBuffer, 20 quieto pero a la vista, 21 lo que mide. Los tiempos de MediaSource, en microsegundos.
(function (g) {
  'use strict';
  var M = g.__medio, doc = g.document, HM = g.HTMLMediaElement; delete g.__medio; if (!M || !HM || !g.HTMLVideoElement) return; g.__medioSub = M;      // para web_js_subtitulos.js, que va detras
  var MP = HM.prototype, VP = g.HTMLVideoElement.prototype, AP = g.HTMLAudioElement && g.HTMLAudioElement.prototype, ET = g.EventTarget, now = function () { return g.performance.now(); };
  var FE = g.fetch, hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); };
  var ve = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: true }); };
  var acc = function (o, k, f, s) { Object.defineProperty(o, k, { get: f, set: s, configurable: true, enumerable: true }); };
  var err = function (m, n) { return new g.DOMException(m, n); };
  var mudo = function (p) { p.catch(function () {}); return p; };
  var luego = function (f) { Promise.resolve().then(f); };
  // los de antes (web_js_prelude.h y web_js_apis.js) estaban puestos en cada clase
  'play pause load canPlayType paused ended currentTime duration volume playbackRate error networkState readyState seeking buffered played seekable srcObject defaultPlaybackRate muted'.split(' ').forEach(function (k) { [VP, AP, MP].forEach(function (o) { if (o) delete o[k]; }); });
  ['play', 'pause'].forEach(function (k) { if (MP[k]) delete MP[k]; });

  // ------------------------------------------------------------ rangos de tiempo
  function TimeRanges() { throw new TypeError('Illegal constructor'); }
  var fuera = function (f, i, n) { return err("Failed to execute '" + f + "' on 'TimeRanges': The index provided (" + i + ') is greater than or equal to the maximum bound (' + n + ').', 'IndexSizeError'); };
  acc(TimeRanges.prototype, 'length', function () { return this._r.length / 2; });
  ve(TimeRanges.prototype, 'start', function start(i) { i = i >>> 0; if (i >= this._r.length / 2) throw fuera('start', i, this._r.length / 2); return this._r[i * 2]; });
  ve(TimeRanges.prototype, 'end', function end(i) { i = i >>> 0; if (i >= this._r.length / 2) throw fuera('end', i, this._r.length / 2); return this._r[i * 2 + 1]; });
  Object.defineProperty(TimeRanges.prototype, Symbol.toStringTag, { value: 'TimeRanges', configurable: true }); hide(g, 'TimeRanges', TimeRanges);
  var ratos = function (a) { var t = Object.create(TimeRanges.prototype); hide(t, '_r', a || []); return t; };
  var cruza = function (a, b) { var o = []; for (var i = 0, j = 0; i < a.length && j < b.length;) { var s = Math.max(a[i], b[j]), e = Math.min(a[i + 1], b[j + 1]); if (s < e) o.push(s, e); if (a[i + 1] < b[j + 1]) i += 2; else j += 2; } return o; };
  var hasta = function (r, t) { for (var i = 0; i < r.length; i += 2) if (t >= r[i] - .1 && t < r[i + 1]) return r[i + 1]; return -1; };      // hasta donde hay seguido desde t; -1: ahi no hay

  // ------------------------------------------------------------ que se sabe reproducir
  var TV = { mp4: 'avc1 avc3 mp4a opus', webm: 'vp9 vp09 opus', mpeg: '', mp3: '', ogg: 'vorbis opus', flac: '', 'x-m4a': 'mp4a', 'x-m4v': 'avc1 mp4a', aac: '', 'x-matroska': 'avc1 mp4a vp9 opus' };
  function sabe(t, mse) {                                                 // '' no; 'maybe' a lo mejor (no dice los codecs); 'probably' si
    var m = /^\s*(video|audio)\/([\w.+-]+)\s*((?:;[^]*)?)$/i.exec(String(t)); if (!m) return '';
    var c = m[2].toLowerCase(), k = /;\s*codecs\s*=\s*(?:"([^"]*)"|'([^']*)'|([^;\s]*))/i.exec(m[3]), cs = k ? (k[1] || k[2] || k[3] || '') : '', q;
    if (!(c in TV) || (mse && c != 'mp4') || (c == 'aac' && mse)) return '';
    if (/;\s*cryptoblockformat\s*=/i.test(m[3])) return '';
    if ((q = /;\s*height\s*=\s*"?(\d+)/i.exec(m[3])) && +q[1] > 1088) return ''; if ((q = /;\s*width\s*=\s*"?(\d+)/i.exec(m[3])) && +q[1] > 1920) return '';
    if ((q = /;\s*framerate\s*=\s*"?(\d+)/i.exec(m[3])) && +q[1] > 61) return ''; if ((q = /;\s*eotf\s*=\s*"?([\w-]+)/i.exec(m[3])) && q[1].toLowerCase() != 'bt709') return ''; if ((q = /;\s*channels\s*=\s*"?(\d+)/i.exec(m[3])) && +q[1] > 8) return '';
    if (!cs.trim()) return mse ? '' : c == 'mpeg' || c == 'mp3' || c == 'flac' || c == 'aac' ? 'probably' : 'maybe';
    var va = TV[c].split(' '), ok = cs.split(',').every(function (x) {
      x = x.trim(); var b = x.split('.')[0].toLowerCase(); if (va.indexOf(b) < 0) return false;
      if (b == 'avc1' || b == 'avc3') { var h = /^avc[13]\.([0-9a-f]{2})[0-9a-f]{2}([0-9a-f]{2})$/i.exec(x); return !h || (/^(42|4d|58|64)$/i.test(h[1]) && parseInt(h[2], 16) <= 0x33); }
      if (b == 'mp4a') return /^mp4a(\.40(\.(2|5|29|02|05))?)?$/i.test(x);
      if (b == 'vp09') return /^vp09\.00/.test(x);
      return true; });
    return ok ? 'probably' : '';
  }

  // ------------------------------------------------------------ el estado de cada elemento
  var E = new WeakMap(), VIVO = null, RELOJ = 0;                          // VIVO: el que suena
  function de(el) { var s = E.get(el); if (!s) { if (!(el instanceof HM)) throw new TypeError('Illegal invocation'); s = { el: el, rs: 0, ns: 0, pa: true, fin: false, sk: false, t: 0, en: 0, anda: false, dur: NaN, vol: 1, mu: el.hasAttribute('muted'), ra: 1, dra: 1, er: null, cur: '', ms: null, obj: null, pr: [], w: 0, h: 0, auto: true, dado: false, id: 0, gen: 0, son: 0, sal: -1, jug: [] }; E.set(el, s); } return s; }
  var avisa = function (s, t) { var id = s.id; g.setTimeout(function () { if (s.id == id || t == 'abort' || t == 'emptied') s.el.dispatchEvent(new g.Event(t)); }, 0); };
  var ahora = function (s) { var t = s.t; if (s.anda) { t += (now() - s.en) / 1000 * s.ra; if (s.dur === s.dur && t > s.dur) t = s.dur; if (s.ms) { var h = hasta(rat(s), s.t); if (h >= 0 && t > h) t = h; } } return t; };
  var rat = function (s) { if (s.ms) return s.ms._ratos(); return s.rs >= 1 && s.dur === s.dur && s.dur != Infinity ? [0, s.dur] : []; };
  var vol = function (s) { return s.mu ? 0 : Math.round(s.vol * 100); };
  function pon(s, r) {                                                    // readyState, con sus avisos
    var a = s.rs; if (r == a) return; s.rs = r;
    if (a < 1 && r >= 1) { if (s.el.tagName == 'VIDEO' && s.w) avisa(s, 'resize'); avisa(s, 'loadedmetadata'); }
    if (r >= 2 && !s.dado) { s.dado = true; avisa(s, 'loadeddata'); }
    if (r >= 3 && a < 3) { avisa(s, 'canplay'); if (!s.pa) { arranca(s, 0); if (!s.pa) juega(s); } }
    if (r >= 4 && a < 4) avisa(s, 'canplaythrough');
    if (r < 3 && a >= 3 && !s.pa && !s.fin && !s.sk) { para(s); avisa(s, 'timeupdate'); avisa(s, 'waiting'); }
    if (r >= 3 && a < 3 && s.pa && s.auto && s.el.hasAttribute('autoplay')) { if (s.mu || M(9, null)) { s.pa = false; avisa(s, 'play'); arranca(s, 0); } }
  }
  function mide(s) { M(21, s.el, s.w, s.h, s.visto ? 1 : 0); }
  function juega(s) { if (!s.visto) { s.visto = true; mide(s); } avisa(s, 'playing'); var p = s.pr; s.pr = []; if (p.length) g.setTimeout(function () { p.forEach(function (x) { x[0](); }); }, 0); }
  var para = function (s) { s.t = ahora(s); s.anda = false; };
  function rechaza(s, m, n) { var p = s.pr; s.pr = []; if (p.length) { var e = err(m, n); p.forEach(function (x) { x[1](e); }); } }
  function falla(s, c, m) { s.er = Object.create((g.MediaError || Object).prototype); ve(s.er, 'code', c); ve(s.er, 'message', m || ''); s.anda = false; s.ns = c == 4 ? 3 : 1; if (c == 4) s.rs = 0; if (VIVO == s) { VIVO = null; M(6, s.el); } avisa(s, 'error'); var p = s.pr; s.pr = []; if (p.length) g.setTimeout(function () { p.forEach(function (x) { x[1](err(m || 'The element has no supported sources.', 'NotSupportedError')); }); }, 0); }
  function suelta(s) { if (VIVO == s) { VIVO = null; M(6, s.el); } s.gen = 0; s.anda = false; }
  function queda(s) { if (VIVO == s) { VIVO = null; M(20, s.el); } s.gen = 0; s.anda = false; }      // ya no suena, pero se sigue viendo lo ultimo
  // que suene desde donde este. Con lo que ya este sonando, solo sigue
  function arranca(s, gesto) {
    if (s.pa || s.er || s.sk && s.ms && hasta(rat(s), s.t) < 0) return;
    if (VIVO == s && s.gen) { M(3, s.el, 0); return; }
    if (s.ms ? s.ms._st == 'closed' || hasta(rat(s), s.t) < s.t + (s.ms._st == 'ended' ? 0 : .15) : !s.cur || !s.son) return;
    var q = gesto || M(9, null) ? 1 : 0, t = Math.round(s.t * 1000), r = s.ms ? M(2, s.el, s.ms._id, s.t * 1e6 / 1000, 0, vol(s), q) : M(1, s.el, t, 0, vol(s), q, 0, s.cur);
    if (!r) { if (s.ms && M(9, null)) return; s.pa = true; avisa(s, 'pause'); rechaza(s, "play() failed because another element is playing.", 'NotAllowedError'); return; }
    VIVO = s; s.gen = r; s.anda = false; M(8, s.el, s.dur === s.dur && s.dur != Infinity ? Math.round(s.dur * 1000) : 0); late();
  }
  function late() { if (RELOJ) return; RELOJ = g.setInterval(function () { var s = VIVO; if (!s) { g.clearInterval(RELOJ); RELOJ = 0; return; } if (s.anda) { s.el.dispatchEvent(new g.Event('timeupdate')); if (s.ms) s.ms._mira(); if (s.jug.length) cuadros(s); } }, 250); }
  function cuadros(s) { var j = s.jug; s.jug = []; var t = now(), m = { presentationTime: t, expectedDisplayTime: t, width: s.w, height: s.h, mediaTime: ahora(s), presentedFrames: Math.round(ahora(s) * 25), processingDuration: 0 }; j.forEach(function (x) { try { x[1].call(s.el, t, m); } catch (e) { g.setTimeout(function () { throw e; }, 0); } }); }
  function acaba(s) {
    s.t = s.dur === s.dur && s.dur != Infinity ? s.dur : ahora(s); s.anda = false;
    if (s.el.hasAttribute('loop') && !s.ms) { s.t = 0; if (VIVO == s) { s.sal = 0; M(5, s.el, 0); M(3, s.el, 0); } avisa(s, 'seeking'); avisa(s, 'seeked'); return; }
    queda(s); s.fin = true; avisa(s, 'timeupdate'); if (!s.pa) { s.pa = true; avisa(s, 'pause'); } avisa(s, 'ended');
  }

  // lo que cuenta el motor. que: 1 por donde va el reproductor (est, pos ms, dur ms, banderas, ancho<<32|alto, error), 2 se lo han quitado,
  // 3 lo que mide un archivo (cual, mal, dur us, ancho, alto), 4 los mandos de la ventana (1 seguir o parar; 2 saltar a ms), 5 el flujo ha vuelto a empezar, 6 elemento nuevo, 7 un trozo (cual; 0 bien, 1 mal, 3 el ultimo; octetos)
  hide(g, '__medioEv', function (el, q, a, b, c, d, w, h, txt) {
    if (q == 20) { llena(el, a); return; }
    if (!(el instanceof HM)) return; var s = de(el);
    if (q == 6) { if (!s.ns && !s.cur && (el.getAttribute('src') || el.querySelector('source')) && el.getAttribute('preload') !== 'none') el.load(); return; }
    if (q == 7) { if (a == s.son && s.mas) s.mas(b, c); return; }
    if (q == 3) { if (a != s.son) return; if (b == 2) { trozos(s, s.cur); return; } if (b) { falla(s, 4, 'DEMUXER_ERROR_COULD_NOT_OPEN'); return; } s.ns = 1; if (c >= 0) { s.dur = c / 1e6; avisa(s, 'durationchange'); } s.w = d; s.h = w; mide(s); pon(s, 1); pon(s, 4); return; }
    if (q == 2) { if (VIVO == s) VIVO = null; s.gen = 0; para(s); if (!s.pa) { s.pa = true; avisa(s, 'timeupdate'); avisa(s, 'pause'); rechaza(s, 'The play() request was interrupted by a call to pause().', 'AbortError'); } return; }
    if (q == 5) { s.gen = a; return; }
    if (q == 4 && a == 3) { if (s.mio || (!s.tocado && s.pa)) { s.mio = true; a = 1; } else return; }      // un clic en uno sin mandos: si la pagina no lo lleva, SOMA si
    if (q == 4) { if (a == 1) { s.dentro = true; try { if (s.pa) mudo(el.play()); else el.pause(); } finally { s.dentro = false; } } else if (a == 2) el.currentTime = b / 1000; return; }
    if (q != 1 || VIVO != s) return;
    if (a == 4) { falla(s, s.rs >= 2 ? 3 : 4, txt || 'PIPELINE_ERROR_DECODE'); return; }
    if (w && h && (s.w != w || s.h != h) && a == 2) { s.w = w; s.h = h; mide(s); avisa(s, 'resize'); }
    if (!s.ms && c > 0 && Math.abs((s.dur || 0) - c / 1000) > .5) { s.dur = c / 1000; avisa(s, 'durationchange'); if (s.rs < 1) pon(s, 1); }
    if (a == 3) { if (!s.ms || s.ms._st == 'ended') acaba(s); return; }
    if (a != 2) return;
    if (s.sal >= 0) { if (Math.abs(b / 1000 - s.sal) > 3 && s.sal > 1) return; s.sal = -1; }      // aun va por donde iba antes del salto
    var corre = !(d & 3); s.t = b / 1000; s.en = now();
    if (s.sk) llega(s);
    if (corre && !s.anda && !s.pa) { s.anda = true; s.fin = false; if (s.rs < 4) { if (s.ms) s.ms._mira(); else pon(s, 4); } else if (s.esp) juega(s); }
    else if (!corre) { s.anda = false; if (d & 2 && !s.pa && !(d & 1)) { if (s.ms) { if (s.rs > 2) pon(s, 2); s.ms._mira(); } else if (!s.esp) { s.esp = true; avisa(s, 'waiting'); } } }
    if (corre) s.esp = false;
  });

  // ------------------------------------------------------------ elegir de donde sale
  var DIR = new Map();                                                    // blob: -> MediaSource
  function abandona(s) {
    s.id++; suelta(s); rechaza(s, 'The play() request was interrupted by a new load request.', 'AbortError'); var ms = s.ms; s.ms = null; if (ms) ms._cierra();
    if (s.ns == 2 || s.ns == 1) avisa(s, s.ns == 2 ? 'abort' : 'emptied'); s.ns = 0; s.rs = 0; s.er = null; s.dado = false; s.fin = false; s.sk = false; s.sal = -1; s.dur = NaN; s.t = 0; s.w = s.h = 0; s.visto = false; mide(s); s.cur = ''; s.son = 0; s.auto = true;
  }
  // SOMA_1039: lo que ya esta en la pagina (data:, blob: de un File o de algo bajado entero) se reproduce como un MediaSource que hace la casa
  function local(s, u) {
    var id = s.id, mal = function () { if (s.id == id) falla(s, 4, 'MEDIA_ELEMENT_ERROR: Format error'); };
    FE.call(g, u).then(function (r) { return r.arrayBuffer(); }).then(function (d) {
      if (s.id != id) return; var ms = new MediaSource(); ms._id = M(10, null); s.ms = ms; ms._el = s; ms._st = 'open'; var i = M(11, null, ms._id), b = haz(SourceBuffer, ms, i, ''); ms._s._l.push(b); ms._a._l.push(b);
      if (i < 0 || M(22, null, ms._id, i, 0, 0, 0, d) < 0) { mal(); return; } ms._datos(); if (s.rs < 1) { mal(); return; } var du = ms._d; ms._fin(); if (du < Infinity && du > ms._d + .1) ms._dur(du); }).catch(mal);
  }
  // un MP4 en trozos (moof) dado como archivo, como los de Reddit: se va bajando a pedazos y se reproduce como un MediaSource, con 40 s por delante
  function trozos(s, u) {
    var id = s.id, ms = new MediaSource(), pos = 0, i, b, mal = function () { falla(s, 4, 'MEDIA_ELEMENT_ERROR: Format error'); }; ms._id = M(10, null); s.ms = ms; ms._el = s; ms._st = 'open'; i = M(11, null, ms._id); if (i < 0) { mal(); return; }
    b = haz(SourceBuffer, ms, i, ''); ms._s._l.push(b); ms._a._l.push(b); s.auto = true;
    var pide = function () { s.son = M(24, s.el, ms._id, i, pos, 1 << 20, 0, u); if (!s.son) acabo(); }, acabo = function () { if (!pos) { mal(); return; } var d = ms._d; ms._fin(); if (d < Infinity && d > ms._d + .1) ms._dur(d); };
    var sigue = function () { if (s.id != id || ms._st != 'open') return; var t = ahora(s), e = hasta(ms._ratos(), t); if (e < 0 || e - t < 40) pide(); else g.setTimeout(sigue, 1000); };
    s.mas = function (e, n) { if (s.id != id) return; if (e == 1) { acabo(); return; } pos += n; b._c = null; ms._c = null; ms._datos(); if (e == 3) acabo(); else { ms._mira(); sigue(); } };
    pide();
  }
  function prueba(s, u, de_source) {
    s.cur = u; s.ns = 2; avisa(s, 'loadstart'); var b = DIR.get(u.split('#')[0]);
    if (b) { if (b._el) { falla(s, 4, 'MediaSource already attached'); return; } s.ms = b; b._abre(s); return; }
    if (/^(blob|data):/i.test(u)) { local(s, u); return; }
    var r = M(7, s.el, 0, 0, 0, 0, 0, u); if (!r) { if (de_source) return false; falla(s, 4, 'MEDIA_ELEMENT_ERROR: Format error'); return; } s.son = r; return true;
  }
  function elige(s) {
    var el = s.el, u; abandona(s); if (M.sub) M.sub(el); s.pa = s.pa !== false;
    if (s.obj && s.obj._abre) { s.ns = 2; avisa(s, 'loadstart'); if (s.obj._el) { falla(s, 4, 'MediaSource already attached'); return; } s.ms = s.obj; s.obj._abre(s); return; }
    if (el.hasAttribute('src')) { u = el.getAttribute('src'); if (!u.trim()) { s.ns = 3; falla(s, 4, 'MEDIA_ELEMENT_ERROR: Empty src attribute'); return; } prueba(s, g.__abs ? g.__abs(u) : new g.URL(u, doc.baseURI).href); return; }
    var L = [].filter.call(el.children, function (c) { return c.tagName == 'SOURCE'; }); if (!L.length) { s.ns = 0; return; }
    for (var i = 0; i < L.length; i++) { var c = L[i], sr = c.getAttribute('src'), ty = c.getAttribute('type'); if (sr && (!ty || sabe(ty))) { if (/\.m3u8(\?|$)/i.test(sr) && !ty) continue; var a; try { a = new g.URL(sr, doc.baseURI).href; } catch (e) { continue; } if (prueba(s, a, true) !== false) return; } (function (c) { g.setTimeout(function () { c.dispatchEvent(new g.Event('error')); }, 0); })(c); }
    s.ns = 3; rechaza(s, 'Failed to load because no supported source was found.', 'NotSupportedError');
  }

  // ------------------------------------------------------------ HTMLMediaElement
  ve(MP, 'load', function load() { var s = de(this); s.pa = true; elige(s); });
  ve(MP, 'canPlayType', function canPlayType(t) { if (!arguments.length) throw new TypeError("Failed to execute 'canPlayType' on 'HTMLMediaElement': 1 argument required, but only 0 present."); return sabe(t, false); });
  ve(MP, 'play', function play() {
    var s; try { s = de(this); } catch (e) { return Promise.reject(e); } var q = M(9, null); if (!s.dentro) s.tocado = true;
    if (s.er && s.er.code == 4) return Promise.reject(err('The element has no supported sources.', 'NotSupportedError'));
    if (!q && !s.mu && s.vol > 0) return Promise.reject(err("play() failed because the user didn't interact with the document first. https://goo.gl/xX8pDD", 'NotAllowedError'));
    if (!s.ns) elige(s);
    if (s.ns == 3 && !s.ms) return Promise.reject(err('Failed to load because no supported source was found.', 'NotSupportedError'));
    var p = new Promise(function (a, b) { s.pr.push([a, b]); });
    s.auto = false; if (s.fin) { s.fin = false; s.t = 0; s.sk = true; avisa(s, 'seeking'); }
    if (s.pa) { s.pa = false; avisa(s, 'play'); arranca(s, q == 2 ? 1 : 0); if (s.pa) return p; if (s.rs < 3) avisa(s, 'waiting'); else if (s.sk) { s.rs = 1; avisa(s, 'waiting'); llega(s); } else juega(s); }
    else if (s.rs >= 3) { var x = s.pr; s.pr = []; luego(function () { x.forEach(function (y) { y[0](); }); }); }
    return p;
  });
  ve(MP, 'pause', function pause() { var s = de(this); if (!s.dentro) s.tocado = true; if (!s.ns) elige(s); s.auto = false; if (s.pa) return; s.pa = true; para(s); if (VIVO == s) M(3, this, 1); avisa(s, 'timeupdate'); avisa(s, 'pause'); rechaza(s, 'The play() request was interrupted by a call to pause(). https://goo.gl/LdLk22', 'AbortError'); });
  function llega(s) { s.sk = false; avisa(s, 'timeupdate'); avisa(s, 'seeked'); if (s.ms) s.ms._mira(); else pon(s, 4); }      // el salto ha acabado
  function salta(s, v) {
    if (s.rs < 1) { s.t = v; return; }
    if (s.dur === s.dur && v > s.dur) v = s.dur; if (v < 0) v = 0;
    s.sk = true; s.anda = false; s.t = v; s.fin = false; s.auto = false; avisa(s, 'seeking'); s.rs = 1; if (!s.pa) avisa(s, 'waiting');
    if (s.ms) { if (hasta(rat(s), v) < 0 || s.pa) queda(s); else s.gen = 0; if (hasta(rat(s), v) < 0) return; if (s.pa) { var r = M(2, s.el, s.ms._id, v * 1000, 1, vol(s), M(9, null) ? 1 : 0); if (r) { VIVO = s; s.gen = r; late(); } llega(s); return; } arranca(s, 0);      // en pausa: que se vea la imagen de alli
    if (VIVO != s) s.ms._mira(); return; }
    if (VIVO == s) { s.sal = v; M(5, s.el, Math.round(v * 1000)); if (!s.pa) return; }
    llega(s);
  }
  var num = function (v, k) { v = +v; if (!isFinite(v)) throw new TypeError("Failed to set the '" + k + "' property on 'HTMLMediaElement': The provided double value is non-finite."); return v; };
  acc(MP, 'currentTime', function () { return ahora(de(this)); }, function (v) { salta(de(this), num(v, 'currentTime')); });
  ve(MP, 'fastSeek', function fastSeek(v) { salta(de(this), num(v, 'currentTime')); });
  [['duration', 'dur'], ['paused', 'pa'], ['ended', 'fin'], ['seeking', 'sk'], ['readyState', 'rs'], ['networkState', 'ns'], ['error', 'er'], ['currentSrc', 'cur']].forEach(function (x) { acc(MP, x[0], function () { return de(this)[x[1]]; }, undefined); });
  acc(MP, 'buffered', function () { return ratos(rat(de(this))); }); acc(MP, 'played', function () { var s = de(this), t = ahora(s); return ratos(t > 0 && !s.sk ? [0, t] : []); });
  acc(MP, 'seekable', function () { var s = de(this); if (s.ms && s.dur == Infinity) { var r = s.ms._vivo || rat(s); return ratos(r.length ? [r[0], r[r.length - 1]] : []); } return ratos(s.rs >= 1 && s.dur === s.dur ? [0, s.dur] : []); });
  acc(MP, 'volume', function () { return de(this).vol; }, function (v) { var s = de(this); v = num(v, 'volume'); if (v < 0 || v > 1) throw err("Failed to set the 'volume' property on 'HTMLMediaElement': The volume provided (" + v + ') is outside the range [0, 1].', 'IndexSizeError'); if (v == s.vol) return; s.vol = v; if (VIVO == s) M(4, this, vol(s)); avisa(s, 'volumechange'); });
  acc(MP, 'muted', function () { return de(this).mu; }, function (v) { var s = de(this); v = !!v; if (v == s.mu) return; s.mu = v; if (VIVO == s) M(4, this, vol(s)); avisa(s, 'volumechange'); });
  acc(MP, 'playbackRate', function () { return de(this).ra; }, function (v) { var s = de(this); v = num(v, 'playbackRate'); if (v == s.pra) return; s.pra = v; avisa(s, 'ratechange'); });      // SOMA va siempre a 1x: no se dice otra cosa
  acc(MP, 'defaultPlaybackRate', function () { return de(this).dra; }, function (v) { var s = de(this); v = num(v, 'defaultPlaybackRate'); if (v != s.dra) { s.dra = v; avisa(s, 'ratechange'); } });
  acc(MP, 'srcObject', function () { return de(this).obj; }, function (o) { if (o !== null && !(o instanceof MediaSource) && !(g.MediaStream && o instanceof g.MediaStream)) throw new TypeError("Failed to set the 'srcObject' property on 'HTMLMediaElement': The provided value is not of type '(MediaSourceHandle or MediaStream)'."); var s = de(this); s.obj = o; this.load(); });
  ve(MP, 'setAttribute', function setAttribute(k, v) { var r = g.Element.prototype.setAttribute.apply(this, arguments); if (String(k).toLowerCase() == 'src') this.load(); return r; });
  acc(MP, 'src', function () { var v = this.getAttribute('src'); if (!v) return ''; try { return new g.URL(v, doc.baseURI).href; } catch (e) { return v; } }, function (v) { this.setAttribute('src', v); });
  acc(VP, 'videoWidth', function () { return de(this).w; }); acc(VP, 'videoHeight', function () { return de(this).h; });
  ve(VP, 'getVideoPlaybackQuality', function getVideoPlaybackQuality() { var s = de(this), n = Math.round(ahora(s) * 25); return { creationTime: now(), totalVideoFrames: n, droppedVideoFrames: 0, corruptedVideoFrames: 0 }; });
  var nj = 0; ve(VP, 'requestVideoFrameCallback', function requestVideoFrameCallback(f) { if (typeof f != 'function') throw new TypeError("Failed to execute 'requestVideoFrameCallback' on 'HTMLVideoElement': parameter 1 is not of type 'Function'."); de(this).jug.push([++nj, f]); return nj; }); ve(VP, 'cancelVideoFrameCallback', function cancelVideoFrameCallback(i) { var s = de(this); s.jug = s.jug.filter(function (x) { return x[0] != i; }); });
  // un <source> que llega despues
  var IB = g.Node.prototype.appendChild; ['appendChild', 'insertBefore'].forEach(function (k) { var f = g.Node.prototype[k]; ve(MP, k, function () { var r = f.apply(this, arguments), n = arguments[0]; if (n && n.tagName == 'SOURCE') { var s = de(this); if (!s.ns || s.ns == 3 && !this.hasAttribute('src')) { var t = this; luego(function () { if (!s.ns || s.ns == 3) { s.ns = 0; elige(s); } }); } } return r; }); });

  // ------------------------------------------------------------ MediaSource
  var ev = function (C, l) { l.forEach(function (k) { acc(C.prototype, 'on' + k, function () { return this['_on' + k] || null; }, function (f) { hide(this, '_on' + k, typeof f == 'function' ? f : null); }); }); };
  var lanza = function (o, t) { o.dispatchEvent(new g.Event(t)); };
  class SourceBufferList extends ET { constructor() { super(); if (!hecho) throw new TypeError('Illegal constructor'); hide(this, '_l', []); } get length() { return this._l.length; } [Symbol.iterator]() { return this._l[Symbol.iterator](); }
    _pon() { for (var i = 0; i < Math.max(this._l.length, this._n || 0); i++) { if (i < this._l.length) Object.defineProperty(this, i, { value: this._l[i], configurable: true, enumerable: true }); else delete this[i]; } hide(this, '_n', this._l.length); } }
  var hecho = false, haz = function (C) { hecho = true; try { return new C(arguments[1], arguments[2], arguments[3]); } finally { hecho = false; } };
  var US = function (s) { return s == Infinity ? 9e15 : Math.round(s * 1e6); };
  class SourceBuffer extends ET {
    constructor(ms, i, t) { super(); if (!hecho) throw new TypeError('Illegal constructor'); hide(this, '_ms', ms); hide(this, '_i', i); hide(this, '_t', t); hide(this, '_o', 0); hide(this, '_w', [0, Infinity]); hide(this, '_u', false); hide(this, '_m', 'segments'); hide(this, '_v', 0); hide(this, '_c', null); hide(this, '_r', null); }
    _vale(f) { if (this._i < 0) throw err("Failed to execute '" + f + "' on 'SourceBuffer': This SourceBuffer has been removed from the parent media source.", 'InvalidStateError'); if (this._u) throw err("Failed to execute '" + f + "' on 'SourceBuffer': This SourceBuffer is still processing an 'appendBuffer' or 'remove' operation.", 'InvalidStateError'); if (this._ms._st == 'ended') this._ms._reabre(); }
    get updating() { return this._u; }
    get mode() { return this._m; } set mode(v) { if (v != 'segments' && v != 'sequence') return; this._vale('mode'); this._m = v; }
    get buffered() { if (this._i < 0) throw err("Failed to read the 'buffered' property from 'SourceBuffer': This SourceBuffer has been removed from the parent media source.", 'InvalidStateError'); return ratos(this._ra().slice()); }
    _ra() { if (!this._c) this._c = (M(14, null, this._ms._id, this._i) || []).map(function (x) { return x / 1e6; }); return this._c; }
    get timestampOffset() { return this._o; } set timestampOffset(v) { v = +v; if (!isFinite(v)) throw new TypeError("Failed to set the 'timestampOffset' property on 'SourceBuffer': The provided double value is non-finite."); this._vale('timestampOffset'); this._o = v; }
    get appendWindowStart() { return this._w[0]; } set appendWindowStart(v) { this._vale('appendWindowStart'); v = +v; if (!(v >= 0) || v >= this._w[1]) throw new TypeError("Failed to set the 'appendWindowStart' property on 'SourceBuffer': The value provided (" + v + ') is outside the range.'); this._w[0] = v; }
    get appendWindowEnd() { return this._w[1]; } set appendWindowEnd(v) { this._vale('appendWindowEnd'); v = +v; if (!(v > this._w[0])) throw new TypeError("Failed to set the 'appendWindowEnd' property on 'SourceBuffer': The value provided (" + v + ') is less than or equal to the minimum bound.'); this._w[1] = v; }
    get audioTracks() { return pistas; } get videoTracks() { return pistas; }
    _hace(f) {                                                            // en otro turno, con updatestart, update y updateend
      var t = this, v = ++this._v; this._u = true; g.setTimeout(function () { if (t._v != v) return; lanza(t, 'updatestart'); if (t._v != v) return; var r = f(); t._c = null; if (t._ms) t._ms._c = null; t._u = false; if (r < 0) { lanza(t, 'error'); lanza(t, 'updateend'); t._ms._fin('decode'); return; } if (t._ms._el) t._ms._datos(); lanza(t, 'update'); lanza(t, 'updateend'); if (t._ms._el) t._ms._mira(); }, 0); }
    appendBuffer(d) {
      if (!(d instanceof g.ArrayBuffer) && !g.ArrayBuffer.isView(d)) throw new TypeError("Failed to execute 'appendBuffer' on 'SourceBuffer': parameter 1 is not of type 'ArrayBuffer'.");
      this._vale('appendBuffer'); var ms = this._ms, s = ms._el, i = this._i; if (s && s.er) throw err("Failed to execute 'appendBuffer' on 'SourceBuffer': The HTMLMediaElement.error attribute is not null.", 'InvalidStateError');
      var pos = s ? US(ahora(s)) : 0, o = US(this._o), a = US(this._w[0]), b = US(this._w[1]);
      if (M(12, null, ms._id, i, 0, 0, 0, null, pos) == -2) throw err("Failed to execute 'appendBuffer' on 'SourceBuffer': The SourceBuffer is full, and cannot free space to append additional buffers.", 'QuotaExceededError');
      var c = d instanceof g.ArrayBuffer ? d.slice(0) : d.buffer.slice(d.byteOffset, d.byteOffset + d.byteLength); this._hace(function () { return M(12, null, ms._id, i, o, a, b, c, pos); }); }
    abort() { if (this._i < 0 || this._ms._st != 'open') throw err("Failed to execute 'abort' on 'SourceBuffer': The parent media source is not open.", 'InvalidStateError'); if (this._u) { this._v++; this._u = false; lanza(this, 'abort'); lanza(this, 'updateend'); } M(15, null, this._ms._id, this._i); this._w = [0, Infinity]; }
    remove(a, b) { a = +a; b = +b; this._vale('remove'); if (!(a >= 0) || a > this._ms._d) throw new TypeError("Failed to execute 'remove' on 'SourceBuffer': The start provided (" + a + ') is outside the range.'); if (!(b > a)) throw new TypeError("Failed to execute 'remove' on 'SourceBuffer': The end value provided (" + b + ') must be greater than the start value provided (' + a + ').'); var ms = this._ms, i = this._i; this._hace(function () { M(13, null, ms._id, i, US(a), US(b)); return 1; }); }
    changeType(t) { if (!sabe(t, true)) throw err("Failed to execute 'changeType' on 'SourceBuffer': The type provided ('" + t + "') is not supported.", 'NotSupportedError'); this._vale('changeType'); M(15, null, this._ms._id, this._i); this._t = t; }
  }
  var pistas = Object.create(ET.prototype); hide(pistas, 'length', 0); hide(pistas, 'getTrackById', function () { return null; });
  class MediaSource extends ET {
    constructor() { super(); hide(this, '_id', 0); hide(this, '_st', 'closed'); hide(this, '_d', NaN); hide(this, '_el', null); hide(this, '_s', haz(SourceBufferList)); hide(this, '_a', haz(SourceBufferList)); hide(this, '_c', null); hide(this, '_vivo', null); hide(this, '_ini', false); }
    static isTypeSupported(t) { if (!arguments.length) throw new TypeError("Failed to execute 'isTypeSupported' on 'MediaSource': 1 argument required, but only 0 present."); return sabe(t, true) != ''; }
    static get canConstructInDedicatedWorker() { return false; }
    get readyState() { return this._st; } get sourceBuffers() { return this._s; } get activeSourceBuffers() { return this._a; }
    get duration() { return this._st == 'closed' ? NaN : this._d; }
    set duration(v) { v = +v; if (v < 0 || v !== v) throw new TypeError("Failed to set the 'duration' property on 'MediaSource': The value provided (" + v + ') is less than the minimum bound (0).'); if (this._st != 'open') throw err("Failed to set the 'duration' property on 'MediaSource': The MediaSource's readyState is not 'open'.", 'InvalidStateError'); if (this._s._l.some(function (b) { return b._u; })) throw err("Failed to set the 'duration' property on 'MediaSource': The 'updating' attribute is true on one or more of this MediaSource's SourceBuffers.", 'InvalidStateError'); this._dur(v); }
    _dur(v) { if (v === this._d) return; this._d = v; var s = this._el; if (s) { s.dur = v; avisa(s, 'durationchange'); } }
    _abre(s) { if (!this._id) this._id = M(10, null); this._el = s; this._ini = false; var t = this, id = s.id; g.setTimeout(function () { if (t._el != s || s.id != id) return; t._st = 'open'; lanza(t, 'sourceopen'); }, 0); }
    _reabre() { this._st = 'open'; M(16, null, this._id, 0); lanza(this, 'sourceopen'); }
    _cierra() { this._el = null; this._st = 'closed'; this._d = NaN; this._c = null; var t = this; this._s._l.forEach(function (b) { M(19, null, t._id, b._i); b._i = -1; b._v++; b._u = false; }); this._s._l.length = 0; this._a._l.length = 0; this._s._pon(); this._a._pon(); if (this._id) M(17, null, this._id); this._id = 0; lanza(this, 'sourceclose'); }
    addSourceBuffer(t) {
      if (String(t) === '') throw new TypeError("Failed to execute 'addSourceBuffer' on 'MediaSource': The type provided is empty."); if (!sabe(t, true)) throw err("Failed to execute 'addSourceBuffer' on 'MediaSource': The type provided ('" + t + "') is unsupported.", 'NotSupportedError');
      if (this._st != 'open') throw err("Failed to execute 'addSourceBuffer' on 'MediaSource': The MediaSource's readyState is not 'open'.", 'InvalidStateError');
      var i = M(11, null, this._id); if (i < 0) throw err("Failed to execute 'addSourceBuffer' on 'MediaSource': This MediaSource has reached the limit of SourceBuffer objects it can handle. No additional SourceBuffer objects may be added.", 'QuotaExceededError');
      var b = haz(SourceBuffer, this, i, t), l = this._s; l._l.push(b); l._pon(); this._a._l.push(b); this._a._pon(); this._c = null; g.setTimeout(function () { lanza(l, 'addsourcebuffer'); }, 0); return b; }
    removeSourceBuffer(b) { var i = this._s._l.indexOf(b); if (i < 0) throw err("Failed to execute 'removeSourceBuffer' on 'MediaSource': The SourceBuffer provided is not contained in this MediaSource.", 'NotFoundError'); M(19, null, this._id, b._i); b._i = -1; b._v++; b._u = false; this._s._l.splice(i, 1); this._s._pon(); i = this._a._l.indexOf(b); this._a._l.splice(i, 1); this._a._pon(); this._c = null; var l = this._s; g.setTimeout(function () { lanza(l, 'removesourcebuffer'); }, 0); }
    endOfStream(e) { if (this._st != 'open') throw err("Failed to execute 'endOfStream' on 'MediaSource': The MediaSource's readyState is not 'open'.", 'InvalidStateError'); if (this._s._l.some(function (b) { return b._u; })) throw err("Failed to execute 'endOfStream' on 'MediaSource': The 'updating' attribute is true on one or more of this MediaSource's SourceBuffers.", 'InvalidStateError'); this._fin(e); }
    _fin(e) {
      if (this._st != 'open') return; this._st = 'ended'; var t = this, s = this._el; g.setTimeout(function () { lanza(t, 'sourceended'); }, 0);
      if (e) { if (s) falla(s, e == 'network' ? (s.rs ? 2 : 4) : (s.rs ? 3 : 4), e == 'network' ? 'MEDIA_SOURCE: network' : 'CHUNK_DEMUXER_ERROR_APPEND_FAILED'); return; }
      var m = 0; this._s._l.forEach(function (b) { var r = b._ra(); if (r.length) m = Math.max(m, r[r.length - 1]); }); M(16, null, this._id, 1); this._c = null; if (m && !(Math.abs(m - this._d) < 1e-6)) this._dur(m); this._mira(); }
    setLiveSeekableRange(a, b) { if (this._st != 'open') throw err("Failed to execute 'setLiveSeekableRange' on 'MediaSource': The MediaSource's readyState is not 'open'.", 'InvalidStateError'); this._vivo = [+a, +b]; } clearLiveSeekableRange() { this._vivo = null; }
    _ratos() { if (this._c) return this._c; var l = this._s._l, r = null, fin = this._st == 'ended', m = 0, L = l.map(function (b) { return b._ra(); }).filter(function (x) { return x.length; }); if (L.length < l.length) return this._c = []; L.forEach(function (x) { m = Math.max(m, x[x.length - 1]); }); L.forEach(function (x) { if (fin && x[x.length - 1] < m) { x = x.slice(); x[x.length - 1] = m; } r = r ? cruza(r, x) : x; }); return this._c = r || []; }
    _datos() {                                                            // ha llegado algo: la cabecera, si faltaba, y lo que se puede reproducir ya
      var s = this._el, t = this; if (!s || this._ini && s.rs >= 1) return; var l = this._s._l, ok = l.length > 0, w = 0, h = 0, d = 0;
      l.forEach(function (b) { var i = M(18, null, t._id, b._i) || []; if (!i[0] && !i[1]) ok = false; if (i[0]) { w = i[2]; h = i[3]; } d = Math.max(d, i[4] || 0); }); if (!ok) return;
      this._ini = true; if (this._d !== this._d) this._dur(d > 0 ? d / 1e6 : Infinity); s.w = w; s.h = h; mide(s); s.ns = 2; if (s.rs < 1) pon(s, 1); }
    _mira() {
      var s = this._el; if (!s || s.rs < 1 || s.er) return; var r = this._ratos(), t = ahora(s), e = hasta(r, t), fin = this._st == 'ended';
      if (e < 0) { if (fin && s.dur === s.dur && t >= s.dur - .1) return; if (s.rs > 1) pon(s, s.anda ? 2 : 1); return; }
      if (this._e != e) { this._e = e; avisa(s, 'progress'); } if (s.sk) { if (!s.pa) { arranca(s, 0); if (VIVO == s) return; } s.sk = false; avisa(s, 'timeupdate'); avisa(s, 'seeked'); }
      pon(s, fin || e - t > 1 ? 4 : e - t > .15 ? 3 : 2); if (!s.pa) arranca(s, 0); }
  }
  ['SourceBufferList', 'SourceBuffer', 'MediaSource'].forEach(function (n, i) { var C = [SourceBufferList, SourceBuffer, MediaSource][i]; Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); hide(g, n, C); });
  ev(SourceBufferList, ['addsourcebuffer', 'removesourcebuffer']); ev(SourceBuffer, ['updatestart', 'update', 'updateend', 'error', 'abort']); ev(MediaSource, ['sourceopen', 'sourceended', 'sourceclose']);
  if (g.URL) { var CO = g.URL.createObjectURL, RO = g.URL.revokeObjectURL, nd = 0; hide(g.URL, 'createObjectURL', function createObjectURL(o) { if (o instanceof MediaSource) { var u = 'blob:' + (g.location.origin == 'null' ? 'null' : g.location.origin) + '/' + (g.crypto && g.crypto.randomUUID ? g.crypto.randomUUID() : 'medio-' + (++nd)); DIR.set(u, o); return u; } return CO.apply(this, arguments); });
    hide(g.URL, 'revokeObjectURL', function revokeObjectURL(u) { if (DIR.has(String(u))) { DIR.delete(String(u)); return; } return RO.apply(this, arguments); }); }

  // ------------------------------------------------------------ SOMA_1037_COMPLETA: pantalla completa (web_completa.inc). El motor avisa (20) cuando la ventana ya tiene su tamano
  var EP = g.Element.prototype, LL = null, PL = [], T = function (m) { return new TypeError(m); };
  var donde = function (raiz) { var e = LL; while (e) { var r = e.getRootNode(); if (r === raiz) return e; if (!r || !r.host) return null; e = r.host; } return null; };
  var aviso = function (e, n) { [n, 'webkit' + n].forEach(function (k) { e.dispatchEvent(new g.Event(k, { bubbles: true, composed: true })); }); };
  var llena = function (e, si) { var l = PL; PL = []; LL = si ? e : null; aviso(e.isConnected ? e : doc, 'fullscreenchange'); l.forEach(function (p) { p[0](); }); };
  var espera = function () { return new Promise(function (a, b) { PL.push([a, b]); }); };
  var pideLlena = function (e) {
    var q = "Failed to execute 'requestFullscreen' on 'Element': ", no = function (m) { g.setTimeout(function () { aviso(e.isConnected ? e : doc, 'fullscreenerror'); }, 0); return Promise.reject(T(q + m)); };
    if (!e.isConnected) return no('The element is not connected to the document.'); if (e === LL) return Promise.resolve();
    var r = M(30, e, 1); if (r == -1) return no('API can only be initiated by a user gesture.'); if (r != 1) return no('Disallowed by permissions policy'); LL = e; return espera(); };
  var quitaLlena = function () { if (!LL) return Promise.reject(T("Failed to execute 'exitFullscreen' on 'Document': Document not active")); LL = null; M(30, null, 0); return espera(); };
  ve(EP, 'requestFullscreen', function requestFullscreen(o) { return pideLlena(this); }); ['webkitRequestFullscreen', 'webkitRequestFullScreen'].forEach(function (k) { ve(EP, k, function () { mudo(pideLlena(this)); }); });
  var DP = g.Document.prototype, SP = g.ShadowRoot && g.ShadowRoot.prototype; delete doc.fullscreenElement; delete doc.exitFullscreen; delete doc.fullscreenEnabled;
  [DP, SP].forEach(function (o) { if (o) ['fullscreenElement', 'webkitFullscreenElement', 'webkitCurrentFullScreenElement'].forEach(function (k) { acc(o, k, function () { return donde(this); }, function () {}); }); });
  ['fullscreenEnabled', 'webkitFullscreenEnabled'].forEach(function (k) { acc(DP, k, function () { return M(30, null, 2) == 1; }, function () {}); }); ['webkitIsFullScreen', 'fullscreen'].forEach(function (k) { acc(DP, k, function () { return !!LL; }, function () {}); });
  ve(DP, 'exitFullscreen', function exitFullscreen() { return quitaLlena(); }); ['webkitExitFullscreen', 'webkitCancelFullScreen'].forEach(function (k) { ve(DP, k, function () { mudo(quitaLlena()); }); });
  ['webkitEnterFullscreen', 'webkitEnterFullScreen'].forEach(function (k) { ve(VP, k, function () { mudo(pideLlena(this)); }); }); ['webkitExitFullscreen', 'webkitExitFullScreen'].forEach(function (k) { ve(VP, k, function () { mudo(quitaLlena()); }); });
  acc(VP, 'webkitSupportsFullscreen', function () { return true; }); acc(VP, 'webkitDisplayingFullscreen', function () { return LL === this; });

  // ------------------------------------------------------------ navigator: que se puede y que no
  var nav = g.navigator, fmt = function (c, mse) { var v = c && c.video, a = c && c.audio, ok = true; if (v) ok = ok && sabe(v.contentType, mse) != '' && !(v.width > 1920) && !(v.height > 1088) && !(v.framerate > 61); if (a) ok = ok && sabe(a.contentType, mse) != ''; return ok; };
  var MC = {}; hide(MC, 'decodingInfo', function decodingInfo(c) { if (!c || (!c.video && !c.audio)) return Promise.reject(new TypeError("Failed to execute 'decodingInfo' on 'MediaCapabilities': The configuration dictionary has neither |video| nor |audio| specified.")); var ok = !c.keySystemConfiguration && fmt(c, c.type == 'media-source'); return Promise.resolve({ supported: ok, smooth: ok, powerEfficient: false, configuration: c, keySystemAccess: null }); });
  hide(MC, 'encodingInfo', function encodingInfo(c) { return Promise.resolve({ supported: false, smooth: false, powerEfficient: false, configuration: c }); }); Object.defineProperty(MC, Symbol.toStringTag, { value: 'MediaCapabilities', configurable: true });
  Object.defineProperty(nav, 'mediaCapabilities', { get: function () { return MC; }, configurable: true, enumerable: true });
  if (!nav.requestMediaKeySystemAccess) hide(nav, 'requestMediaKeySystemAccess', function requestMediaKeySystemAccess() { return Promise.reject(err('Unsupported keySystem or supportedConfigurations.', 'NotSupportedError')); });
  if (!nav.mediaSession) { var SE = { metadata: null, playbackState: 'none', setActionHandler: function setActionHandler() {}, setPositionState: function setPositionState() {} }; Object.defineProperty(SE, Symbol.toStringTag, { value: 'MediaSession', configurable: true }); Object.defineProperty(nav, 'mediaSession', { get: function () { return SE; }, configurable: true, enumerable: true }); if (!g.MediaMetadata) hide(g, 'MediaMetadata', class MediaMetadata { constructor(o) { o = o || {}; this.title = String(o.title || ''); this.artist = String(o.artist || ''); this.album = String(o.album || ''); this.artwork = o.artwork || []; } }); }
})(this);
