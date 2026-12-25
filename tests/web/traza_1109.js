/* SOMA_1109: quien pide un dato se sabe por la traza: es lo que hacen los gestores de anuncios de El Mundo y Marca */
var traza = [];
class Caja { constructor() { var yo = this; this.p = new Proxy({}, { get(e, t) { return yo.pide(t); } }); Object.defineProperty(window, 'caja', { get: function () { return yo.p; } }); } pide(t) { return Error().stack; } }
new Caja;
