// SOMA_970_RATON: captura del puntero, coordenadas dentro del elemento y arrastrar y soltar (HTML5). Lo demas del raton es web_raton.inc.
(function (g) {
  'use strict';
  var CAP = g.__captura, doc = g.document, EP = g.Element.prototype, quien = null, prev = g.__editaEv;
  var met = function (o, m) { for (var k in m) Object.defineProperty(o, k, { value: m[k], writable: true, configurable: true, enumerable: false }); };
  var get = function (o, k, f) { Object.defineProperty(o, k, { get: f, set: function (v) { Object.defineProperty(this, k, { value: v, writable: true, configurable: true, enumerable: true }); }, configurable: true, enumerable: true }); };
  met(EP, {
    setPointerCapture: function setPointerCapture(id) { if (+id !== 1) throw new g.DOMException('No active pointer with the given id is found.', 'NotFoundError'); if (!this.isConnected) throw new g.DOMException('InvalidStateError', 'InvalidStateError'); if (quien === this) return; quien = this; CAP(this); var yo = this; g.queueMicrotask(function () { yo.dispatchEvent(new g.PointerEvent('gotpointercapture', { bubbles: true, composed: true, pointerId: 1 })); }); },
    releasePointerCapture: function releasePointerCapture(id) { if (quien !== this) return; quien = null; CAP(null); this.dispatchEvent(new g.PointerEvent('lostpointercapture', { bubbles: true, composed: true })); },
    hasPointerCapture: function hasPointerCapture(id) { return +id === 1 && quien === this; }
  });
  g.addEventListener('lostpointercapture', function (e) { if (e.isTrusted) quien = null; }, true);
  var MP = g.MouseEvent.prototype, caja = function (e, d) { var t = e.target; if (!t || !t.getBoundingClientRect) return d ? e.pageY : e.pageX; var r = t.getBoundingClientRect(); return d ? e.clientY - r.top - (t.clientTop || 0) : e.clientX - r.left - (t.clientLeft || 0); };
  get(MP, 'offsetX', function () { return Math.round(caja(this, 0)); }); get(MP, 'offsetY', function () { return Math.round(caja(this, 1)); });
  get(MP, 'layerX', function () { return this.offsetX; }); get(MP, 'layerY', function () { return this.offsetY; });
  met(MP, { getModifierState: function (k) { return !!this[{ Shift: 'shiftKey', Control: 'ctrlKey', Alt: 'altKey', Meta: 'metaKey' }[k]]; } });
  var PP = g.PointerEvent.prototype; met(PP, { getCoalescedEvents: function () { return [this]; }, getPredictedEvents: function () { return []; } });
  var D = { DOM_DELTA_PIXEL: 0, DOM_DELTA_LINE: 1, DOM_DELTA_PAGE: 2 }; for (var k in D) { Object.defineProperty(g.WheelEvent, k, { value: D[k], enumerable: true }); Object.defineProperty(g.WheelEvent.prototype, k, { value: D[k], enumerable: true }); }

  // ------------------------------------------------------------ arrastrar y soltar
  var arr = null;                                                              // { de, dt, en, vale }
  function ev(t, n, x, y, rel) { var e = new g.DragEvent(t, { bubbles: true, cancelable: t != 'dragend' && t != 'dragleave', composed: true, clientX: x, clientY: y, x: x, y: y, screenX: x, screenY: y, pageX: x + g.scrollX, pageY: y + g.scrollY, buttons: t == 'drop' || t == 'dragend' ? 0 : 1, relatedTarget: rel || null, dataTransfer: arr.dt }); return n.dispatchEvent(e); }
  Object.defineProperty(g, '__editaEv', { configurable: true, writable: true, enumerable: false, value: function (que, n, x, txt, y) {
    if (que == 6) { n.toggleAttribute('open'); return true; }   // SOMA_972: <summary>
    if (que < 3) return prev(que, n, x, txt, y);
    if (que == 3) { for (var s = n; s && !(s.nodeType == 1 && s.getAttribute('draggable') == 'true'); s = s.parentNode); if (!s) return false; arr = { de: s, dt: new g.DataTransfer(), en: null, vale: false }; arr.dt.effectAllowed = 'uninitialized'; if (!ev('dragstart', s, x, y)) { arr = null; return false; } return true; }
    if (!arr) return false;
    if (que == 4) {
      ev('drag', arr.de, x, y); if (n !== arr.en) { var v = arr.en; arr.en = n; if (n) ev('dragenter', n, x, y, v); if (v && v.isConnected) ev('dragleave', v, x, y, n); }
      arr.dt.dropEffect = 'none'; arr.vale = n ? !ev('dragover', n, x, y) : false; if (arr.vale && arr.dt.dropEffect == 'none') { var ea = arr.dt.effectAllowed; arr.dt.dropEffect = /^(copy|link)/.test(ea) ? ea.slice(0, 4) : 'move'; } return true;
    }
    if (que == 5) { var a = arr, de = a.dt.dropEffect; if (n && a.vale) ev('drop', n, x, y); else { if (a.en && a.en.isConnected) ev('dragleave', a.en, x, y); de = 'none'; } a.dt.dropEffect = de; ev('dragend', a.de, x, y); arr = null; return true; }
    return false;
  } });
})(window);
