traza.push(caja.x);
(function f() { traza.push(caja.y); })();
setTimeout(function () { traza.push(Error().stack); }, 0);
