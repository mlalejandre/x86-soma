/* SOMA_959_BANCO: paginas que se comprueban solas. T(nombre, condicion); fin(): el resultado, para tests/test_motor_web_959.py y para Chrome */
var R_ = [], M_ = [];
function T(n, c) { var ok = false, e = ''; try { ok = typeof c == 'function' ? !!c() : !!c; } catch (x) { e = ' (' + (x && x.message || x) + ')'; } R_.push(ok); if (!ok) M_.push(n + e); }
function IG(n, a, b) { T(n + ': ' + JSON.stringify(a) + ' en vez de ' + JSON.stringify(b), JSON.stringify(a) === JSON.stringify(b)); }
function fin() { return (M_.length ? 'MAL ' : 'BIEN ') + R_.filter(function (x) { return x; }).length + '/' + R_.length + (M_.length ? '\n  ' + M_.join('\n  ') : ''); }
/* pruebas que tardan: A(nombre, function async) ; PEND_ cuenta las que faltan */
var PEND_ = 0, COLA_ = Promise.resolve();
function A(n, f, ms) { PEND_++; COLA_ = COLA_.then(function () { return Promise.race([f(), new Promise(function (s, no) { setTimeout(function () { no(new Error('no acaba')); }, ms || 4000); })]); }).then(function (v) { if (v !== undefined) T(n, v); }, function (e) { T(n + ' (' + (e && (e.stack || e.message) || e) + ')', false); }).then(function () { PEND_--; }); }
var OTRO = 'http://127.0.0.1:' + (/otro=(\d+)/.exec(location.search) || [0, '1'])[1];
/* SOMA_969: teclas y raton de verdad, dentro de una prueba A(): await ORDEN('k hola{Enter}'), 'c x y' (clic), 'd x y x2 y2' (arrastrar), '2 x y' (doble clic), 'm x y' (mover), 'r x y dy' (rueda), 'b x y' (boton derecho) */
var ORD_ = [];
function ORDEN(v) { return new Promise(function (ok) { ORD_.push([v, ok]); }); }
function SACA_() { return ORD_.length ? ORD_[0][0] : ''; }
function HECHO_() { var o = ORD_.shift(); setTimeout(o[1], 10); return ''; }
