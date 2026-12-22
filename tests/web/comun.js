/* SOMA_959_BANCO: paginas que se comprueban solas. T(nombre, condicion); fin(): el resultado, para tests/test_motor_web_959.py y para Chrome */
var R_ = [], M_ = [];
function T(n, c) { var ok = false, e = ''; try { ok = typeof c == 'function' ? !!c() : !!c; } catch (x) { e = ' (' + (x && x.message || x) + ')'; } R_.push(ok); if (!ok) M_.push(n + e); }
function IG(n, a, b) { T(n + ': ' + JSON.stringify(a) + ' en vez de ' + JSON.stringify(b), JSON.stringify(a) === JSON.stringify(b)); }
function fin() { return (M_.length ? 'MAL ' : 'BIEN ') + R_.filter(function (x) { return x; }).length + '/' + R_.length + (M_.length ? '\n  ' + M_.join('\n  ') : ''); }
