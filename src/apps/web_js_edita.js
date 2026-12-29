// SOMA_969_EDITAR: seleccionar y escribir en cualquier sitio de la pagina: Range, Selection, contenteditable, execCommand, copiar y pegar.
// Las posiciones viven en C (web_html.c las pone al dia cuando cambia el documento); las medidas las da web_sel.inc.
(function (g) {
  'use strict';
  var N = g.__rnew, LEE = g.__rget, PON = g.__rset, CMP = g.__rcmp, TX = g.__rtxt, SG = g.__sget, SS = g.__sset, MI = g.__rmide, PU = g.__rpunto, HI = g.__rhijo, CLIP = g.__clip, doc = g.document, PF = g.__parseFrag;   // SOMA_1303
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false }); };
  var get = function (o, k, f, s) { Object.defineProperty(o, k, { get: f, set: s, configurable: true, enumerable: true }); };
  var met = function (o, m) { for (var k in m) hide(o, k, m[k]); };
  var falla = function (n, m) { return new g.DOMException(m || n, n); };
  var esT = function (n) { return n.nodeType == 3 || n.nodeType == 8 || n.nodeType == 4; };
  var largo = function (n) { return HI(n, -1); }, sitio = function (n) { return HI(n, -2); };
  var U = undefined;

  // ------------------------------------------------------------ texto por posiciones
  var CD = { substringData: function (o, c) { o = +o; if (o > this.length || o < 0) throw falla('IndexSizeError'); return TX(this, 2, o, c); },
    appendData: function (s) { TX(this, 0, this.length, 0, String(s)); }, insertData: function (o, s) { if (o > this.length) throw falla('IndexSizeError'); TX(this, 0, o, 0, String(s)); },
    deleteData: function (o, c) { if (o > this.length) throw falla('IndexSizeError'); TX(this, 0, o, c, ''); }, replaceData: function (o, c, s) { if (o > this.length) throw falla('IndexSizeError'); TX(this, 0, o, c, String(s)); } };
  var NP = g.Node.prototype, tp = Object.getPrototypeOf(doc.createTextNode('')), cp = Object.getPrototypeOf(doc.createComment(''));
  if (!g.CharacterData) { var C = function CharacterData() { throw new TypeError('Illegal constructor'); }; C.prototype = Object.create(NP, { constructor: { value: C, configurable: true, writable: true } }); hide(g, 'CharacterData', C); if (tp !== NP) Object.setPrototypeOf(tp, C.prototype); if (cp !== NP) Object.setPrototypeOf(cp, C.prototype); }
  met(g.CharacterData.prototype, CD);
  met(tp, { splitText: function splitText(o) { if (o > this.length || o < 0) throw falla('IndexSizeError'); return TX(this, 1, o); } });
  get(tp, 'wholeText', function () { var a = this, s = ''; while (a.previousSibling && a.previousSibling.nodeType == 3) a = a.previousSibling; for (; a && a.nodeType == 3; a = a.nextSibling) s += a.data; return s; });
  met(NP, { normalize: function normalize() {
    var w = doc.createTreeWalker(this, 4), l = [], n; while ((n = w.nextNode())) l.push(n);
    l.forEach(function (t) { if (!t.parentNode) return; if (!t.length) { t.parentNode.removeChild(t); return; } var s; while ((s = t.nextSibling) && s.nodeType == 3) { t.appendData(s.data); t.parentNode.removeChild(s); } });
  } });

  // ------------------------------------------------------------ Range
  var clase = function (n, P2) { var F = { [n]: function () { throw new TypeError('Illegal constructor'); } }[n]; F.prototype = Object.create(P2 ? P2.prototype : Object.prototype, { constructor: { value: F, configurable: true, writable: true } }); Object.defineProperty(F.prototype, Symbol.toStringTag, { value: n, configurable: true }); return F; };
  var AR = clase('AbstractRange'); hide(g, 'AbstractRange', AR);
  function Range() { if (!new.target) throw new TypeError("Failed to construct 'Range': Please use the 'new' operator"); return N(new.target.prototype, doc); }
  Range.prototype = Object.create(AR.prototype, { constructor: { value: Range, configurable: true, writable: true } }); Object.defineProperty(Range.prototype, Symbol.toStringTag, { value: 'Range', configurable: true }); hide(g, 'Range', Range);
  var hacer = function (a, b, c, d) { var r = N(Range.prototype, a); PON(r, 0, a, b); PON(r, 1, c, d); return r; };
  var mira = function (n, o) { if (!n || !n.nodeType) throw new TypeError("parameter 1 is not of type 'Node'."); if (n.nodeType == 10) throw falla('InvalidNodeTypeError'); o = +o || 0; o = o < 0 ? o + 4294967296 : Math.trunc(o); if (o > largo(n)) throw falla('IndexSizeError', 'There is no child at offset ' + o + '.'); return o; };
  var padre = function (n) { var p = n.parentNode; if (!p) throw falla('InvalidNodeTypeError', "the given Node has no parent."); return p; };
  [['startContainer', 0], ['startOffset', 1], ['endContainer', 2], ['endOffset', 3]].forEach(function (d) { get(Range.prototype, d[0], function () { return LEE(this, d[1]); }); });
  get(Range.prototype, 'collapsed', function () { return LEE(this, 0) === LEE(this, 2) && LEE(this, 1) === LEE(this, 3); });
  get(Range.prototype, 'commonAncestorContainer', function () { var a = LEE(this, 0), b = LEE(this, 2); while (a && !a.contains(b)) a = a.parentNode; return a; });
  // quita (1), copia (0) o corta (2) lo que hay entre dos posiciones. Devuelve el trozo (o null) y deja r en el sitio que queda
  function saca(r, modo) {
    var sn = r.startContainer, so = r.startOffset, en = r.endContainer, eo = r.endOffset, f = modo == 1 ? null : doc.createDocumentFragment(); if (sn === en && so === eo) return f;
    if (sn === en && esT(sn)) { if (f) { var c = sn.cloneNode(false); c.data = TX(sn, 2, so, eo - so); f.appendChild(c); } if (modo) TX(sn, 0, so, eo - so, ''); return f; }
    var com = r.commonAncestorContainer, pn = sn, po = so, x;
    if (!sn.contains(en)) { x = sn; while (x.parentNode && !x.parentNode.contains(en)) x = x.parentNode; pn = x.parentNode; po = sitio(x) + 1; }
    var ini = null, fin = null, dentro = []; if (!sn.contains(en)) { ini = sn; while (ini.parentNode !== com) ini = ini.parentNode; } if (!en.contains(sn)) { fin = en; while (fin.parentNode !== com) fin = fin.parentNode; }
    var a = ini ? ini.nextSibling : esT(com) ? null : HI(com, so), b = fin || (com === en ? HI(com, eo) : null); for (x = a; x && x !== b; x = x.nextSibling) dentro.push(x);
    if (ini) { if (esT(ini)) { if (f) { var c1 = ini.cloneNode(false); c1.data = TX(ini, 2, so, largo(ini)); f.appendChild(c1); } if (modo) TX(ini, 0, so, largo(ini), ''); } else { var h1 = saca(hacer(sn, so, ini, largo(ini)), modo); if (f) { var k1 = ini.cloneNode(false); k1.appendChild(h1); f.appendChild(k1); } } }
    dentro.forEach(function (n) { if (modo == 1) n.parentNode.removeChild(n); else f.appendChild(modo ? n : n.cloneNode(true)); });
    if (fin) { if (esT(fin)) { if (f) { var c2 = fin.cloneNode(false); c2.data = TX(fin, 2, 0, eo); f.appendChild(c2); } if (modo) TX(fin, 0, 0, eo, ''); } else { var h2 = saca(hacer(fin, 0, en, eo), modo); if (f) { var k2 = fin.cloneNode(false); k2.appendChild(h2); f.appendChild(k2); } } }
    if (modo) { PON(r, 0, pn, po); PON(r, 1, pn, po); } return f;
  }
  met(Range.prototype, {
    setStart: function (n, o) { o = mira(n, o); PON(this, 0, n, o); var c = CMP(n, o, LEE(this, 2), LEE(this, 3)); if (c > 0) PON(this, 1, n, o); },
    setEnd: function (n, o) { o = mira(n, o); PON(this, 1, n, o); var c = CMP(LEE(this, 0), LEE(this, 1), n, o); if (c > 0) PON(this, 0, n, o); },
    setStartBefore: function (n) { this.setStart(padre(n), sitio(n)); }, setStartAfter: function (n) { this.setStart(padre(n), sitio(n) + 1); },
    setEndBefore: function (n) { this.setEnd(padre(n), sitio(n)); }, setEndAfter: function (n) { this.setEnd(padre(n), sitio(n) + 1); },
    collapse: function (ini) { var k = ini ? 0 : 2; PON(this, ini ? 1 : 0, LEE(this, k), LEE(this, k + 1)); },
    selectNode: function (n) { var p = padre(n), i = sitio(n); PON(this, 0, p, i); PON(this, 1, p, i + 1); },
    selectNodeContents: function (n) { mira(n, 0); PON(this, 0, n, 0); PON(this, 1, n, largo(n)); },
    compareBoundaryPoints: function (h, r) { h = +h; if (!(h >= 0 && h <= 3)) throw falla('NotSupportedError'); var a = h == 0 || h == 3 ? 0 : 2, b = h == 0 || h == 1 ? 0 : 2, c = CMP(LEE(this, a), LEE(this, a + 1), LEE(r, b), LEE(r, b + 1)); if (c == 2) throw falla('WrongDocumentError'); return c; },
    comparePoint: function (n, o) { o = mira(n, o); if (CMP(n, o, LEE(this, 0), LEE(this, 1)) == 2) throw falla('WrongDocumentError'); return CMP(n, o, LEE(this, 0), LEE(this, 1)) < 0 ? -1 : CMP(n, o, LEE(this, 2), LEE(this, 3)) > 0 ? 1 : 0; },
    isPointInRange: function (n, o) { o = mira(n, o); var c = CMP(n, o, LEE(this, 0), LEE(this, 1)); return c != 2 && c >= 0 && CMP(n, o, LEE(this, 2), LEE(this, 3)) <= 0; },
    intersectsNode: function (n) { var p = n.parentNode; if (!p) return n === LEE(this, 0).getRootNode(); var i = sitio(n), a = CMP(p, i, LEE(this, 2), LEE(this, 3)), b = CMP(p, i + 1, LEE(this, 0), LEE(this, 1)); return a == -1 && b == 1; },
    cloneRange: function () { return hacer(LEE(this, 0), LEE(this, 1), LEE(this, 2), LEE(this, 3)); }, detach: function () {},
    cloneContents: function () { return saca(this.cloneRange(), 0); }, extractContents: function () { return saca(this, 2); }, deleteContents: function () { saca(this, 1); },
    insertNode: function (n) { var s = LEE(this, 0), o = LEE(this, 1), junto = this.collapsed, ref, p; if (s.nodeType == 8 || s === n) throw falla('HierarchyRequestError'); if (s.nodeType == 3) { ref = s.splitText(o); p = s.parentNode; } else { ref = HI(s, o); p = s; } if (ref === n) ref = n.nextSibling; var k = n.nodeType == 11 ? largo(n) : 1; if (n.parentNode) n.parentNode.removeChild(n); var i = ref ? sitio(ref) : largo(p); p.insertBefore(n, ref); if (junto) PON(this, 1, p, i + k); },
    surroundContents: function (n) { var c = this.extractContents(); while (n.firstChild) n.removeChild(n.firstChild); this.insertNode(n); n.appendChild(c); this.selectNode(n); },
    createContextualFragment: function (h) { var s = LEE(this, 0); if (s.nodeType == 3) s = s.parentNode; if (s && s.nodeType == 1 && /svg$/.test(s.namespaceURI)) return PF(String(h), s); var d = doc.createElement('template'); d.innerHTML = String(h); return d.content || doc.createRange().cloneContents(); },
    toString: function () { var a = LEE(this, 0), ao = LEE(this, 1), b = LEE(this, 2), bo = LEE(this, 3); if (a === b && a.nodeType == 3) return TX(a, 2, ao, bo - ao); var s = ''; recorre(this, function (n, i, j) { if (n.nodeType == 3) s += i || j < largo(n) ? TX(n, 2, i, j - i) : n.data; }); return s; },
    getClientRects: function () { return lista(rects(this)); }, getBoundingClientRect: function () { return union(rects(this)); }
  });
  [['START_TO_START', 0], ['START_TO_END', 1], ['END_TO_END', 2], ['END_TO_START', 3]].forEach(function (d) { [Range, Range.prototype].forEach(function (o) { Object.defineProperty(o, d[0], { value: d[1], enumerable: true }); }); });
  var tras = function (n) { while (n && !n.nextSibling) n = n.parentNode; return n && n.nextSibling; };
  function recorre(r, f) {                                                    // f(nodo, desde, hasta) por cada texto (y cada hoja) del trozo
    var a = r.startContainer, ao = r.startOffset, b = r.endContainer, bo = r.endOffset, n = esT(a) ? a : HI(a, ao) || tras(a.lastChild && ao ? a.lastChild : a), fin = esT(b) ? null : HI(b, bo) || tras(b);
    if (!esT(a) && !a.firstChild) n = tras(a);
    for (; n && n !== fin; ) { if (!n.firstChild) f(n, n === a ? ao : 0, n === b ? bo : esT(n) ? largo(n) : 0); if (n === b) break; n = n.firstChild || tras(n); }
  }
  var caja = function (x, y, w, h) { return g.DOMRect ? new g.DOMRect(x, y, w, h) : { x: x, y: y, width: w, height: h, left: x, top: y, right: x + w, bottom: y + h }; };
  var lista = function (l) { l.item = function (i) { return this[i] || null; }; Object.defineProperty(l, 'item', { enumerable: false }); return l; };
  function enteros(r) {                                                       // los nodos que caen enteros dentro (sin repetir los de dentro de ellos)
    var a = r.startContainer, ao = r.startOffset, b = r.endContainer, bo = r.endOffset, n = esT(a) ? tras(a) : HI(a, ao) || tras(a.lastChild && ao ? a.lastChild : a), fin = esT(b) ? b : HI(b, bo) || tras(b), l = []; if (a === b && esT(a)) return l;      // SOMA_1134: un trozo de un solo texto no tiene elementos dentro
    while (n && n !== fin) { if (n.contains(b) && n !== b || n === b) { n = n.firstChild || tras(n); continue; } l.push(n); n = tras(n); } return l;
  }
  function rects(r) {
    var a = LEE(r, 0), ao = LEE(r, 1), b = LEE(r, 2), bo = LEE(r, 3), l = []; if (!a.isConnected) return l;
    if (a === b && ao === bo) { if (a.nodeType != 3 && !a.firstChild && a.nodeType == 1) return l; var c = MI(a, ao); return c.length ? [caja(c[0], c[1], 0, c[3])] : l; }
    var v = MI(a, ao, b, bo); for (var i = 0; i < v.length; i += 4) l.push(caja(v[i], v[i + 1], v[i + 2], v[i + 3]));
    enteros(r).forEach(function (n) { if (n.nodeType == 1 && n.tagName != 'BR') { var q = n.getBoundingClientRect(); if (q.width || q.height) l.push(q); } }); return l;
  }
  function union(l) { if (!l.length) return caja(0, 0, 0, 0); var x = 1e9, y = 1e9, X = -1e9, Y = -1e9, hay = l.some(function (q) { return q.width && q.height; }); l.forEach(function (q) { if (hay && !(q.width && q.height)) return; x = Math.min(x, q.left); y = Math.min(y, q.top); X = Math.max(X, q.right); Y = Math.max(Y, q.bottom); }); return caja(x, y, X - x, Y - y); }
  var SR = clase('StaticRange', AR); g.StaticRange = function StaticRange(i) { if (!i) throw new TypeError("Failed to construct 'StaticRange': 1 argument required"); var s = Object.create(SR.prototype); s._ = [i.startContainer, i.startOffset, i.endContainer, i.endOffset]; Object.defineProperty(s, '_', { enumerable: false }); return s; };
  g.StaticRange.prototype = SR.prototype; hide(SR.prototype, 'constructor', g.StaticRange); hide(g, 'StaticRange', g.StaticRange);
  ['startContainer', 'startOffset', 'endContainer', 'endOffset'].forEach(function (k, i) { get(SR.prototype, k, function () { return this._[i]; }); }); get(SR.prototype, 'collapsed', function () { return this._[0] === this._[2] && this._[1] === this._[3]; });
  hide(doc, 'createRange', function createRange() { return new Range(); });

  // ------------------------------------------------------------ Selection
  var Sel = clase('Selection'); hide(g, 'Selection', Sel); var S = Object.create(Sel.prototype), ultimo = null, pend = 0;
  function avisa() { if (pend) return; pend = 1; setTimeout(function () { pend = 0; doc.dispatchEvent(new g.Event('selectionchange')); }, 0); }
  var igual = function (a, b) { return a && b ? a[0] === b[0] && a[1] === b[1] && a[2] === b[2] && a[3] === b[3] : a === b; };
  function pon(a, ao, b, bo) {
    var q = SG(), v = [a, ao, b, bo]; if (igual(q, v)) return; SS(a, ao, b, bo); var h = editable(a); if (h && doc.activeElement !== h && !(doc.activeElement && doc.activeElement !== doc.body && h.contains(doc.activeElement) && doc.activeElement.isContentEditable)) h.focus({ preventScroll: true }); avisa();
  }
  var rg = function () { var q = SG(); return q ? CMP(q[0], q[1], q[2], q[3]) == 1 ? [q[2], q[3], q[0], q[1]] : q : null; };
  [['anchorNode', 0, null], ['anchorOffset', 1, 0], ['focusNode', 2, null], ['focusOffset', 3, 0], ['baseNode', 0, null], ['baseOffset', 1, 0], ['extentNode', 2, null], ['extentOffset', 3, 0]].forEach(function (d) { get(Sel.prototype, d[0], function () { var q = SG(); return q ? q[d[1]] : d[2]; }); });
  get(Sel.prototype, 'isCollapsed', function () { var q = SG(); return !q || (q[0] === q[2] && q[1] === q[3]); }); get(Sel.prototype, 'rangeCount', function () { return SG() ? 1 : 0; });
  get(Sel.prototype, 'type', function () { return !SG() ? 'None' : this.isCollapsed ? 'Caret' : 'Range'; }); get(Sel.prototype, 'direction', function () { var q = SG(); if (!q || this.isCollapsed) return 'none'; return CMP(q[0], q[1], q[2], q[3]) == 1 ? 'backward' : 'forward'; });
  met(Sel.prototype, {
    getRangeAt: function (i) { var q = rg(); if (!q || i !== 0 && +i !== 0) throw falla('IndexSizeError', i + ' is not a valid index.'); if (ultimo && ultimo.startContainer === q[0] && ultimo.startOffset === q[1] && ultimo.endContainer === q[2] && ultimo.endOffset === q[3]) return ultimo; return ultimo = hacer(q[0], q[1], q[2], q[3]); },
    addRange: function (r) { if (SG() || !r.startContainer.isConnected) return; ultimo = r; pon(r.startContainer, r.startOffset, r.endContainer, r.endOffset); }, removeRange: function (r) { this.removeAllRanges(); },
    removeAllRanges: function () { if (!SG()) return; ultimo = null; SS(); avisa(); }, empty: function () { this.removeAllRanges(); },
    collapse: function (n, o) { if (!n) return this.removeAllRanges(); o = mira(n, o); if (!n.isConnected) return; pon(n, o, n, o); }, setPosition: function (n, o) { this.collapse(n, o); },
    collapseToStart: function () { var q = rg(); if (!q) throw falla('InvalidStateError'); pon(q[0], q[1], q[0], q[1]); }, collapseToEnd: function () { var q = rg(); if (!q) throw falla('InvalidStateError'); pon(q[2], q[3], q[2], q[3]); },
    extend: function (n, o) { var q = SG(); if (!q) throw falla('InvalidStateError'); o = mira(n, o); if (!n.isConnected) return; pon(q[0], q[1], n, o); }, setBaseAndExtent: function (a, ao, b, bo) { ao = mira(a, ao); bo = mira(b, bo); if (a.isConnected && b.isConnected) pon(a, ao, b, bo); },
    selectAllChildren: function (n) { pon(n, 0, n, esT(n) ? 0 : largo(n)); }, deleteFromDocument: function () { var q = rg(); if (q) { var r = hacer(q[0], q[1], q[2], q[3]); r.deleteContents(); pon(r.startContainer, r.startOffset, r.startContainer, r.startOffset); } },
    containsNode: function (n, parte) { var q = rg(); if (!q || !n.parentNode) return false; var p = n.parentNode, i = sitio(n), a = CMP(q[0], q[1], p, i), b = CMP(q[2], q[3], p, i + 1); return parte ? CMP(q[0], q[1], p, i + 1) == -1 && CMP(q[2], q[3], p, i) == 1 : a < 1 && b > -1 && b != 2; },
    toString: function () { var q = rg(); return q ? visible(hacer(q[0], q[1], q[2], q[3])) : ''; },
    modify: function (al, dir, gr) { if (SG()) mueve(/^(back|left)/i.test(dir) ? -1 : 1, String(gr).toLowerCase(), String(al).toLowerCase() == 'extend'); },
    getComposedRanges: function () { var q = rg(); return q ? [new g.StaticRange({ startContainer: q[0], startOffset: q[1], endContainer: q[2], endOffset: q[3] })] : []; }
  });
  hide(g, 'getSelection', function getSelection() { return S; }); hide(doc, 'getSelection', g.getSelection);
  hide(doc, 'caretRangeFromPoint', function (x, y) { var p = PU(x, y); return p ? hacer(p[0], p[1], p[0], p[1]) : null; });
  hide(doc, 'caretPositionFromPoint', function (x, y) { var p = PU(x, y); return p ? { offsetNode: p[0], offset: p[1], getClientRect: function () { return union(rects(hacer(p[0], p[1], p[0], p[1]))); } } : null; });

  // ------------------------------------------------------------ que es editable, que es un bloque
  function editable(n) { for (var h = null; n; n = n.parentNode) if (n.nodeType == 1 && n.hasAttribute && n.hasAttribute('contenteditable')) { if (n.getAttribute('contenteditable').toLowerCase() == 'false') return h; h = n; } return h; }
  var EN = /^(inline|inline-block|inline-flex|inline-grid|inline-table|contents|ruby|none)$/, BL = /^(ADDRESS|ARTICLE|ASIDE|BLOCKQUOTE|CENTER|DD|DETAILS|DIV|DL|DT|FIELDSET|FIGCAPTION|FIGURE|FOOTER|FORM|H[1-6]|HEADER|HR|LI|MAIN|NAV|OL|P|PRE|SECTION|TABLE|TBODY|TD|TFOOT|TH|THEAD|TR|UL)$/;
  function bloque(n) { return n.nodeType == 1 && (BL.test(n.tagName) || (n.isConnected && !EN.test(g.getComputedStyle(n).display) && n.tagName != 'BR')); }
  function suBloque(n, h) { while (n && n !== h && !bloque(n)) n = n.parentNode; return n || h; }
  function guarda(n) { var e = n.nodeType == 1 ? n : n.parentNode; return !!e && /pre|break-spaces/.test(g.getComputedStyle(e).whiteSpace); }
  var atomo = function (n) { return n.nodeType == 1 && (/^(IMG|BR|HR|INPUT|BUTTON|SELECT|TEXTAREA|VIDEO|AUDIO|CANVAS|IFRAME|OBJECT|EMBED|SVG)$/i.test(n.tagName) || n.getAttribute('contenteditable') == 'false'); };
  function visible(r) { var s = '', ub = null; recorre(r, function (n, i, j) { var b = suBloque(n, null), t = n.nodeType == 3 ? TX(n, 2, i, j - i) : n.tagName == 'BR' ? '\n' : ''; if (n.nodeType == 3 && !guarda(n)) { t = t.replace(/[ \t\r\n\f]+/g, ' '); if (t == ' ' && (!n.previousSibling || bloque(n.previousSibling)) && (!n.nextSibling || bloque(n.nextSibling))) return; } if (n.nodeType == 1 && n.tagName != 'BR') return; if (ub && b !== ub && t) s = s.replace(/ $/, '') + (/^P$/.test(ub.tagName) || /^P$/.test(b.tagName) ? '\n\n' : s.slice(-1) == '\n' ? '' : '\n'); if (t) ub = b; s += t; }); return s; }
  // hojas (textos y cosas enteras) una detras de otra dentro de h
  function hoja(n, d, h) { for (;;) { while (n && n !== h && !(d > 0 ? n.nextSibling : n.previousSibling)) n = n.parentNode; if (!n || n === h) return null; n = d > 0 ? n.nextSibling : n.previousSibling; while (!atomo(n) && (d > 0 ? n.firstChild : n.lastChild)) n = d > 0 ? n.firstChild : n.lastChild; if (n.nodeType == 3 || atomo(n) || (n.nodeType == 1 && bloque(n))) return n; } }
  var fondo = function (n, d) { while (!atomo(n) && (d > 0 ? n.firstChild : n.lastChild)) n = d > 0 ? n.firstChild : n.lastChild; return n; };
  function junto(n, o, d, h) { if (n.nodeType == 3) return hoja(n, d, h); var c = HI(n, d > 0 ? o : o - 1); return o == 0 && d < 0 ? hoja(n, -1, h) : c ? fondo(c, d) : hoja(n.lastChild && d > 0 ? n.lastChild : n, d, h); }   // la hoja que hay a ese lado de (n, o)
  var COMB = /[\u0300-\u036f\u1ab0-\u1aff\u20d0-\u20ff\ufe00-\ufe0f\u200d]/;
  function letra(s, o, d) { var i = o; if (d > 0) { i++; var c = s.charCodeAt(o); if (c >= 0xD800 && c < 0xDC00 && i < s.length) i++; while (i < s.length && (COMB.test(s[i]) || s.charCodeAt(i - 1) == 0x200D || (s.charCodeAt(i) == 0xD83C && s.charCodeAt(i + 1) >= 0xDFFB))) i += s.charCodeAt(i) >= 0xD800 && s.charCodeAt(i) < 0xDC00 ? 2 : 1; return Math.min(i, s.length); } i--; while (i > 0 && (COMB.test(s[i]) || s.charCodeAt(i - 1) == 0x200D || (s.charCodeAt(i) >= 0xDC00 && s.charCodeAt(i) < 0xE000 && s.charCodeAt(i - 1) >= 0xD800 && s.charCodeAt(i - 1) < 0xDC00) || (s.charCodeAt(i) == 0xD83C && s.charCodeAt(i + 1) >= 0xDFFB))) i--; return i; }
  var BLA = /[ \t\r\n\f]/, PAL = /[\p{L}\p{N}_]/u;
  // la siguiente posicion del cursor. ent: { bloque: true } si al llegar ha cambiado de linea sin pasar por ninguna letra
  function paso(n, o, d, h, ent) {
    if (n.nodeType == 3) { var s = n.data, pre = guarda(n), i = o; while (d > 0 ? i < s.length : i > 0) { var j = letra(s, i, d), c = s[d > 0 ? i : j]; if (!pre && BLA.test(c)) { var k = i; while ((d > 0 ? k < s.length : k > 0) && BLA.test(s[d > 0 ? k : k - 1])) k += d; if ((d > 0 ? k == s.length : k == 0) && enBorde(n, d, h)) { i = k; break; } j = k; } return [n, j]; } }
    var q = junto(n, o, d, h), b0 = suBloque(n, h); for (; q; q = hoja(q, d, h)) {
      var b = q.nodeType == 1 && bloque(q) && !atomo(q) ? q : suBloque(q, h), otro = b !== b0;
      if (q.nodeType == 3) { var t = q.data; if (!t || (!guarda(q) && !/[^ \t\r\n\f]/.test(t) && (otro || enBorde(q, d, h)))) continue; if (otro) { if (ent) ent.bloque = true; var e = d > 0 ? 0 : t.length; if (!guarda(q)) while (BLA.test(t[d > 0 ? e : e - 1])) e += d; return [q, e]; } var z = paso(q, d > 0 ? 0 : t.length, d, h, ent); return z; }
      var p = q.parentNode, x = sitio(q); if (q.tagName == 'BR') { if (otro) { if (ent) ent.bloque = true; return [p, x]; } var sg = junto(p, d > 0 ? x + 1 : x, d, h), sb = sg && (sg.nodeType == 1 && bloque(sg) && !atomo(sg) ? sg : suBloque(sg, h)); if (ent) ent.br = q; if (d > 0 && (!sg || sb !== b)) { b0 = b; continue; } if (d > 0 && sg.nodeType == 3) return [sg, 0]; return [p, d > 0 ? x + 1 : x]; }
      if (atomo(q)) { if (otro) { if (ent) ent.bloque = true; return [p, d > 0 ? x : x + 1]; } if (ent) ent.cosa = q; return [p, d > 0 ? x + 1 : x]; }
      if (q.nodeType == 1 && otro) { if (ent) ent.bloque = true; return [q, 0]; }
    }
    return null;
  }
  function enBorde(n, d, h) { var q = hoja(n, d, h); if (!q) return true; return (q.nodeType == 1 && bloque(q) && !atomo(q) ? q : suBloque(q, h)) !== suBloque(n, h) || q.tagName == 'BR'; }
  function pasoPal(n, o, d, h) { var a = [n, o], visto = 0, b0 = suBloque(n, h); for (var k = 0; k < 5000; k++) { var e = {}, q = paso(a[0], a[1], d, h, e); if (!q) return a; if (e.bloque || e.br) return visto ? a : q; var m = d > 0 ? a : q, c = q[0].nodeType == 3 ? q[0] === a[0] ? q[0].data[Math.min(a[1], q[1])] : d > 0 ? q[0].data[q[1] - 1] : q[0].data[q[1]] : ' ', es = PAL.test(c || ' '); if (es) visto = 1; else if (visto) return a; a = q; } return a; }

  // ------------------------------------------------------------ mover el cursor
  var metaX = null;
  function mueve(d, gr, ext) {
    var q = SG(); if (!q) return false; var n = q[2], o = q[3], h = editable(n) || doc.body, r = null, vert = /^line$|^paragraph$/.test(gr);
    if (!ext && !(q[0] === q[2] && q[1] === q[3]) && /^(character|word)$/.test(gr)) { var v = rg(); r = d < 0 ? [v[0], v[1]] : [v[2], v[3]]; if (gr == 'character') { metaX = null; pon(r[0], r[1], r[0], r[1]); alaVista(); return true; } n = r[0]; o = r[1]; r = null; }
    if (gr == 'character') r = paso(n, o, d, h); else if (gr == 'word') r = pasoPal(n, o, d, h);
    else if (/boundary$/.test(gr)) { if (/^document/.test(gr)) r = d < 0 ? primera(h) : ultima(h); else { var c = MI(n, o); if (c.length) r = PU(d < 0 ? -100000 : 100000, c[1] + c[3] / 2, h); } }
    else if (vert) { var c0 = MI(n, o); if (c0.length) { if (metaX === null) metaX = c0[0]; var y = c0[1] + c0[3] / 2, paso1 = Math.max(4, c0[3] / 2); for (var k = 1; k < 80 && !r; k++) { var p = PU(metaX, y + d * paso1 * k, h), z = p && MI(p[0], p[1]); if (z && z.length && (d > 0 ? z[1] > c0[1] + c0[3] / 3 : z[1] < c0[1] - z[3] / 3)) r = p; } if (!r) r = PU(d < 0 ? -100000 : 100000, y, h); } }
    if (!vert) metaX = null; if (!r) return true; if (ext) pon(q[0], q[1], r[0], r[1]); else pon(r[0], r[1], r[0], r[1]); alaVista(); return true;
  }
  function primera(h) { var a = fondo(h, 1); return a.nodeType == 3 ? [a, guarda(a) ? 0 : Math.max(0, a.data.search(/[^ \t\r\n\f]/))] : atomo(a) ? [a.parentNode, sitio(a)] : [a, 0]; }
  function ultima(h) { var a = fondo(h, -1); return a.nodeType == 3 ? [a, guarda(a) ? a.length : a.data.replace(/[ \t\r\n\f]+$/, '').length] : atomo(a) ? [a.parentNode, sitio(a) + (a.tagName == 'BR' ? 0 : 1)] : [a, 0]; }
  function alaVista() { var q = SG(), c = q && MI(q[2], q[3]); if (!c || !c.length) return; for (var e = q[2].nodeType == 1 ? q[2] : q[2].parentNode; e && e !== doc.body && e.nodeType == 1; e = e.parentNode) if (e.scrollHeight > e.clientHeight + 1 && /auto|scroll|hidden/.test(g.getComputedStyle(e).overflowY)) { var b = e.getBoundingClientRect(), y = c[1], f = y + c[3]; if (y < b.top) e.scrollTop -= b.top - y + 2; else if (f > b.bottom) e.scrollTop += f - b.bottom + 2; c = MI(q[2], q[3]); if (!c.length) return; } if (c[1] < 0 || c[1] + c[3] > g.innerHeight) g.scrollBy(0, c[1] < 0 ? c[1] - 20 : c[1] + c[3] - g.innerHeight + 20); }

  // ------------------------------------------------------------ cambios
  var cur = function () { var q = rg(); return q && [q[0], q[1]]; }, en = function (p) { pon(p[0], p[1], p[0], p[1]); };
  var vacio = function (b) { return !b.querySelector('img,br,hr,input,video,canvas,svg,table,li,[contenteditable="false"]') && !/[^ \t\r\n\f]/.test(b.textContent); };
  var hueco = function (b) { return !b.querySelector('img,hr,input,video,canvas,svg,table,li,br~br,[contenteditable="false"]') && !/[^ \t\r\n\f]/.test(b.textContent); };   // vacio, o solo con su <br>
  function suelda(p) { var n = p[0]; if (n.nodeType == 3 && n.nextSibling && n.nextSibling.nodeType == 3) { var x = n.nextSibling, q = SG(); n.appendData(x.data); n.parentNode.removeChild(x); if (q) en(p); } }
  function rellena(b, h) { if (b && b !== h && b.isConnected && vacio(b)) { while (b.firstChild) b.removeChild(b.firstChild); b.appendChild(doc.createElement('br')); return [b, 0]; } return null; }
  function limpia(n, h) { while (n && n !== h && n.nodeType == 1 && !bloque(n) && !atomo(n) && !n.textContent && !n.querySelector('img,br,input')) { var p = n.parentNode; p.removeChild(n); n = p; } }
  function borra(h) {                                                          // lo seleccionado; une los dos bloques de los extremos
    var q = rg(); if (!q || (q[0] === q[2] && q[1] === q[3])) return false;
    var a = suBloque(q[0], h), b = suBloque(q[2], h), r = hacer(q[0], q[1], q[2], q[3]), t = q[0].nodeType == 3; if (!t && q[0] === h && HI(h, q[1]) && bloque(HI(h, q[1]))) { var pr = fondo(HI(h, q[1]), 1); a = suBloque(pr.nodeType == 3 || atomo(pr) ? pr.parentNode : pr, h); if (a === h) a = HI(h, q[1]); r.setStart(a, 0); q = [a, 0, q[2], q[3]]; if (b === h) b = a; }
    r.deleteContents(); var p = [q[0], q[1]]; if (!q[0].isConnected) p = [r.startContainer, r.startOffset];
    if (a !== b && a.isConnected && b.isConnected && b !== h && !b.contains(a)) une(a, b, h); if (a !== h) p = rellena(a, h) || p; en(p); suelda(p); limpia(q[0].nodeType == 1 ? q[0] : q[0].parentNode, h); return true;
  }
  function une(a, b, h) { var u = a.lastChild; if (u && u.tagName == 'BR' && !vacio(b)) a.removeChild(u); if (hueco(b)) while (b.firstChild) b.removeChild(b.firstChild); var x; while ((x = b.firstChild) && !(bloque(x) && a !== h && !/^(LI|TD|TH|DIV|BLOCKQUOTE)$/.test(a.tagName))) a.appendChild(x); while (b && b !== h && !b.firstChild && !b.contains(a)) { x = b.parentNode; x.removeChild(b); b = x; } }
  function atras(d, h, palabra) {
    if (borra(h)) return; var p = cur(), e = {}, q = palabra ? pasoPal(p[0], p[1], d, h) : paso(p[0], p[1], d, h, e); if (palabra && q && suBloque(q[0], h) !== suBloque(p[0], h)) e.bloque = true;
    if (!q || (q[0] === p[0] && q[1] === p[1])) { if (d < 0) { var b0 = suBloque(p[0], h); if (b0 !== h && /^(LI|H[1-6]|BLOCKQUOTE|PRE)$/.test(b0.tagName)) { if (b0.tagName == 'LI') sangra(-1, h); else cambia(b0, 'div'); } } return; }
    if (e.br && !e.bloque && d < 0) { var pb = e.br.parentNode; pb.removeChild(e.br); if (pb.isConnected) rellena(suBloque(pb, h), h); return; }
    if (e.cosa) { var pc = e.cosa.parentNode; pc.removeChild(e.cosa); var rb = rellena(suBloque(pc, h), h); if (rb) en(rb); return; }
    if (e.bloque) { var a = suBloque(p[0], h), b = suBloque(q[0], h); if (d > 0) { var t = a; a = b; b = t; } else if (a.tagName == 'LI' && a.parentNode.firstElementChild === a) { sangra(-1, h); return; } /* a: el de detras; b: el de delante */
      if (b === a || a === h) return; if (hueco(b) && b !== h && !hueco(a)) { b.parentNode.removeChild(b); return; } var bi = d < 0 ? q : p, ref = b === h ? a : null, u; if (b === h) { while ((u = a.firstChild)) h.insertBefore(u, a); h.removeChild(a); } else une(b, a, h); if (bi[0].isConnected) { en(bi); suelda(bi); } return; }
    var r = d < 0 ? hacer(q[0], q[1], p[0], p[1]) : hacer(p[0], p[1], q[0], q[1]); r.deleteContents(); var b1 = suBloque(p[0], h), f = b1 !== h ? rellena(b1, h) : null, c = [r.startContainer, r.startOffset]; en(f || c);
    if (!f && c[0].nodeType == 3) { var s = c[0].data; if (!guarda(c[0])) { if (c[1] == s.length && s[c[1] - 1] == ' ' && enBorde(c[0], 1, h)) TX(c[0], 0, c[1] - 1, 1, '\u00a0'); else if (c[1] == 0 && s[0] == ' ' && enBorde(c[0], -1, h)) TX(c[0], 0, 0, 1, '\u00a0'); } if (!c[0].length) { var pp = c[0].parentNode, i = sitio(c[0]); pp.removeChild(c[0]); en([pp, i]); limpia(pp, h); } }
  }
  function mete(s, h) {                                                        // texto de una linea en el cursor
    borra(h); var p = cur(), n = p[0], o = p[1]; if (!s) return;
    if (n.nodeType != 3) { var a = HI(n, o - 1), b = HI(n, o); if (o && a && a.nodeType == 3) { n = a; o = a.length; } else if (b && b.nodeType == 3) { n = b; o = 0; } else { var t = doc.createTextNode(''); n.insertBefore(t, b); if (b && b.tagName == 'BR' && enBorde(b, 1, h)) n.removeChild(b); n = t; o = 0; } }
    if (!guarda(n)) { var d = n.data, izq = o ? d[o - 1] : '', der = d[o] || ''; if (s[0] == ' ' && (!izq || BLA.test(izq))) s = '\u00a0' + s.slice(1); if (s.slice(-1) == ' ' && (!der || BLA.test(der))) s = s.slice(0, -1) + '\u00a0'; s = s.replace(/ {2}/g, ' \u00a0'); if (izq == '\u00a0' && o > 1 && !/[ \u00a0]/.test(d[o - 2]) && !/^[ \u00a0]/.test(s)) TX(n, 0, o - 1, 1, ' '); }
    TX(n, 0, o, 0, s); en([n, o + s.length]);
    if (estilo) { var es = estilo; estilo = null; pon(n, o, n, o + s.length); for (var k in es) if (tiene(k) != es[k]) formato(k); var q = rg(); en([q[2], q[3]]); }
  }
  function parte(h) {                                                          // Intro
    borra(h); var p = cur(), b = suBloque(p[0], h), nuevo; if (/^(TD|TH)$/.test(b.tagName)) return salta(h);
    if (b === h) { var r0 = doc.createRange(), fin = null; for (var x = p[0] === h ? HI(h, p[1]) : (function (y) { while (y.parentNode !== h) y = y.parentNode; return y.nextSibling; })(p[0]); x; x = x.nextSibling) if (bloque(x) || x.tagName == 'BR') { fin = x; break; } r0.setStart(p[0], p[1]); if (fin) r0.setEndBefore(fin); else r0.setEnd(h, largo(h)); var f0 = r0.extractContents(), bajo = r0.startContainer; while (bajo !== h && bajo.parentNode !== h) bajo = bajo.parentNode; nuevo = doc.createElement('div'); nuevo.appendChild(f0); var antes = bajo === h ? HI(h, r0.startOffset) : bajo.nextSibling; if (antes && antes.tagName == 'BR') { var sg = antes.nextSibling; h.removeChild(antes); antes = sg; } h.insertBefore(nuevo, antes); if (!nuevo.previousSibling || vacio0(nuevo.previousSibling)) { var d0 = doc.createElement('div'); d0.appendChild(doc.createElement('br')); h.insertBefore(d0, nuevo); } en(rellena(nuevo, h) || primera(nuevo)); return; }
    if (b.tagName == 'LI' && vacio(b.lastChild && b.lastChild.tagName == 'BR' ? sinBr(b) : b)) { sangra(-1, h); return; }
    var r = hacer(p[0], p[1], b, largo(b)), f = r.extractContents(); nuevo = b.cloneNode(false); nuevo.removeAttribute('id'); if (/^H[1-6]$/.test(b.tagName) && !f.textContent) nuevo = doc.createElement(sep); nuevo.appendChild(f); b.parentNode.insertBefore(nuevo, b.nextSibling); rellena(b, h); var u = b.lastChild; en(rellena(nuevo, h) || primera(nuevo));
  }
  var vacio0 = function (n) { return n.nodeType == 3 ? !n.length : false; }, sinBr = function (b) { var c = b.cloneNode(true); c.removeChild(c.lastChild); return c; }, sep = 'div';
  function salta(h) { borra(h); var p = cur(), r = hacer(p[0], p[1], p[0], p[1]); if (guarda(p[0]) && /plaintext/.test(h.getAttribute('contenteditable'))) return mete('\n', h); var b = doc.createElement('br'); r.insertNode(b); if (b.nextSibling && b.nextSibling.nodeType == 3 && !b.nextSibling.length) b.parentNode.removeChild(b.nextSibling); if (enBorde(b, 1, h) && !(b.nextSibling && b.nextSibling.tagName == 'BR')) b.parentNode.insertBefore(doc.createElement('br'), b.nextSibling); en([b.parentNode, sitio(b) + 1]); }
  function cambia(b, t) { var n = doc.createElement(t), q = SG(); while (b.firstChild) n.appendChild(b.firstChild); b.parentNode.replaceChild(n, b); if (q) { var f = function (x) { return x === b ? n : x; }; pon(f(q[0]), Math.min(q[1], largo(f(q[0]))), f(q[2]), Math.min(q[3], largo(f(q[2])))); } return n; }
  function bloques(h) { var q = rg(), l = []; if (!q) return l; var r = hacer(q[0], q[1], q[2], q[3]); if (r.collapsed) return [suBloque(q[0], h)]; recorre(r, function (n) { var b = suBloque(n, h); if (l.indexOf(b) < 0) l.push(b); }); return l.length ? l : [suBloque(q[0], h)]; }
  function envuelveSuelto(h) { var p = cur(), n = p[0] === h ? HI(h, p[1]) || h.lastChild : p[0]; if (!n) { var d1 = doc.createElement(sep); d1.appendChild(doc.createElement('br')); h.appendChild(d1); en([d1, 0]); return d1; } while (n.parentNode !== h) n = n.parentNode; var a = n; while (a.previousSibling && !bloque(a.previousSibling) && a.previousSibling.tagName != 'BR') a = a.previousSibling; var d = doc.createElement(sep), q = SG(); h.insertBefore(d, a); while (a && !bloque(a)) { var s = a.nextSibling, br = a.tagName == 'BR'; if (br) h.removeChild(a); else d.appendChild(a); a = s; if (br) break; } if (q[0] === h) en(primera(d)); return d; }
  function listaPon(t, h) { var l = bloques(h).map(function (b) { return b === h ? envuelveSuelto(h) : b; }), pr = l[0] && l[0].closest('li'), li = pr && h.contains(pr) && pr.parentNode; if (li && li.tagName == t.toUpperCase()) { sangra(-1, h); return; } if (li) { cambia(li, t); return; } var q = SG(), u = doc.createElement(t); l[0].parentNode.insertBefore(u, l[0]); l.forEach(function (b) { var i = doc.createElement('li'); while (b.firstChild) i.appendChild(b.firstChild); b.parentNode.removeChild(b); u.appendChild(i); if (!i.firstChild) i.appendChild(doc.createElement('br')); }); if (q && q[0].isConnected && q[2].isConnected) pon(q[0], q[1], q[2], q[3]); else en(ultima(u)); }
  function sangra(d, h) { bloques(h).forEach(function (b) { var li = b.closest('li'), q = SG(); if (li && h.contains(li)) { var u = li.parentNode; if (d > 0) { var a = li.previousElementSibling; if (!a) return; var s = a.lastElementChild && /^(UL|OL)$/.test(a.lastElementChild.tagName) ? a.lastElementChild : a.appendChild(doc.createElement(u.tagName)); s.appendChild(li); } else { var des = null, x; if (li.nextSibling) { des = u.cloneNode(false); while ((x = li.nextSibling)) des.appendChild(x); } var ab = u.parentNode, sup = /^(UL|OL)$/.test(ab.tagName) ? ab : ab.tagName == 'LI' ? ab : null, nu = li, refer = sup && sup.tagName == 'LI' ? sup : u; if (!sup) { nu = doc.createElement(sep); while (li.firstChild) nu.appendChild(li.firstChild); u.removeChild(li); } refer.parentNode.insertBefore(nu, refer.nextSibling); if (des && des.firstElementChild) nu.parentNode.insertBefore(des, nu.nextSibling); if (!u.firstElementChild) u.parentNode.removeChild(u); if (!nu.firstChild) nu.appendChild(doc.createElement('br')); } if (q && q[0].isConnected && q[2].isConnected) pon(q[0], q[1], q[2], q[3]); else en(primera(nu || li)); } else if (d > 0) { if (b === h) b = envuelveSuelto(h); var c = doc.createElement('blockquote'); c.style.margin = '0 0 0 40px'; c.style.border = 'none'; c.style.padding = '0px'; b.parentNode.insertBefore(c, b); c.appendChild(b); } else { var bq = b.closest('blockquote'); if (bq && h.contains(bq) && bq !== h) { while (bq.firstChild) bq.parentNode.insertBefore(bq.firstChild, bq); bq.parentNode.removeChild(bq); } } if (q && q[0].isConnected && q[2].isConnected) pon(q[0], q[1], q[2], q[3]); }); }

  // ------------------------------------------------------------ negrita, enlaces, colores
  var F = { bold: ['b', 'B,STRONG', 'fontWeight', /bold|[6-9]00/], italic: ['i', 'I,EM', 'fontStyle', /italic|oblique/], underline: ['u', 'U', 'textDecorationLine', /underline/], strikeThrough: ['strike', 'S,STRIKE,DEL', 'textDecorationLine', /line-through/], subscript: ['sub', 'SUB', 'verticalAlign', /sub/], superscript: ['sup', 'SUP', 'verticalAlign', /super/] }, estilo = null;
  function conEstilo(n, k) { var f = F[k]; for (var e = n.nodeType == 1 ? n : n.parentNode; e && e.nodeType == 1; e = e.parentNode) { if (f[3].test(g.getComputedStyle(e)[f[2]])) return true; if (!/^(textDecorationLine|verticalAlign)$/.test(f[2])) return false; if (editable(e) === e) return false; } return false; }
  function textos(h) { var q = rg(), l = []; if (!q) return l; recorre(hacer(q[0], q[1], q[2], q[3]), function (n, a, b) { if (n.nodeType == 3 && b > a && (guarda(n) || /[^ \t\r\n\f]/.test(n.data) || !enBorde(n, 1, h))) l.push([n, a, b]); }); return l; }
  function tiene(k) { var q = rg(); if (!q) return false; if (q[0] === q[2] && q[1] === q[3]) return estilo && k in estilo ? estilo[k] : conEstilo(q[0], k); var t = textos(editable(q[0]) || doc.body); return t.length > 0 && t.every(function (x) { return conEstilo(x[0], k); }); }
  function trozos(h) { return textos(h).map(function (x) { var n = x[0]; if (x[2] < n.length) n.splitText(x[2]); if (x[1] > 0) n = n.splitText(x[1]); return n; }); }
  var vuelve = function (l) { if (l.length) { var a = l[0], b = l[l.length - 1]; pon(a, 0, b, b.length); } };
  function sube(n, e) { var p = e.parentNode; if (n.parentNode !== e) { var m = n; while (m.parentNode !== e) m = m.parentNode; n = m; } var d = e.cloneNode(false), x; while ((x = n.nextSibling)) d.appendChild(x); p.insertBefore(n, e.nextSibling); if (d.firstChild) p.insertBefore(d, n.nextSibling); if (!e.firstChild) p.removeChild(e); return n; }
  function formato(k) {
    var h = editable(cur()[0]), q = rg(), on = tiene(k), f = F[k]; if (q[0] === q[2] && q[1] === q[3]) { estilo = estilo || {}; estilo[k] = !on; return; } var l = trozos(h);
    l.forEach(function (n) { if (!on) { if (conEstilo(n, k)) return; var e = doc.createElement(f[0]), a = n.previousSibling; if (a && a.nodeType == 1 && a.tagName == e.tagName && !a.attributes.length) { a.appendChild(n); return; } n.parentNode.insertBefore(e, n); e.appendChild(n); return; }
      for (var i = 0; i < 20; i++) { var c = n.parentNode.closest(f[1].toLowerCase()); if (c && h.contains(c) && c !== h) { var m = sube(n, c); if (m !== n && m.nodeType == 1) { } continue; } break; }
      for (var s = n.parentNode; s && s !== h && s.nodeType == 1; s = s.parentNode) if (s.style && f[3].test(s.style[f[2]])) s.style[f[2]] = '';
      if (conEstilo(n, k)) { var o = doc.createElement('span'); o.style[f[2]] = k == 'bold' ? 'normal' : k == 'italic' ? 'normal' : 'none'; n.parentNode.insertBefore(o, n); o.appendChild(n); } }); vuelve(l);
  }
  function estiloDe(h, p, v) { var l = trozos(h); l.forEach(function (n) { var e = n.parentNode; if (e.tagName == 'SPAN' && e.childNodes.length == 1 && e !== h) { e.style[p] = v; return; } e = doc.createElement('span'); e.style[p] = v; n.parentNode.insertBefore(e, n); e.appendChild(n); }); vuelve(l); }
  function meteHtml(s, h) { borra(h); var p = cur(), r = hacer(p[0], p[1], p[0], p[1]), f = r.createContextualFragment(s), u = f.lastChild; if (!u) return; var b = suBloque(p[0], h), blq = Array.prototype.some.call(f.childNodes, bloque); if (blq && b !== h && !/^(LI|TD|TH)$/.test(b.tagName)) { var c = hacer(p[0], p[1], b, largo(b)).extractContents(), z = b.cloneNode(false); z.appendChild(c); b.parentNode.insertBefore(f, b.nextSibling); if (!vacio(z)) u.parentNode.insertBefore(z, u.nextSibling); if (vacio(b)) b.parentNode.removeChild(b); } else { var hb = p[0].nodeType == 1 && HI(p[0], p[1]); r.insertNode(f); if (hb && hb.tagName == 'BR' && !hb.nextSibling) hb.parentNode.removeChild(hb); } en(u.nodeType == 3 ? [u, u.length] : atomo(u) ? [u.parentNode, sitio(u) + 1] : ultima(u)); }

  // ------------------------------------------------------------ deshacer
  var H = new WeakMap(), haciendo = 0;
  var camino = function (n, h) { var l = []; while (n !== h) { l.unshift(sitio(n)); n = n.parentNode; if (!n) return null; } return l; }, llega = function (l, h) { var n = h; l.forEach(function (i) { n = (n && HI(n, i)) || n; }); return n; };
  function foto(h) { var q = SG(), v = { h: h.innerHTML }; if (q && h.contains(q[0]) && h.contains(q[2])) v.s = [camino(q[0], h), q[1], camino(q[2], h), q[3]]; return v; }
  function repon(h, v) { h.innerHTML = v.h; if (v.s) { var a = llega(v.s[0], h), b = llega(v.s[2], h); pon(a, Math.min(v.s[1], largo(a)), b, Math.min(v.s[3], largo(b))); } }
  function apunta(h, tipo) { var p = H.get(h); if (!p) H.set(h, p = { a: [], d: [], t: 0, k: '' }); var t = Date.now(), k = /^insertText$|^deleteContentBackward$/.test(tipo) ? tipo : ''; p.d = []; if (k && p.k == k && t - p.t < 1500) { p.t = t; return; } p.t = t; p.k = k; p.a.push(foto(h)); if (p.a.length > 100) p.a.shift(); }
  function deshaz(h, d) { var p = H.get(h), a = p && (d < 0 ? p.a : p.d); if (!a || !a.length) return false; (d < 0 ? p.d : p.a).push(foto(h)); p.k = ''; repon(h, a.pop()); return true; }

  // ------------------------------------------------------------ una orden: beforeinput, el cambio, input
  function DT(txt, html) { var m = {}; if (txt !== U && txt !== null) m['text/plain'] = String(txt); if (html) m['text/html'] = html; var k = function (t) { t = String(t).toLowerCase(); return t == 'text' ? 'text/plain' : t == 'url' ? 'text/uri-list' : t; }; var o = Object.create(g.DataTransfer && g.DataTransfer.prototype || Object.prototype); met(o, { getData: function (t) { return m[k(t)] || ''; }, setData: function (t, v) { m[k(t)] = String(v); }, clearData: function (t) { if (t) delete m[k(t)]; else m = {}; }, setDragImage: function () {} }); get(o, 'types', function () { return Object.keys(m); }); get(o, 'items', function () { var l = Object.keys(m).map(function (t) { return { kind: 'string', type: t, getAsString: function (f) { var v = m[t]; setTimeout(function () { f(v); }, 0); }, getAsFile: function () { return null; } }; }); l.add = function (v, t) { m[k(t)] = String(v); }; l.clear = function () { m = {}; }; return l; }); o.files = []; o.files.item = function () { return null; }; o.dropEffect = 'none'; o.effectAllowed = 'uninitialized'; return o; }
  hide(g, 'DataTransfer', function DataTransfer() { return DT(); }); g.DataTransfer.prototype = Object.create(Object.prototype, { constructor: { value: g.DataTransfer, configurable: true, writable: true } }); Object.defineProperty(g.DataTransfer.prototype, Symbol.toStringTag, { value: 'DataTransfer', configurable: true });
  var blancoDe = function (tipo, h) { var q = rg(); if (!q) return []; if (q[0] === q[2] && q[1] === q[3] && /^delete/.test(tipo)) { var d = /Forward/.test(tipo) ? 1 : -1, p = /Word/.test(tipo) ? pasoPal(q[0], q[1], d, h) : paso(q[0], q[1], d, h); if (p) q = d < 0 ? [p[0], p[1], q[2], q[3]] : [q[0], q[1], p[0], p[1]]; } return [new g.StaticRange({ startContainer: q[0], startOffset: q[1], endContainer: q[2], endOffset: q[3] })]; };
  function ev(nombre, h, tipo, dato, dt, can) { var e = new g.InputEvent(nombre, { bubbles: true, cancelable: can, composed: true, data: dato === U ? null : dato, inputType: tipo }); hide(e, '__dt', dt || null); hide(e, '__tr', can ? blancoDe(tipo, h) : []); return h.dispatchEvent(e); }
  met(g.InputEvent.prototype, { getTargetRanges: function getTargetRanges() { return this.__tr || []; } }); get(g.InputEvent.prototype, 'dataTransfer', function () { return this.__dt || null; });
  function ordena(tipo, dato, dt, f) {
    var q = SG(), h = q && editable(q[0]); if (!h) return false; if (haciendo > 8) return true; haciendo++; metaX = null;
    try {
      if (!ev('beforeinput', h, tipo, dt ? null : dato, dt, true)) return true; q = SG(); if (!q || editable(q[0]) !== h) return true;
      if (/^history/.test(tipo)) { if (!deshaz(h, tipo == 'historyUndo' ? -1 : 1)) return true; } else { apunta(h, tipo); f(h); }
      ev('input', h, tipo, dt ? null : dato, dt, false); alaVista();
    } finally { haciendo--; } return true;
  }
  function pega(txt, h) { var l = String(txt).replace(/\r\n?/g, '\n').split('\n'), pre = guarda(cur()[0]) && /plaintext/.test(h.getAttribute('contenteditable')); if (pre) return mete(l.join('\n'), h); l.forEach(function (s, i) { if (i) parte(h); if (s) mete(s, h); }); }
  function tecla(k, txt, m) {
    var may = m & 1, ctl = m & 2; if (ctl && txt) { var c = txt.toLowerCase(); if (c.charCodeAt(0) < 32) c = String.fromCharCode(c.charCodeAt(0) + 96); if (c == 'b') return orden('bold'); if (c == 'i') return orden('italic'); if (c == 'u') return orden('underline'); if (c == 'z') return ordena(may ? 'historyRedo' : 'historyUndo'); if (c == 'y') return ordena('historyRedo'); if (c == 'a') { S.selectAllChildren(editable(SG()[0])); return true; } if (k != 8 && k != 127 && k != 4) return false; }
    if (k == 8 || k == 127) return ordena(ctl ? 'deleteWordBackward' : 'deleteContentBackward', null, null, function (h) { atras(-1, h, ctl); }); if (k == 4) return ordena(ctl ? 'deleteWordForward' : 'deleteContentForward', null, null, function (h) { atras(1, h, ctl); });
    if (k == 13 || k == 10) return may ? ordena('insertLineBreak', null, null, salta) : ordena('insertParagraph', null, null, parte);
    if (k == 2 || k == 6) return mueve(k == 2 ? -1 : 1, ctl ? 'word' : 'character', may); if (k == 16 || k == 14) return mueve(k == 16 ? -1 : 1, 'line', may); if (k == 1 || k == 5) return mueve(k == 1 ? -1 : 1, ctl ? 'documentboundary' : 'lineboundary', may);
    if (txt && txt.charCodeAt(0) >= 32 && k != 27 && k != 9) return ordena('insertText', txt, null, function (h) { mete(txt, h); }); return false;
  }
  var portapapeles = function (nombre, dt) { var a = doc.activeElement, q = SG(), t = a && /^(INPUT|TEXTAREA)$/.test(a.tagName) ? a : q ? q[2].nodeType == 1 ? q[2] : q[2].parentNode : a || doc.body, e = new g.ClipboardEvent(nombre, { bubbles: true, cancelable: true, composed: true, clipboardData: dt }); return [t.dispatchEvent(e), t]; };
  hide(g, '__editaEv', function (que, n, k, txt, m) {
    if (que == 0) { ultimo = null; metaX = null; estilo = null; avisa(); return true; }
    if (que == 2) { var d = DT(), r = portapapeles('copy', d); if (!r[0]) return d.getData('text/plain') || U; return U; }
    if (n) { var h = editable(n); if (h && (!SG() || !h.contains(SG()[0]))) en(ultima(h)); }
    if (k == 0x113) { var t = DT(txt), p = portapapeles('paste', t); if (!p[0]) return true; if (/^(INPUT|TEXTAREA)$/.test(p[1].tagName)) return false; return ordena('insertFromPaste', txt, t, function (h) { pega(txt, h); }); }
    if (k == 0x112) { var x = portapapeles('cut', DT()); if (!x[0]) return true; if (/^(INPUT|TEXTAREA)$/.test(x[1].tagName)) return false; return ordena('deleteByCut', null, null, borra); }
    return tecla(k, txt, m);
  });
  doc.addEventListener('focusin', function (e) { var h = editable(e.target); if (!h || h !== e.target) return; queueMicrotask(function () { var q = SG(); if (doc.activeElement === h && (!q || !h.contains(q[0]))) en(primera(h)); }); }, true);

  // ------------------------------------------------------------ execCommand
  function orden(c, v) {
    var q = SG(), h = q && editable(q[0]), k = String(c), tipo = { bold: 'formatBold', italic: 'formatItalic', underline: 'formatUnderline', strikeThrough: 'formatStrikeThrough', subscript: 'formatSubscript', superscript: 'formatSuperscript' };
    for (var j in F) if (j.toLowerCase() == k.toLowerCase()) { if (!h) return false; return ordena(tipo[j], null, null, function () { formato(j); }); }
    k = k.toLowerCase();
    if (k == 'copy' || k == 'cut') { var a = doc.activeElement, tx = '', d = DT(), r = portapapeles(k, d); if (!r[0]) tx = d.getData('text/plain'); else if (a && /^(INPUT|TEXTAREA)$/.test(a.tagName)) { if (a.type != 'password') tx = a.value.slice(a.selectionStart, a.selectionEnd); if (k == 'cut' && tx) a.setRangeText(''); } else { tx = S.toString(); if (k == 'cut' && h) ordena('deleteByCut', null, null, borra); } return tx ? CLIP ? CLIP(tx) : false : false; }
    if (k == 'selectall') { var b = h || doc.body; pon(b, 0, b, largo(b)); return true; } if (k == 'stylewithcss' || k == 'defaultparagraphseparator') { if (k[0] == 'd') sep = /^p$/i.test(v) ? 'p' : 'div'; return true; }
    if (k == 'inserttext' && !h) { var t = doc.activeElement; if (!t || !/^(INPUT|TEXTAREA)$/.test(t.tagName)) return false; t.setRangeText(String(v), t.selectionStart, t.selectionEnd, 'end'); t.dispatchEvent(new g.InputEvent('input', { bubbles: true, data: String(v), inputType: 'insertText' })); return true; }
    if (!h) return false; var M = {
      inserttext: ['insertText', function () { pega(v, h); }], inserthtml: ['insertHTML', function () { meteHtml(String(v), h); }], insertparagraph: ['insertParagraph', parte], insertlinebreak: ['insertLineBreak', salta], delete: ['deleteContentBackward', function () { atras(-1, h); }], forwarddelete: ['deleteContentForward', function () { atras(1, h); }],
      undo: ['historyUndo'], redo: ['historyRedo'], insertunorderedlist: ['insertUnorderedList', function () { listaPon('ul', h); }], insertorderedlist: ['insertOrderedList', function () { listaPon('ol', h); }], indent: ['formatIndent', function () { sangra(1, h); }], outdent: ['formatOutdent', function () { sangra(-1, h); }],
      formatblock: ['formatBlock', function () { var t = String(v).replace(/[<>]/g, ''); bloques(h).forEach(function (b) { if (b === h) b = envuelveSuelto(h); if (b.tagName.toLowerCase() != t.toLowerCase()) cambia(b, t); }); }], insertimage: ['insertImage', function () { var i = doc.createElement('img'); i.src = v; meteHtml(i.outerHTML, h); }], inserthorizontalrule: ['insertHorizontalRule', function () { meteHtml('<hr>', h); }],
      createlink: ['insertLink', function () { var l = trozos(h); l.forEach(function (n) { var e = n.parentNode.closest('a'); if (e) { e.href = v; return; } e = doc.createElement('a'); e.href = v; n.parentNode.insertBefore(e, n); e.appendChild(n); }); vuelve(l); }], unlink: ['', function () { var l = trozos(h); l.forEach(function (n) { var e = n.parentNode.closest('a'); if (e && h.contains(e)) sube(n, e); }); vuelve(l); }],
      removeformat: ['formatRemove', function () { for (var j in F) if (tiene(j)) formato(j); textos(h).forEach(function (x) { for (var e = x[0].parentNode; e && e !== h && !bloque(e); e = e.parentNode) if (e.removeAttribute) e.removeAttribute('style'); }); }], forecolor: ['formatFontColor', function () { estiloDe(h, 'color', v); }], hilitecolor: ['formatBackColor', function () { estiloDe(h, 'backgroundColor', v); }], backcolor: ['formatBackColor', function () { estiloDe(h, 'backgroundColor', v); }],
      fontname: ['formatFontName', function () { estiloDe(h, 'fontFamily', v); }], fontsize: ['', function () { estiloDe(h, 'fontSize', ['', 'x-small', 'small', 'medium', 'large', 'x-large', 'xx-large', 'xxx-large'][+v] || v); }] };
    ['left', 'center', 'right', 'full'].forEach(function (d) { M['justify' + d] = ['formatJustify' + d[0].toUpperCase() + d.slice(1), function () { bloques(h).forEach(function (b) { if (b === h) b = envuelveSuelto(h); b.style.textAlign = d == 'full' ? 'justify' : d; }); }]; });
    var m = M[k]; return m ? ordena(m[0], k == 'inserttext' ? String(v) : null, null, m[1]) : false;
  }
  var SAB = /^(bold|italic|underline|strikethrough|subscript|superscript|copy|cut|selectall|inserttext|inserthtml|insertparagraph|insertlinebreak|delete|forwarddelete|undo|redo|insertunorderedlist|insertorderedlist|indent|outdent|formatblock|insertimage|inserthorizontalrule|createlink|unlink|removeformat|forecolor|hilitecolor|backcolor|fontname|fontsize|justify(left|center|right|full)|stylewithcss|defaultparagraphseparator)$/i;
  met(doc, { execCommand: function execCommand(c, ui, v) { return !!orden(c, v === U || v === null ? '' : v); }, queryCommandSupported: function (c) { return SAB.test(c); }, queryCommandEnabled: function (c) { if (!SAB.test(c)) return false; if (/^(copy|cut)$/i.test(c)) return !S.isCollapsed || /^(INPUT|TEXTAREA)$/.test((doc.activeElement || {}).tagName); var q = SG(); return !!q && !!editable(q[0]) || /^selectall$/i.test(c); },
    queryCommandState: function (c) { for (var j in F) if (j.toLowerCase() == String(c).toLowerCase()) return tiene(j); var q = rg(), b = q && suBloque(q[0], null), l; if (b && /list$/i.test(c)) { l = b.closest('li'); return !!l && l.parentNode.tagName == (/unord/i.test(c) ? 'UL' : 'OL'); } if (b && /^justify/i.test(c)) return new RegExp(String(c).slice(7).replace(/full/i, 'justify'), 'i').test(g.getComputedStyle(b).textAlign); return false; }, queryCommandIndeterm: function () { return false; },
    queryCommandValue: function (c) { var q = rg(); if (!q) return ''; var e = q[0].nodeType == 1 ? q[0] : q[0].parentNode, s = g.getComputedStyle(e); c = String(c).toLowerCase(); return c == 'forecolor' ? s.color : c == 'backcolor' || c == 'hilitecolor' ? s.backgroundColor : c == 'fontname' ? s.fontFamily : c == 'fontsize' ? '3' : c == 'formatblock' ? suBloque(e, null).tagName.toLowerCase() : String(doc.queryCommandState(c)); } });
  get(doc, 'designMode', function () { return doc.documentElement.getAttribute('contenteditable') == 'true' ? 'on' : 'off'; }, function (v) { if (/^on$/i.test(v)) doc.documentElement.setAttribute('contenteditable', 'true'); else doc.documentElement.removeAttribute('contenteditable'); });
  if (CLIP && g.navigator) { var np = function (t) { return CLIP(String(t)) ? Promise.resolve() : Promise.reject(falla('NotAllowedError', 'Write permission denied.')); }; var cb = g.navigator.clipboard || {}; hide(cb, 'writeText', np); hide(cb, 'write', function (l) { var i = l && l[0]; if (!i || !i.getType) return Promise.reject(falla('NotAllowedError')); return i.getType('text/plain').then(function (b) { return b.text ? b.text() : String(b); }).then(np); }); }
})(window);
