// SOMA_977_CRIPTO: crypto.subtle entero: resumenes, HMAC, AES, PBKDF2, HKDF, ECDSA, ECDH, Ed25519, X25519 y RSA, con claves en raw, jwk, spki y pkcs8. Las
// cuentas las hace web_js_cripto.c (__cri); aqui van los formatos, los rellenos de RSA, los permisos de cada clave y los errores de los navegadores.
(function (g) {
  'use strict';
  var C = g.__cri, U = undefined; if (!C || typeof Uint8Array == 'undefined') return;
  var err = function (n, m) { return new g.DOMException(m || 'The operation failed for an operation-specific reason', n); };
  var acc = function (o, k, f) { Object.defineProperty(o, k, { get: f, configurable: true, enumerable: true }); }, met = function (o, m) { for (var k in m) Object.defineProperty(o, k, { value: m[k], writable: true, configurable: true, enumerable: true }); };
  var bytes = function (d) { if (d instanceof ArrayBuffer || (g.SharedArrayBuffer && d instanceof g.SharedArrayBuffer)) return new Uint8Array(d); if (ArrayBuffer.isView(d)) return new Uint8Array(d.buffer, d.byteOffset, d.byteLength); throw new TypeError("The provided value is not of type '(ArrayBuffer or ArrayBufferView)'."); };
  var junta = function () { var n = 0, i, a = arguments; for (i = 0; i < a.length; i++) n += a[i].length; var r = new Uint8Array(n); n = 0; for (i = 0; i < a.length; i++) { r.set(a[i], n); n += a[i].length; } return r; };
  var ab = function (u) { if (!u) throw err('OperationError'); return u.byteLength == u.buffer.byteLength ? u.buffer : u.slice().buffer; };
  var H = { 'SHA-1': 0, 'SHA-256': 1, 'SHA-384': 2, 'SHA-512': 3 }, HL = [20, 32, 48, 64], CU = ['P-256', 'P-384', 'P-521'], CB = [32, 48, 66];
  var NOMBRES = ['SHA-1', 'SHA-256', 'SHA-384', 'SHA-512', 'HMAC', 'AES-CBC', 'AES-CTR', 'AES-GCM', 'AES-KW', 'PBKDF2', 'HKDF', 'ECDSA', 'ECDH', 'Ed25519', 'X25519', 'RSASSA-PKCS1-v1_5', 'RSA-PSS', 'RSA-OAEP'];
  var alg = function (a) { if (typeof a == 'string') a = { name: a }; if (!a || typeof a != 'object') throw new TypeError('Algorithm: Not an object'); if (a.name === U) throw new TypeError("Algorithm: name: Missing or not a string"); var n = String(a.name).toUpperCase(), k; for (var i = 0; i < NOMBRES.length; i++) if (NOMBRES[i].toUpperCase() == n) k = NOMBRES[i]; if (!k) throw err('NotSupportedError', 'Algorithm: Unrecognized name'); return { n: k, o: a }; };
  var hash = function (h) { if (h === U) throw new TypeError('hash: Missing or not an AlgorithmIdentifier'); var a = alg(h); if (!(a.n in H)) throw err('NotSupportedError', 'Algorithm: Unrecognized hash'); return a.n; };
  var b64 = function (u) { var s = ''; for (var i = 0; i < u.length; i++) s += String.fromCharCode(u[i]); return btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, ''); };
  var de64 = function (t, k) { if (typeof t != 'string' || /[^\w-]/.test(t)) throw err('DataError', 'The JWK member "' + k + '" could not be base64url decoded or contained padding'); var s = atob(t.replace(/-/g, '+').replace(/_/g, '/')), r = new Uint8Array(s.length); for (var i = 0; i < s.length; i++) r[i] = s.charCodeAt(i); return r; };
  var sin0 = function (u) { var i = 0; while (i < u.length - 1 && !u[i]) i++; return u.subarray(i); }, hasta = function (u, n) { u = sin0(u); if (u.length > n) throw err('DataError'); return junta(new Uint8Array(n - u.length), u); };

  // ------------------------------------------------------------ claves
  function CryptoKey() { throw new TypeError('Illegal constructor'); }
  var K = new WeakMap(), kk = function (c) { var k = K.get(c); if (!k) throw new TypeError("parameter is not of type 'CryptoKey'."); return k; };
  ['type', 'extractable', 'algorithm', 'usages'].forEach(function (p) { acc(CryptoKey.prototype, p, function () { return kk(this)[p]; }); });
  Object.defineProperty(CryptoKey.prototype, Symbol.toStringTag, { value: 'CryptoKey', configurable: true }); Object.defineProperty(g, 'CryptoKey', { value: CryptoKey, writable: true, configurable: true });
  var USOS = ['encrypt', 'decrypt', 'sign', 'verify', 'deriveKey', 'deriveBits', 'wrapKey', 'unwrapKey'];
  var clave = function (t, ex, a, us, d, vale) { us = Array.prototype.slice.call(us || []); us.forEach(function (u) { if (USOS.indexOf(u) < 0) throw new TypeError("The provided value '" + u + "' is not a valid enum value of type KeyUsage."); if (vale.indexOf(u) < 0) throw err('SyntaxError', 'Cannot create a key using the specified key usages.'); }); var c = Object.create(CryptoKey.prototype); K.set(c, { type: t, extractable: !!ex, algorithm: a, usages: USOS.filter(function (u) { return us.indexOf(u) >= 0; }), d: d }); return c; };
  var hay = function (c, t, us) { if (!us || !us.length) throw err('SyntaxError', 'Usages cannot be empty when creating a key.'); return c; };
  var usa = function (a, c, u, tipo) { var k = kk(c); if (k.algorithm.name != a.n) throw err('InvalidAccessError', 'key.algorithm does not match that of operation'); if (u && k.usages.indexOf(u) < 0) throw err('InvalidAccessError', 'key.usages does not permit this operation'); if (tipo && k.type != tipo) throw err('InvalidAccessError', 'The key is not of the expected type'); return k; };
  // structuredClone y postMessage las aceptan; la pagina no ve lo de dentro
  if (g.__criPon) g.__criPon(function (de, v) { if (!de) return K.get(v); var c = Object.create(CryptoKey.prototype); K.set(c, v); return c; });

  // ------------------------------------------------------------ DER
  var tl = function (t, c) { var n = c.length, l = n < 128 ? [n] : n < 256 ? [129, n] : [130, n >> 8, n & 255]; return junta(new Uint8Array([t].concat(l)), c); };
  var sec = function () { return tl(48, junta.apply(null, arguments)); }, ent = function (u) { u = sin0(u); return tl(2, u[0] & 128 ? junta(new Uint8Array(1), u) : u); }, oid = function (h) { return tl(6, hex(h)); }, bits = function (u) { return tl(3, junta(new Uint8Array(1), u)); };
  var hex = function (h) { var r = new Uint8Array(h.length / 2); for (var i = 0; i < r.length; i++) r[i] = parseInt(h.substr(i * 2, 2), 16); return r; }, ahex = function (u) { var s = ''; for (var i = 0; i < u.length; i++) s += (u[i] < 16 ? '0' : '') + u[i].toString(16); return s; };
  var lee = function (u, t) { if (!u || u.length < 2 || (t && u[0] != t)) throw err('DataError'); var n = u[1], i = 2; if (n & 128) { var k = n & 127; n = 0; while (k--) n = n * 256 + u[i++]; } if (i + n > u.length) throw err('DataError'); return { t: u[0], v: u.subarray(i, i + n), r: u.subarray(i + n) }; };
  var lista = function (u) { var l = []; while (u.length) { var x = lee(u); l.push(x); u = x.r; } return l; };
  var O = { rsa: '2a864886f70d010101', ec: '2a8648ce3d0201', ed: '2b6570', x: '2b656e' }, OC = ['2a8648ce3d030107', '2b81040022', '2b81040023'], NUL = new Uint8Array([5, 0]), CERO = new Uint8Array(1), UNO = new Uint8Array([1]);
  var idAlg = function (a, d) { return a.n == 'ECDSA' || a.n == 'ECDH' ? sec(oid(O.ec), oid(OC[d.c])) : a.n == 'Ed25519' ? sec(oid(O.ed)) : a.n == 'X25519' ? sec(oid(O.x)) : sec(oid(O.rsa), NUL); };
  var punto = function (d) { return junta(new Uint8Array([4]), d.xy); }, esEC = function (n) { return n == 'ECDSA' || n == 'ECDH'; }, esOKP = function (n) { return n == 'Ed25519' || n == 'X25519'; }, esRSA = function (n) { return n.slice(0, 3) == 'RSA'; };
  var curva = function (o) { var c = CU.indexOf(o.namedCurve); if (c < 0) throw err('NotSupportedError', 'EcKeyGenParams: Unrecognized namedCurve'); return c; };
  var dePunto = function (c, u) { var n = CB[c]; if (u.length != 1 + 2 * n || u[0] != 4) throw err('DataError'); var xy = u.slice(1); if (!C(10, c, xy)) throw err('DataError'); return xy; };
  var deSpki = function (a, u, c) {
    var s = lista(lee(u, 48).v), i = lista(s[0].v), o = ahex(i[0].v), k = s[1].v.subarray(1);
    if (esEC(a.n)) { if (o != O.ec || ahex(i[1].v) != OC[c]) throw err('DataError'); return { c: c, xy: dePunto(c, k) }; }
    if (esOKP(a.n)) { if (o != (a.n == 'Ed25519' ? O.ed : O.x) || k.length != 32) throw err('DataError'); return { x: k.slice() }; }
    if (o != O.rsa) throw err('DataError'); var q = lista(lee(k, 48).v); return { n: sin0(q[0].v).slice(), e: sin0(q[1].v).slice() };
  };
  var RP = ['n', 'e', 'd', 'p', 'q', 'dp', 'dq', 'qi'];
  var dePkcs8 = function (a, u, c) {
    var s = lista(lee(u, 48).v), i = lista(s[1].v), o = ahex(i[0].v), k = s[2].v, d, q;
    if (esEC(a.n)) { if (o != O.ec || (i[1] && ahex(i[1].v) != OC[c])) throw err('DataError'); q = lista(lee(k, 48).v); d = hasta(q[1].v, CB[c]); var xy = C(6, c, d); if (!xy) throw err('DataError'); return { c: c, d: d, xy: xy }; }
    if (esOKP(a.n)) { if (o != (a.n == 'Ed25519' ? O.ed : O.x)) throw err('DataError'); d = lee(k, 4).v.slice(); if (d.length != 32) throw err('DataError'); return { d: d, x: pubOKP(a.n, d) }; }
    if (o != O.rsa) throw err('DataError'); q = lista(lee(k, 48).v); var r = {}; RP.forEach(function (p, j) { r[p] = sin0(q[j + 1].v).slice(); }); return r;
  };
  var pubOKP = function (n, d) { return n == 'Ed25519' ? C(14, 0, d) : C(13, 0, d, new Uint8Array(32).fill(9, 0, 1)); };
  var expo = function (e) { var v = 0; e = sin0(e); for (var i = 0; i < e.length; i++) v = v * 256 + e[i]; return v; };

  // ------------------------------------------------------------ lo que admite cada algoritmo
  var VS = { 'HMAC': ['sign', 'verify'], 'AES-CBC': ['encrypt', 'decrypt', 'wrapKey', 'unwrapKey'], 'AES-CTR': ['encrypt', 'decrypt', 'wrapKey', 'unwrapKey'], 'AES-GCM': ['encrypt', 'decrypt', 'wrapKey', 'unwrapKey'], 'AES-KW': ['wrapKey', 'unwrapKey'], 'PBKDF2': ['deriveKey', 'deriveBits'], 'HKDF': ['deriveKey', 'deriveBits'] };
  var VP = function (n, priv) { return n == 'ECDH' || n == 'X25519' ? priv ? ['deriveKey', 'deriveBits'] : [] : n == 'RSA-OAEP' ? priv ? ['decrypt', 'unwrapKey'] : ['encrypt', 'wrapKey'] : priv ? ['sign'] : ['verify']; };
  var algClave = function (a, d) { return esEC(a.n) ? { name: a.n, namedCurve: CU[d.c] } : esOKP(a.n) ? { name: a.n } : { name: a.n, modulusLength: sin0(d.n).length * 8, publicExponent: sin0(d.e).slice(), hash: { name: hash(a.o.hash) } }; };
  var deJwk = function (a, j, ex, us) {
    if (!j || typeof j != 'object' || ArrayBuffer.isView(j)) throw new TypeError('Key data must be an object for JWK import'); var n = a.n, d; if (typeof j.kty != 'string') throw err('DataError', 'The required JWK member "kty" was missing');
    if (ex && j.ext === false) throw err('DataError', 'The "ext" member of the JWK dictionary is inconsistent with what the Web Crypto call indicates'); if (j.key_ops && us.some(function (u) { return j.key_ops.indexOf(u) < 0; })) throw err('DataError', 'The JWK "key_ops" member was inconsistent with that specified by the Web Crypto call.');
    var pide = function (t) { if (j.kty != t) throw err('DataError', 'The JWK "kty" member was not "' + t + '"'); }, priv = j.d !== U;
    if (VS[n]) { pide('oct'); return { s: de64(j.k, 'k') }; }
    if (esEC(n)) { pide('EC'); var c = curva(a.o); if (j.crv != CU[c]) throw err('DataError'); d = { c: c, xy: junta(hasta(de64(j.x, 'x'), CB[c]), hasta(de64(j.y, 'y'), CB[c])) }; if (!C(10, c, d.xy)) throw err('DataError'); if (priv) { d.d = hasta(de64(j.d, 'd'), CB[c]); var p = C(6, c, d.d); if (!p || ahex(p) != ahex(d.xy)) throw err('DataError'); } return { d: d, priv: priv }; }
    if (esOKP(n)) { pide('OKP'); if (j.crv != n) throw err('DataError'); d = { x: de64(j.x, 'x') }; if (d.x.length != 32) throw err('DataError'); if (priv) { d.d = de64(j.d, 'd'); if (d.d.length != 32) throw err('DataError'); } return { d: d, priv: priv }; }
    pide('RSA'); d = { n: de64(j.n, 'n'), e: de64(j.e, 'e') }; if (priv) ['d', 'p', 'q', 'dp', 'dq', 'qi'].forEach(function (p) { if (j[p] === U) throw err('NotSupportedError', 'JWK sin ' + p); d[p] = de64(j[p], p); }); return { d: d, priv: priv };
  };
  var secreta = function (a, s, ex, us) {
    var n = a.n, al = { name: n };
    if (n == 'HMAC') { al.hash = { name: hash(a.o.hash) }; al.length = a.o.length !== U ? +a.o.length : s.length * 8; if (!s.length) throw err('DataError', 'HMAC key data must not be empty'); }
    else if (n == 'PBKDF2' || n == 'HKDF') { if (ex) throw err('SyntaxError', 'KDF keys must set extractable=false'); }
    else { if (s.length != 16 && s.length != 24 && s.length != 32) throw err('DataError', 'AES key data must be 128 or 256 bits'); al.length = s.length * 8; }
    return clave('secret', ex, al, hay(us, 0, us), { s: s.slice() }, VS[n]);
  };
  var importa = function (f, dt, a, ex, us) {
    a = alg(a); us = Array.prototype.slice.call(us || []); var n = a.n, d, r;
    if (f == 'jwk') { r = deJwk(a, dt, ex, us); if (r.s) return secreta(a, r.s, ex, us); if (r.priv) hay(0, 0, us); return clave(r.priv ? 'private' : 'public', ex, algClave(a, r.d), us, r.d, VP(n, r.priv)); }
    dt = bytes(dt);
    if (VS[n]) { if (f != 'raw' && f != 'raw-secret') throw err('NotSupportedError', 'Unsupported import key format for algorithm'); return secreta(a, dt, ex, us); }
    if (f == 'raw' || f == 'raw-public') { if (esEC(n)) { var c = curva(a.o); d = { c: c, xy: dePunto(c, dt) }; } else if (esOKP(n)) { if (dt.length != 32) throw err('DataError'); d = { x: dt.slice() }; } else throw err('NotSupportedError'); return clave('public', ex, algClave(a, d), us, d, VP(n, false)); }
    var cc = esEC(n) ? curva(a.o) : 0;
    if (f == 'spki') { d = deSpki(a, dt, cc); return clave('public', ex, algClave(a, d), us, d, VP(n, false)); }
    if (f == 'pkcs8') { d = dePkcs8(a, dt, cc); hay(0, 0, us); return clave('private', ex, algClave(a, d), us, d, VP(n, true)); }
    throw new TypeError("The provided value '" + f + "' is not a valid enum value of type KeyFormat.");
  };
  var JA = { 'HMAC': ['HS1', 'HS256', 'HS384', 'HS512'], 'RSASSA-PKCS1-v1_5': ['RS1', 'RS256', 'RS384', 'RS512'], 'RSA-PSS': ['PS1', 'PS256', 'PS384', 'PS512'], 'RSA-OAEP': ['RSA-OAEP', 'RSA-OAEP-256', 'RSA-OAEP-384', 'RSA-OAEP-512'] };
  var exporta = function (f, c) {
    var k = kk(c), n = k.algorithm.name, d = k.d, a = { n: n }; if (!k.extractable) throw err('InvalidAccessError', 'key is not extractable'); if (n == 'PBKDF2' || n == 'HKDF') throw err('NotSupportedError');
    if (f == 'jwk') {
      var j = { key_ops: k.usages.slice(), ext: true };
      if (d.s) { j.kty = 'oct'; j.k = b64(d.s); j.alg = n == 'HMAC' ? JA.HMAC[H[k.algorithm.hash.name]] : 'A' + d.s.length * 8 + n.slice(4); }
      else if (esEC(n)) { j.kty = 'EC'; j.crv = CU[d.c]; j.x = b64(d.xy.subarray(0, CB[d.c])); j.y = b64(d.xy.subarray(CB[d.c])); if (k.type == 'private') j.d = b64(d.d); }
      else if (esOKP(n)) { j.kty = 'OKP'; j.crv = n; j.x = b64(d.x); if (k.type == 'private') j.d = b64(d.d); }
      else { j.kty = 'RSA'; j.alg = JA[n][H[k.algorithm.hash.name]]; (k.type == 'private' ? RP : ['n', 'e']).forEach(function (p) { j[p] = b64(sin0(d[p])); }); }
      return j;
    }
    if (f == 'raw' || f == 'raw-secret' || f == 'raw-public') { if (d.s) return ab(d.s.slice()); if (k.type != 'public') throw err('InvalidAccessError'); if (esEC(n)) return ab(punto(d)); if (esOKP(n)) return ab(d.x.slice()); throw err('NotSupportedError'); }
    if (d.s) throw err('NotSupportedError');
    if (f == 'spki') { if (k.type != 'public') throw err('InvalidAccessError'); return ab(sec(idAlg(a, d), bits(esEC(n) ? punto(d) : esOKP(n) ? d.x : sec(ent(d.n), ent(d.e))))); }
    if (f == 'pkcs8') { if (k.type != 'private') throw err('InvalidAccessError'); return ab(sec(ent(CERO), idAlg(a, d), tl(4, esEC(n) ? sec(ent(UNO), tl(4, d.d), tl(161, bits(punto(d)))) : esOKP(n) ? tl(4, d.d) : sec.apply(null, [ent(CERO)].concat(RP.map(function (p) { return ent(d[p]); })))))); }
    throw new TypeError("The provided value '" + f + "' is not a valid enum value of type KeyFormat.");
  };
  var genera = function (a, ex, us) {
    a = alg(a); us = Array.prototype.slice.call(us || []); var n = a.n, d, l;
    if (n == 'HMAC') { l = a.o.length === U ? [512, 512, 1024, 1024][H[hash(a.o.hash)]] : +a.o.length; if (!(l > 0)) throw err('OperationError'); return secreta({ n: n, o: { hash: a.o.hash, length: l } }, C(4, Math.ceil(l / 8)), ex, us); }
    if (VS[n]) { if (n == 'PBKDF2' || n == 'HKDF') throw err('NotSupportedError'); l = +a.o.length; if (l != 128 && l != 192 && l != 256) throw err('OperationError', 'AES key length must be 128 or 256 bits'); return secreta(a, C(4, l / 8), ex, us); }
    if (esEC(n)) { var c = curva(a.o); d = { c: c, d: C(5, c) }; d.xy = C(6, c, d.d); } else if (esOKP(n)) { d = { d: C(4, 32) }; d.x = pubOKP(n, d.d); }
    else if (esRSA(n)) { hash(a.o.hash); l = +a.o.modulusLength; var e = bytes(a.o.publicExponent), r = C(12, l, expo(e)); if (!r) throw err('OperationError'); var b = l / 8, m = b / 2, i = 2 * b; d = { n: r.slice(0, b), e: sin0(e).slice(), d: r.slice(b, i) }; ['p', 'q', 'dp', 'dq', 'qi'].forEach(function (p) { d[p] = r.slice(i, i += m); }); }
    else throw err('NotSupportedError');
    var pr = VP(n, true), pu = VP(n, false), al = algClave(a, d); us.forEach(function (u) { if (pr.indexOf(u) < 0 && pu.indexOf(u) < 0) throw err('SyntaxError', 'Cannot create a key using the specified key usages.'); }); var upr = us.filter(function (u) { return pr.indexOf(u) >= 0; }); hay(0, 0, upr);
    return { publicKey: clave('public', true, al, us.filter(function (u) { return pu.indexOf(u) >= 0; }), d, pu), privateKey: clave('private', ex, al, upr, d, pr) };
  };

  // ------------------------------------------------------------ cifrar y descifrar
  var iv = function (o, n, k) { if (o[k] === U) throw new TypeError(k + ': Missing required property'); var v = bytes(o[k]); if (n && v.length != n) throw err('OperationError', k + ' must have length ' + n + ' bytes'); return v; };
  var mgf = function (h, s, n) { var r = new Uint8Array(n), i = 0; for (var c = 0; i < n; c++) { var t = C(0, h, junta(s, new Uint8Array([c >>> 24, c >> 16 & 255, c >> 8 & 255, c & 255]))); r.set(t.subarray(0, Math.min(t.length, n - i)), i); i += t.length; } return r; };
  var xor = function (a, b) { for (var i = 0; i < a.length; i++) a[i] ^= b[i]; return a; }, igual = function (a, b) { if (a.length != b.length) return false; var m = 0; for (var i = 0; i < a.length; i++) m |= a[i] ^ b[i]; return !m; };
  var cifra = function (a, k, dt, des) {
    var n = a.n, o = a.o, d = k.d, r, l;
    if (n == 'AES-CBC') { var v = iv(o, 16, 'iv'); if (!des) { l = 16 - dt.length % 16; return C(3, 0, d.s, v, junta(dt, new Uint8Array(l).fill(l))); } if (!dt.length || dt.length % 16) throw err('OperationError'); r = C(3, 1, d.s, v, dt); l = r[r.length - 1]; if (l < 1 || l > 16) throw err('OperationError'); for (var i = r.length - l; i < r.length; i++) if (r[i] != l) throw err('OperationError'); return r.slice(0, r.length - l); }
    if (n == 'AES-CTR') { l = +o.length; if (!(l > 0 && l <= 128)) throw err('OperationError', 'length must be between 1 and 128'); return C(3, 2, d.s, iv(o, 16, 'counter'), dt, U, l); }
    if (n == 'AES-GCM') { l = o.tagLength === U ? 128 : +o.tagLength; if ([32, 64, 96, 104, 112, 120, 128].indexOf(l) < 0) throw err('OperationError', 'The tag length is invalid'); r = C(3, des ? 4 : 3, d.s, iv(o, 0, 'iv'), dt, o.additionalData === U ? new Uint8Array(0) : bytes(o.additionalData), l / 8); if (!r) throw err('OperationError'); return r; }
    if (n == 'RSA-OAEP') {
      var h = H[k.algorithm.hash.name], hl = HL[h], m = sin0(d.n).length, L = C(0, h, o.label === U ? new Uint8Array(0) : bytes(o.label));
      if (!des) { if (dt.length > m - 2 * hl - 2) throw err('OperationError'); var db = junta(L, new Uint8Array(m - dt.length - 2 * hl - 2), UNO, dt), s = C(4, hl); xor(db, mgf(h, s, db.length)); xor(s, mgf(h, db, hl)); return C(11, 0, junta(CERO, s, db), d.e, d.n); }
      if (dt.length != m) throw err('OperationError'); r = C(11, 0, dt, d.d, d.n); if (!r) throw err('OperationError'); s = r.slice(1, 1 + hl); db = r.slice(1 + hl); xor(s, mgf(h, db, hl)); xor(db, mgf(h, s, db.length)); var mal = r[0], z = hl; if (!igual(db.subarray(0, hl), L)) mal = 1; while (z < db.length && !db[z]) z++; if (mal || db[z] != 1) throw err('OperationError'); return db.slice(z + 1);
    }
    throw err('NotSupportedError');
  };
  // ------------------------------------------------------------ firmar
  var DI = ['3021300906052b0e03021a05000414', '3031300d060960864801650304020105000420', '3041300d060960864801650304020205000430', '3051300d060960864801650304020305000440'];
  var pkcs1 = function (h, dt, m) { var t = junta(hex(DI[h]), C(0, h, dt)); if (m < t.length + 11) throw err('OperationError'); return junta(CERO, UNO, new Uint8Array(m - t.length - 3).fill(255), CERO, t); };
  var firma = function (a, k, dt) {
    var d = k.d, n = a.n, h;
    if (n == 'HMAC') return C(1, H[k.algorithm.hash.name], d.s, dt); if (n == 'ECDSA') return C(8, d.c, d.d, C(0, H[hash(a.o.hash)], dt)); if (n == 'Ed25519') return C(15, 0, d.d, dt); h = H[k.algorithm.hash.name]; var m = sin0(d.n).length;
    if (n == 'RSASSA-PKCS1-v1_5') return C(11, 0, pkcs1(h, dt, m), d.d, d.n);
    if (n == 'RSA-PSS') { var sl = +a.o.saltLength, hl = HL[h], s = C(4, sl), em = m - ((d.n[0] & 128 ? 0 : 0)), H1 = C(0, h, junta(new Uint8Array(8), C(0, h, dt), s)); if (em < hl + sl + 2) throw err('OperationError'); var db = junta(new Uint8Array(em - sl - hl - 2), UNO, s); xor(db, mgf(h, H1, db.length)); db[0] &= 127; return C(11, 0, junta(db, H1, new Uint8Array([188])), d.d, d.n); }
    throw err('NotSupportedError');
  };
  var mira = function (a, k, f, dt) {
    var d = k.d, n = a.n, h;
    if (n == 'HMAC') return igual(C(1, H[k.algorithm.hash.name], d.s, dt), f); if (n == 'ECDSA') return C(9, d.c, d.xy, C(0, H[hash(a.o.hash)], dt), f); if (n == 'Ed25519') return C(16, 0, d.x, dt, f); h = H[k.algorithm.hash.name]; var m = sin0(d.n).length; if (f.length != m) return false; var r = C(11, 0, f, d.e, d.n); if (!r) return false;
    if (n == 'RSASSA-PKCS1-v1_5') return igual(r, pkcs1(h, dt, m));
    if (n == 'RSA-PSS') { var sl = +a.o.saltLength, hl = HL[h]; if (r[m - 1] != 188 || m < hl + sl + 2 || r[0] & 128) return false; var db = r.slice(0, m - hl - 1), H1 = r.slice(m - hl - 1, m - 1); xor(db, mgf(h, H1, db.length)); db[0] &= 127; var z = m - hl - sl - 2; for (var i = 0; i < z; i++) if (db[i]) return false; if (db[z] != 1) return false; return igual(C(0, h, junta(new Uint8Array(8), C(0, h, dt), db.subarray(z + 1))), H1); }
    throw err('NotSupportedError');
  };
  // ------------------------------------------------------------ derivar
  var deriva = function (a, k, l) {
    var n = a.n, o = a.o, r;
    if (n == 'ECDH' || n == 'X25519') { var p = kk(o.public); if (p.type != 'public' || p.algorithm.name != n || (n == 'ECDH' && p.d.c != k.d.c)) throw err('InvalidAccessError', 'The public parameter for the key derivation is not a valid key'); r = n == 'ECDH' ? C(7, k.d.c, k.d.d, p.d.xy) : C(13, 0, k.d.d, p.d.x); if (!r || (n == 'X25519' && r.every(function (x) { return !x; }))) throw err('OperationError'); if (l === null || l === U) return r; if (l > r.length * 8) throw err('OperationError', 'The length provided is too large'); var b = r.slice(0, Math.ceil(l / 8)); if (l % 8) b[b.length - 1] &= 255 << (8 - l % 8); return b; }
    if (l === null || l === U || l % 8) throw err('OperationError', 'The length provided for ' + n + ' is invalid'); var h = H[hash(o.hash)], s = bytes(o.salt);
    if (n == 'PBKDF2') { var it = +o.iterations; if (!it) throw err('OperationError', 'PBKDF2 requires iterations > 0'); return l ? C(2, h, k.d.s, s, it, l / 8) : new Uint8Array(0); }
    if (n == 'HKDF') { var L = l / 8, inf = bytes(o.info), t = new Uint8Array(0), out = new Uint8Array(L), q = 0; if (L > 255 * HL[h]) throw err('OperationError', 'The length provided for HKDF is too large'); var pr = C(1, h, s.length ? s : new Uint8Array(HL[h]), k.d.s); for (var c = 1; q < L; c++) { t = C(1, h, pr, junta(t, inf, new Uint8Array([c]))); out.set(t.subarray(0, Math.min(t.length, L - q)), q); q += t.length; } return out; }
    throw err('NotSupportedError');
  };
  var largoDe = function (a) { if (a.n == 'HMAC') return a.o.length !== U ? +a.o.length : [512, 512, 1024, 1024][H[hash(a.o.hash)]]; if (a.n == 'PBKDF2' || a.n == 'HKDF') return null; var l = +a.o.length; if (l != 128 && l != 192 && l != 256) throw err('OperationError'); return l; };

  function SubtleCrypto() { throw new TypeError('Illegal constructor'); }
  var P = {
    digest: function digest(a, d) { a = alg(a); if (!(a.n in H)) throw err('NotSupportedError', 'Algorithm: Unrecognized name'); return ab(C(0, H[a.n], bytes(d))); },
    encrypt: function encrypt(a, k, d) { a = alg(a); var q = usa(a, k, 'encrypt'); return ab(cifra(a, q, bytes(d), false)); }, decrypt: function decrypt(a, k, d) { a = alg(a); var q = usa(a, k, 'decrypt'); return ab(cifra(a, q, bytes(d), true)); },
    sign: function sign(a, k, d) { a = alg(a); return ab(firma(a, usa(a, k, 'sign'), bytes(d))); }, verify: function verify(a, k, f, d) { a = alg(a); return !!mira(a, usa(a, k, 'verify'), bytes(f), bytes(d)); },
    generateKey: function generateKey(a, e, u) { return genera(a, e, u); }, importKey: function importKey(f, d, a, e, u) { return importa(String(f), d, a, e, u); }, exportKey: function exportKey(f, k) { return exporta(String(f), k); },
    deriveBits: function deriveBits(a, k, l) { a = alg(a); return ab(deriva(a, usa(a, k, 'deriveBits', a.n == 'ECDH' || a.n == 'X25519' ? 'private' : U), l)); },
    deriveKey: function deriveKey(a, k, t, e, u) { a = alg(a); t = alg(t); var r = deriva(a, usa(a, k, 'deriveKey', a.n == 'ECDH' || a.n == 'X25519' ? 'private' : U), largoDe(t)); return secreta(t, r, e, Array.prototype.slice.call(u || [])); },
    wrapKey: function wrapKey(f, k, w, a) { a = alg(a); var q = usa(a, w, 'wrapKey'), d = exporta(String(f), k); d = f == 'jwk' ? new TextEncoder().encode(JSON.stringify(d)) : bytes(d); if (a.n == 'AES-KW') { if (d.length % 8) throw err('OperationError'); return ab(C(3, 5, q.d.s, U, d)); } return ab(cifra(a, q, d, false)); },
    unwrapKey: function unwrapKey(f, d, w, a, ka, e, u) { a = alg(a); var q = usa(a, w, 'unwrapKey'); d = bytes(d); var r; if (a.n == 'AES-KW') { r = d.length % 8 || d.length < 24 ? null : C(3, 6, q.d.s, U, d); if (!r) throw err('OperationError'); } else r = cifra(a, q, d, true); return importa(String(f), f == 'jwk' ? JSON.parse(new TextDecoder().decode(r)) : r, ka, e, u); }
  };
  Object.keys(P).forEach(function (n) { var f = P[n], q = { [n]: function () { var a = arguments, yo = this; return new Promise(function (s, no) { if (!(yo instanceof SubtleCrypto)) throw new TypeError('Illegal invocation'); if (a.length < (n == 'digest' || n == 'exportKey' ? 2 : 3)) throw new TypeError("Failed to execute '" + n + "' on 'SubtleCrypto': not enough arguments"); s(f.apply(yo, a)); }); } }[n]; Object.defineProperty(SubtleCrypto.prototype, n, { value: q, writable: true, configurable: true, enumerable: true }); });
  Object.defineProperty(SubtleCrypto.prototype, Symbol.toStringTag, { value: 'SubtleCrypto', configurable: true }); Object.defineProperty(g, 'SubtleCrypto', { value: SubtleCrypto, writable: true, configurable: true });
  function Crypto() { throw new TypeError('Illegal constructor'); } var sub = Object.create(SubtleCrypto.prototype); acc(Crypto.prototype, 'subtle', function () { return sub; });
  met(Crypto.prototype, {
    getRandomValues: function getRandomValues(a) { if (!ArrayBuffer.isView(a) || a instanceof DataView || /^Float/.test(a.constructor.name)) throw err('TypeMismatchError', "The provided ArrayBufferView is of type '" + (a && a.constructor && a.constructor.name) + "', which is not an integer array type."); if (a.byteLength > 65536) throw err('QuotaExceededError', "The ArrayBufferView's byte length (" + a.byteLength + ") exceeds the number of bytes of entropy available via this API (65536)"); new Uint8Array(a.buffer, a.byteOffset, a.byteLength).set(C(4, a.byteLength)); return a; },
    randomUUID: function randomUUID() { var b = C(4, 16); b[6] = b[6] & 15 | 64; b[8] = b[8] & 63 | 128; var h = ahex(b); return h.slice(0, 8) + '-' + h.slice(8, 12) + '-' + h.slice(12, 16) + '-' + h.slice(16, 20) + '-' + h.slice(20); }
  });
  Object.defineProperty(Crypto.prototype, Symbol.toStringTag, { value: 'Crypto', configurable: true }); Object.defineProperty(g, 'Crypto', { value: Crypto, writable: true, configurable: true });
  var cr = Object.create(Crypto.prototype); Object.defineProperty(g, 'crypto', { get: function () { return cr; }, set: function () { }, configurable: true, enumerable: true });
})(this);
