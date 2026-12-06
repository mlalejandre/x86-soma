/* informe comun: T0 al cargar, informa(nombre, ok, detalle) manda a /informe */
var __T0 = (window.performance && performance.now) ? performance.now() : Date.now();
window.onerror = function (m, f, l) { informa('error', false, m + ' @' + l); };
function informa(n, ok, det) {
  var t = Math.round(((window.performance && performance.now) ? performance.now() : Date.now()) - __T0);
  var q = '/informe?p=' + encodeURIComponent(location.pathname.replace('/', '')) + (location.search ? '&' + location.search.slice(1) : '') +
          '&prueba=' + encodeURIComponent(n) + '&ok=' + (ok ? 1 : 0) + '&ms=' + t + '&det=' + encodeURIComponent(det || '');
  try { var x = new XMLHttpRequest(); x.open('GET', q, true); x.send(); } catch (e) { new Image().src = q; }
}
