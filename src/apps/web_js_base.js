// SOMA_968_LENGUA: lo que faltaba del propio lenguaje (iteradores con map/filter/take..., Promise.try, los simbolos de las expresiones
// regulares, toHex/toBase64, marcas de Object.prototype.toString). Va el primero, tambien en los workers.
(function (g) {
  'use strict';
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var falta = function (o, m) { for (var k in m) if (!(k in o)) hide(o, k, m[k]); };
  var marca = function (C, n) { if (C && C.prototype && !Object.prototype.hasOwnProperty.call(C.prototype, Symbol.toStringTag)) Object.defineProperty(C.prototype, Symbol.toStringTag, { value: n, configurable: true }); };
  ['Promise', 'Map', 'Set', 'WeakMap', 'WeakSet', 'Symbol', 'BigInt', 'DataView', 'WeakRef'].forEach(function (n) { marca(g[n], n); });
  if (g.JSON && !g.JSON[Symbol.toStringTag]) Object.defineProperty(g.JSON, Symbol.toStringTag, { value: 'JSON', configurable: true });
  if (g.Reflect && !g.Reflect[Symbol.toStringTag]) Object.defineProperty(g.Reflect, Symbol.toStringTag, { value: 'Reflect', configurable: true });
  [g.Array, g.Map, g.Set, g.Promise, g.RegExp, g.ArrayBuffer].forEach(function (C) { if (C && !Object.prototype.hasOwnProperty.call(C, Symbol.species)) Object.defineProperty(C, Symbol.species, { get: function () { return this; }, configurable: true }); });
  if (!Array.prototype[Symbol.unscopables]) { var u = Object.create(null); ['at', 'copyWithin', 'entries', 'fill', 'find', 'findIndex', 'findLast', 'findLastIndex', 'flat', 'flatMap', 'includes', 'keys', 'toReversed', 'toSorted', 'toSpliced', 'values'].forEach(function (k) { u[k] = true; }); Object.defineProperty(Array.prototype, Symbol.unscopables, { value: u, configurable: true }); }

  // ------------------------------------------------------------ Iterator y sus metodos
  var AP = Object.getPrototypeOf([][Symbol.iterator]()), GP = Object.getPrototypeOf(function* () {}.prototype), IP = {};
  var fun = function (f) { if (typeof f != 'function') throw new TypeError(String(f) + ' is not a function'); return f; };
  var num = function (n) { n = Number(n); if (n !== n) throw new RangeError(n + ' must be positive'); n = Math.trunc(n); if (n < 0) throw new RangeError(n + ' must be positive'); return n; };
  var cierra = function (it) { var r = it && it.return; if (typeof r == 'function') r.call(it); };
  var obj = function (it) { if (it === null || (typeof it != 'object' && typeof it != 'function')) throw new TypeError('Iterator.prototype method called on incompatible receiver'); return it; };
  if (typeof g.Iterator == 'undefined') {
    var Iterator = function Iterator() { if (!(this instanceof Iterator) || Object.getPrototypeOf(this) === IP) throw new TypeError('Abstract class Iterator not directly constructable'); };
    Iterator.prototype = IP; Object.defineProperty(Iterator, 'prototype', { writable: false, enumerable: false, configurable: false });
    hide(g, 'Iterator', Iterator); hide(IP, 'constructor', Iterator);
    if (!IP[Symbol.iterator]) hide(IP, Symbol.iterator, function () { return this; });
    if (!IP[Symbol.toStringTag]) Object.defineProperty(IP, Symbol.toStringTag, { value: 'Iterator', writable: true, configurable: true });
    [AP, GP].forEach(function (p) { if (p) Object.setPrototypeOf(p, IP); });
    var q = Object.getPrototypeOf(async function* () {}.prototype), AI = {}; if (q) { hide(AI, Symbol.asyncIterator, function () { return this; }); Object.setPrototypeOf(q, AI); }
    // ayudante: gen(it) es un generador; al cerrarlo antes de tiempo cierra tambien el de origen
    var HP = Object.create(IP); Object.defineProperty(HP, Symbol.toStringTag, { value: 'Iterator Helper', configurable: true });
    hide(HP, 'next', function next() { return this.__g.next(); });
    hide(HP, 'return', function () { if (!this.__e) { this.__e = 1; var s = this.__s; var r = this.__g.return(); cierra(s); return r; } return { value: undefined, done: true }; });
    var ayuda = function (s, gen) { var h = Object.create(HP); hide(h, '__g', gen); hide(h, '__s', s); hide(h, '__e', 0); return h; };
    var paso = function (it, nx) { var r = nx.call(it); if (r === null || typeof r != 'object') throw new TypeError('Iterator result ' + r + ' is not an object'); return r; };
    var con = function (it, f) { try { return f(); } catch (e) { try { cierra(it); } catch (x) {} throw e; } };
    falta(IP, {
      map: function map(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next); return ayuda(it, (function* () { for (var i = 0, r; !(r = paso(it, nx)).done; i++) yield con(it, function () { return f(r.value, i); }); })()); },
      filter: function filter(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next); return ayuda(it, (function* () { for (var i = 0, r; !(r = paso(it, nx)).done; i++) if (con(it, function () { return f(r.value, i); })) yield r.value; })()); },
      take: function take(n) { var it = obj(this), nx; con(it, function () { n = num(n); }); nx = it.next; return ayuda(it, (function* () { for (var r; ;) { if (n-- <= 0) { cierra(it); return; } if ((r = paso(it, nx)).done) return; yield r.value; } })()); },
      drop: function drop(n) { var it = obj(this), nx; con(it, function () { n = num(n); }); nx = it.next; return ayuda(it, (function* () { for (var r; !(r = paso(it, nx)).done;) if (n > 0) n--; else yield r.value; })()); },
      flatMap: function flatMap(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next); return ayuda(it, (function* () { for (var i = 0, r; !(r = paso(it, nx)).done; i++) { var x = con(it, function () { var v = f(r.value, i); if (v === null || typeof v != 'object') throw new TypeError(v + ' is not an object'); return v; }); yield* (typeof x[Symbol.iterator] == 'function' ? x : g.Iterator.from(x)); } })()); },
      reduce: function reduce(f, a) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next), i = 0, r; if (arguments.length < 2) { r = paso(it, nx); if (r.done) throw new TypeError('Reduce of a done iterator with no initial value'); a = r.value; i = 1; } while (!(r = paso(it, nx)).done) { var v = r.value; a = con(it, function () { return f(a, v, i); }); i++; } return a; },
      toArray: function toArray() { var it = obj(this), nx = it.next, l = [], r; while (!(r = paso(it, nx)).done) l.push(r.value); return l; },
      forEach: function forEach(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next), i = 0, r; while (!(r = paso(it, nx)).done) { con(it, function () { f(r.value, i); }); i++; } },
      some: function some(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next), i = 0, r; while (!(r = paso(it, nx)).done) if (con(it, function () { return f(r.value, i++); })) { cierra(it); return true; } return false; },
      every: function every(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next), i = 0, r; while (!(r = paso(it, nx)).done) if (!con(it, function () { return f(r.value, i++); })) { cierra(it); return false; } return true; },
      find: function find(f) { var it = obj(this), nx = (con(it, function () { fun(f); }), it.next), i = 0, r; while (!(r = paso(it, nx)).done) if (con(it, function () { return f(r.value, i++); })) { cierra(it); return r.value; } }
    });
    var WP = Object.create(IP); hide(WP, 'next', function next() { return this.__n.call(this.__i); }); hide(WP, 'return', function () { var i = this.__i, r = i.return; return r === undefined || r === null ? { value: undefined, done: true } : r.call(i); });
    hide(Iterator, 'from', function from(o) { if (o === null || o === undefined || (typeof o != 'object' && typeof o != 'function' && typeof o != 'string')) throw new TypeError(o + ' is not an object'); var f = o[Symbol.iterator], it = f === undefined || f === null ? o : f.call(o); if (it instanceof Iterator) return it; var w = Object.create(WP); hide(w, '__i', it); hide(w, '__n', it.next); return w; });
    hide(Iterator, 'concat', function concat() { var a = Array.prototype.slice.call(arguments); return ayuda(null, (function* () { for (var i = 0; i < a.length; i++) yield* a[i]; })()); });
  }

  // ------------------------------------------------------------ promesas, texto, bytes
  if (g.Promise) falta(g.Promise, { try: function (f) { var C = this, a = Array.prototype.slice.call(arguments, 1); return new C(function (ok) { ok(f.apply(undefined, a)); }); } });
  falta(g.RegExp, { escape: function escape(s) { if (typeof s != 'string') throw new TypeError('Input argument must be a string'); var p = /^[0-9a-zA-Z]/.test(s) ? '\\x' + s.charCodeAt(0).toString(16).padStart(2, '0') : ''; if (p) s = s.slice(1); return p + s.replace(/[\\^$.*+?()[\]{}|\/]/g, '\\$&').replace(/[,\-=<>#&!%:;@~'`"\s]/g, function (c) { var n = c.charCodeAt(0); return n == 10 ? '\\n' : n == 13 ? '\\r' : n == 9 ? '\\t' : n < 256 ? '\\x' + n.toString(16).padStart(2, '0') : '\\u' + n.toString(16).padStart(4, '0'); }); } });
  var SP = String.prototype, RP = g.RegExp.prototype;
  // SOMA_1006: los algoritmos del estandar, para las expresiones a las que la pagina les ha cambiado exec (las corrientes van por las del motor)
  var EX = RP.exec, sig = function (s, i, u) { if (!u || i + 1 >= s.length) return i + 1; var c = s.charCodeAt(i), d = s.charCodeAt(i + 1); return i + (c >= 0xd800 && c < 0xdc00 && d >= 0xdc00 && d < 0xe000 ? 2 : 1); };
  var ex = function (r, s) { var e = r.exec; if (typeof e == 'function') { var x = e.call(r, s); if (x !== null && typeof x != 'object' && typeof x != 'function') throw new TypeError('exec must return an object or null'); return x; } return EX.call(r, s); };
  var uni = function (f) { return f.indexOf('u') >= 0 || f.indexOf('v') >= 0; }, lon = function (n) { n = Math.trunc(+n) || 0; return n < 0 ? 0 : Math.min(n, 9007199254740991); };
  var especie = function (o, D) { var C = o.constructor; if (C === undefined) return D; if (C === null || (typeof C != 'object' && typeof C != 'function')) throw new TypeError('constructor'); C = C[Symbol.species]; return C === undefined || C === null ? D : C; };
  var pon = function (m, s, p, c, gr, t) { return t.replace(/\$(?:([$&`'])|(\d\d?)|<([^>]*)>)/g, function (z, a, n, k) {
    if (a) return a == '$' ? '$' : a == '&' ? m : a == '`' ? s.slice(0, p) : s.slice(p + m.length);
    if (n) { var i = +n, r = ''; if (i > c.length || !i) { if (n.length == 1 || !(i = +n[0]) || i > c.length) return z; r = n[1]; } return (c[i - 1] === undefined ? '' : c[i - 1]) + r; }
    if (gr === undefined) return z; var v = gr[k]; return v === undefined ? '' : String(v); }); };
  if (g.__reGen) g.__reGen([null,
    function replace(s, v) {
      var r = this, f = typeof v == 'function', l = [], out = '', q = 0, x; s = String(s); if (!f) v = String(v); var fl = String(r.flags), G = fl.indexOf('g') >= 0, u = uni(fl); if (G) r.lastIndex = 0;
      while ((x = ex(r, s)) !== null) { l.push(x); if (!G) break; if (String(x[0]) === '') r.lastIndex = sig(s, lon(r.lastIndex), u); }
      l.forEach(function (x) { var m = String(x[0]), p = Math.max(Math.min(Math.trunc(+x.index) || 0, s.length), 0), c = [], n = lon(x.length), gr = x.groups, t; for (var i = 1; i < n; i++) c.push(x[i] === undefined ? undefined : String(x[i]));
        if (f) { var a = [m].concat(c, p, s); if (gr !== undefined) a.push(gr); t = String(v.apply(undefined, a)); } else t = pon(m, s, p, c, gr === undefined ? gr : Object(gr), v);
        if (p >= q) { out += s.slice(q, p) + t; q = p + m.length; } });
      return q >= s.length ? out : out + s.slice(q);
    },
    function match(s) { var r = this, fl, l = [], x; s = String(s); fl = String(r.flags); if (fl.indexOf('g') < 0) return ex(r, s); r.lastIndex = 0; while ((x = ex(r, s)) !== null) { var m = String(x[0]); l.push(m); if (m === '') r.lastIndex = sig(s, lon(r.lastIndex), uni(fl)); } return l.length ? l : null; },
    function matchAll(s) { var r = this, C, fl, m; s = String(s); C = especie(r, g.RegExp); fl = String(r.flags); m = new C(r, fl); m.lastIndex = lon(r.lastIndex); return (function* () { for (var x; (x = ex(m, s)) !== null;) { if (fl.indexOf('g') < 0) { yield x; return; } if (String(x[0]) === '') m.lastIndex = sig(s, lon(m.lastIndex), uni(fl)); yield x; } })(); },
    function search(s) { var r = this, a, x, c; s = String(s); a = r.lastIndex; if (!Object.is(a, 0)) r.lastIndex = 0; x = ex(r, s); c = r.lastIndex; if (!Object.is(c, a)) r.lastIndex = a; return x === null ? -1 : x.index; },
    function split(s, n) {
      var r = this, C, fl, y, l = [], p = 0, q, x, e, i; s = String(s); C = especie(r, g.RegExp); fl = String(r.flags); y = new C(r, fl.indexOf('y') >= 0 ? fl : fl + 'y'); n = n === undefined ? 4294967295 : n >>> 0; if (!n) return l;
      if (!s.length) { if (ex(y, s) === null) l.push(s); return l; }
      for (q = 0; q < s.length;) { y.lastIndex = q; x = ex(y, s); if (x === null || (e = Math.min(lon(y.lastIndex), s.length)) === p) { q = sig(s, q, uni(fl)); continue; } l.push(s.slice(p, q)); if (l.length == n) return l; p = e; for (i = 1; i < lon(x.length); i++) { l.push(x[i]); if (l.length == n) return l; } q = p; }
      l.push(s.slice(p)); return l;
    }]);
  delete g.__reGen;
  var esc = function (s) { return String(s).replace(/"/g, '&quot;'); };
  [['anchor', 'a', 'name'], ['big', 'big'], ['blink', 'blink'], ['bold', 'b'], ['fixed', 'tt'], ['fontcolor', 'font', 'color'], ['fontsize', 'font', 'size'], ['italics', 'i'], ['link', 'a', 'href'], ['small', 'small'], ['strike', 'strike'], ['sub', 'sub'], ['sup', 'sup']].forEach(function (d) {
    if (!SP[d[0]]) hide(SP, d[0], d[2] ? function (v) { return '<' + d[1] + ' ' + d[2] + '="' + esc(v) + '">' + this + '</' + d[1] + '>'; } : function () { return '<' + d[1] + '>' + this + '</' + d[1] + '>'; });
  });
  if (g.Uint8Array) {
    var U = g.Uint8Array, HX = '0123456789abcdef', opc = function (o) { if (o !== undefined && (o === null || (typeof o != 'object' && typeof o != 'function'))) throw new TypeError('options is not an object'); return o; };
    var aBin = function (b) { var s = ''; for (var i = 0; i < b.length; i += 8192) s += String.fromCharCode.apply(null, b.subarray(i, i + 8192)); return s; };
    falta(U.prototype, {
      toHex: function toHex() { var l = []; for (var i = 0; i < this.length; i++) l.push(HX[this[i] >> 4] + HX[this[i] & 15]); return l.join(''); },
      toBase64: function toBase64() { var o = opc(arguments[0]);
      var s = g.btoa(aBin(this)); if (o && o.alphabet == 'base64url') s = s.replace(/\+/g, '-').replace(/\//g, '_'); if (o && o.omitPadding) s = s.replace(/=+$/, ''); return s; },
      setFromHex: function setFromHex(s) { var b = U.fromHex(s); this.set(b.subarray(0, this.length)); return { read: Math.min(b.length, this.length) * 2, written: Math.min(b.length, this.length) }; },
      setFromBase64: function setFromBase64(s) { var o = opc(arguments[1]), b, n, k, mal; if (typeof s != 'string') throw new TypeError('Input must be a string');
        try { b = U.fromBase64(s, o); } catch (e) { mal = e; b = new U(0); for (k = 4; k < s.length && s.slice(0, k).indexOf('=') < 0; k += 4) try { b = U.fromBase64(s.slice(0, k), o); } catch (x) { break; } }   // lo que valga antes del fallo, se queda
        n = Math.min(b.length, this.length); this.set(b.subarray(0, n)); if (mal) throw mal; return { read: s.length, written: n }; }
    });
    falta(U, {
      fromHex: function fromHex(s) { if (typeof s != 'string') throw new TypeError('Input must be a string'); if (s.length % 2 || /[^0-9a-f]/i.test(s)) throw new SyntaxError('Invalid hex string'); var b = new U(s.length / 2); for (var i = 0; i < b.length; i++) b[i] = parseInt(s.substr(i * 2, 2), 16); return b; },
      fromBase64: function fromBase64(s) { var o = opc(arguments[1]); if (typeof s != 'string') throw new TypeError('Input must be a string'); if (o && o.alphabet == 'base64url') { if (/[+\/]/.test(s)) throw new SyntaxError('Invalid character'); s = s.replace(/-/g, '+').replace(/_/g, '/'); } var t; try { t = g.atob(s); } catch (e) { throw new SyntaxError('Invalid base64 string'); } var b = new U(t.length); for (var i = 0; i < b.length; i++) b[i] = t.charCodeAt(i); return b; }
    });
  }
})(typeof globalThis == 'object' ? globalThis : this);
