// SOMA_972_CONTROLES: formularios de verdad: validez (required, pattern, type=email, min/max...), avisos, seleccion dentro de un campo, etiquetas,
// casillas a medias, listas multiples, reset y requestSubmit con sus sucesos, y <details> con toggle y grupos. Lo que se comprueba esta en C
// (web_valida.inc): lo usan igual el script, el CSS (:invalid, :placeholder-shown...) y el envio del formulario.
(function (g) {
  'use strict';
  var C = g.__cam, doc = g.document, U = undefined; if (!C) return;
  var P = function (n) { return g[n] && g[n].prototype; };
  var acc = function (o, k, f, s) { if (o) Object.defineProperty(o, k, { get: f, set: s, configurable: true, enumerable: true }); };
  var pon = function (o, m) { if (o) for (var k in m) Object.defineProperty(o, k, { value: m[k], writable: true, configurable: true, enumerable: true }); };
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); };
  var CAMPOS = ['HTMLInputElement', 'HTMLTextAreaElement', 'HTMLSelectElement', 'HTMLButtonElement'].map(P).filter(Boolean), OTROS = ['HTMLFieldSetElement', 'HTMLOutputElement', 'HTMLObjectElement'].map(P).filter(Boolean);
  var EP = g.Element.prototype, HP = P('HTMLElement'), NL = P('NodeList');

  // ------------------------------------------------------------ validez
  var K = ['valueMissing', 'typeMismatch', 'patternMismatch', 'tooLong', 'tooShort', 'rangeUnderflow', 'rangeOverflow', 'stepMismatch', 'badInput', 'customError'];
  function ValidityState() { throw new TypeError('Illegal constructor'); }
  Object.defineProperty(ValidityState.prototype, Symbol.toStringTag, { value: 'ValidityState', configurable: true });
  K.forEach(function (k, i) { acc(ValidityState.prototype, k, function () { return (C(this._e, 0) >> i & 1) == 1; }); });
  acc(ValidityState.prototype, 'valid', function () { return !C(this._e, 0); }); hide(g, 'ValidityState', ValidityState);
  var vale = function (e) { return !e.willValidate || !C(e, 0); };
  var malo = function (e) { return e.dispatchEvent(new g.Event('invalid', { cancelable: true })); };   // true: nadie se encarga de avisar
  var unidad = {
    setCustomValidity: function setCustomValidity(m) { if (!arguments.length) throw new TypeError("Failed to execute 'setCustomValidity': 1 argument required, but only 0 present."); C(this, 2, String(m)); },
    checkValidity: function checkValidity() { if (vale(this)) return true; malo(this); return false; },
    reportValidity: function reportValidity() { if (vale(this)) return true; if (malo(this)) C(this, 6, 3); return false; }
  };
  delete EP.checkValidity; delete EP.reportValidity; if (HP) { delete HP.checkValidity; delete HP.reportValidity; }
  CAMPOS.concat(OTROS).forEach(function (o) {
    pon(o, unidad); acc(o, 'validity', function () { var v = this.__val; if (!v) { v = Object.create(ValidityState.prototype); hide(v, '_e', this); hide(this, '__val', v); } return v; });
    acc(o, 'validationMessage', function () { return this.willValidate ? C(this, 1) : ''; });
  });
  OTROS.forEach(function (o) { acc(o, 'willValidate', function () { return false; }); });
  // un formulario: avisa del primero que nadie atienda
  var propios = function (f) { var l = []; if (!g.customElements) return l; f.querySelectorAll('*').forEach(function (e) { if (e.__ei) l.push(e); }); return l; };
  var mira = function (f, avisa) {
    var ok = true, dicho = false;
    Array.prototype.forEach.call(f.elements, function (e) { if (e.willValidate === false || !e.checkValidity || vale(e)) return; ok = false; if (malo(e) && avisa && !dicho) { dicho = true; C(e, 6, 3); } });
    propios(f).forEach(function (e) { if (!e.__ei.checkValidity()) ok = false; }); return ok;
  };
  var F = P('HTMLFormElement');
  if (F) {
    var borra = F.reset || EP.reset;
    pon(F, {
      checkValidity: function checkValidity() { return mira(this, false); }, reportValidity: function reportValidity() { return mira(this, true); },
      reset: function reset() { if (!this.dispatchEvent(new g.Event('reset', { bubbles: true, cancelable: true }))) return; borra.call(this); propios(this).forEach(function (e) { if (e.formResetCallback) e.formResetCallback(); }); },
      requestSubmit: function requestSubmit(b) {
        if (b) { if (!/^(submit|image)$/.test(b.type)) throw new TypeError("Failed to execute 'requestSubmit' on 'HTMLFormElement': The specified element is not a submit button."); if (b.form !== this) throw new g.DOMException('The specified element is not owned by this form element.', 'NotFoundError'); }
        if (!this.isConnected) return; if (!this.noValidate && !(b && b.hasAttribute('formnovalidate')) && !mira(this, true)) return;
        if (this.dispatchEvent(new g.SubmitEvent('submit', { bubbles: true, cancelable: true, submitter: b || null }))) C(this, 6, b ? 5 : 4, b) || (b ? envia(this, b) : this.submit());
      }
    });
    var envia = function (f, b) { var h = null; if (b.name) { h = doc.createElement('input'); h.type = 'hidden'; h.name = b.name; h.value = b.value; f.appendChild(h); } var a = b.getAttribute('formaction'), v = f.getAttribute('action'), m = b.getAttribute('formmethod'), w = f.getAttribute('method'); if (a !== null) f.setAttribute('action', a); if (m !== null) f.setAttribute('method', m); f.submit(); if (a !== null) { if (v === null) f.removeAttribute('action'); else f.setAttribute('action', v); } if (m !== null) { if (w === null) f.removeAttribute('method'); else f.setAttribute('method', w); } if (h) h.remove(); };
  }

  // <output>: su valor es su texto
  var O = P('HTMLOutputElement'); if (O && !('value' in O && Object.getOwnPropertyDescriptor(O, 'value'))) {
    acc(O, 'value', function () { return this.textContent; }, function (v) { if (this.__def === U) hide(this, '__def', this.textContent); this.textContent = v; });
    acc(O, 'defaultValue', function () { return this.__def === U ? this.textContent : this.__def; }, function (v) { if (this.__def === U) this.textContent = v; else hide(this, '__def', String(v)); }); acc(O, 'type', function () { return 'output'; });
    acc(O, 'htmlFor', function () { return this.getAttribute('for') || ''; }, function (v) { this.setAttribute('for', v); });
  }

  // ------------------------------------------------------------ seleccion dentro de un campo
  [P('HTMLInputElement'), P('HTMLTextAreaElement')].forEach(function (o) {
    if (!o) return;
    pon(o, { setSelectionRange: function setSelectionRange(a, b, d) { if (!C(this, 4, a === null ? 0 : +a || 0, b === null ? 0 : +b || 0, d == 'backward')) throw new g.DOMException("Failed to execute 'setSelectionRange' on 'HTMLInputElement': The input element's type ('" + this.type + "') does not support selection.", 'InvalidStateError'); hide(this, '__dirsel', d == 'forward' || d == 'backward' ? d : 'none'); } });
  });

  // ------------------------------------------------------------ etiquetas
  CAMPOS.concat(['HTMLMeterElement', 'HTMLOutputElement', 'HTMLProgressElement'].map(P).filter(Boolean)).forEach(function (o) {
    acc(o, 'labels', function () {
      if (this.type == 'hidden') return null; var yo = this, r = this.getRootNode(), l = [];
      if (r.querySelectorAll) r.querySelectorAll('label').forEach(function (x) { if (x.control === yo) l.push(x); });
      if (NL) Object.setPrototypeOf(l, NL); return l;
    });
  });

  // ------------------------------------------------------------ click(): la casilla cambia antes del suceso y vuelve atras si se anula
  if (HP) pon(HP, { click: function click() {
    if (this.disabled && /^(BUTTON|INPUT|SELECT|TEXTAREA|OPTION|OPTGROUP|FIELDSET)$/.test(this.tagName)) return; if (this.__pulsa) return; hide(this, '__pulsa', true);
    try { var h = C(this, 6, 0), si = this.dispatchEvent(new g.PointerEvent('click', { bubbles: true, cancelable: true, composed: true, view: g, detail: 0 })); C(this, 6, si ? 1 : 2); } finally { hide(this, '__pulsa', false); }
  } });

  // ------------------------------------------------------------ <details>: toggle, y name para que solo haya uno abierto
  var TE = g.ToggleEvent, pend = new Map();
  hide(g, '__alterna', function (d, si) {
    if (pend.has(d)) { pend.get(d).a = si; } else { var o = { v: !si, a: si }; pend.set(d, o); g.setTimeout(function () { pend.delete(d); d.dispatchEvent(new TE('toggle', { oldState: o.v ? 'open' : 'closed', newState: o.a ? 'open' : 'closed' })); }, 0); }
    var n = si && d.getAttribute('name'); if (n) { var r = d.getRootNode(); if (r.querySelectorAll) r.querySelectorAll('details[open]').forEach(function (x) { if (x !== d && x.getAttribute('name') == n) x.removeAttribute('open'); }); }
  });

  // ------------------------------------------------------------ <dialog>
  var D = P('HTMLDialogElement'); if (D && D.showModal) {
    var abre = D.showModal, cie = D.close;
    pon(D, { showModal: function showModal() { if (this.open) { if (C(this, 3, 16)) return; throw new g.DOMException("Failed to execute 'showModal' on 'HTMLDialogElement': The element already has an 'open' attribute, and therefore cannot be opened modally.", 'InvalidStateError'); } if (!this.isConnected) throw new g.DOMException("Failed to execute 'showModal' on 'HTMLDialogElement': The element is not in a Document.", 'InvalidStateError'); C(this, 3, 16, true); return abre.call(this); },
      close: function close(v) { C(this, 3, 16, false); return cie.apply(this, arguments); } });
  }
})(this);
