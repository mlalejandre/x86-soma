// SOMA_985_CLASES: cada propiedad, en la clase que le toca. Dentro de SOMA casi todas estan juntas en Element o en HTMLElement; las webs miran donde
// esta cada una: `'value' in div` tiene que ser falso (Vue y Preact deciden asi entre propiedad y atributo) y HTMLInputElement.prototype tiene que tener su
// value (hay quien lo envuelve). Se ejecuta al final, cuando ya esta todo puesto. Las listas las saca de Chrome tools/banco_web/clases.py.
(function (g) {
  'use strict';
  var EP = g.Element && g.Element.prototype, HP = g.HTMLElement && g.HTMLElement.prototype; if (!EP || !HP) return;
  var ON = 'onabort onanimationend onanimationiteration onanimationstart onauxclick onbeforeinput onbeforetoggle onblur oncancel oncanplay oncanplaythrough ' +
    'onchange onclick onclose oncontextmenu oncopy oncuechange oncut ondblclick ondrag ondragend ondragenter ondragleave ondragover ondragstart ondrop ' +
    'ondurationchange onemptied onended onerror onfocus onformdata ongotpointercapture oninput oninvalid onkeydown onkeypress onkeyup onload onloadeddata ' +
    'onloadedmetadata onloadstart onlostpointercapture onmousedown onmouseenter onmouseleave onmousemove onmouseout onmouseover onmouseup onpaste onpause ' +
    'onplay onplaying onpointercancel onpointerdown onpointerenter onpointerleave onpointermove onpointerout onpointerover onpointerup onprogress ' +
    'onratechange onreset onresize onscroll onscrollend onsecuritypolicyviolation onseeked onseeking onselect onselectionchange onselectstart onslotchange ' +
    'onstalled onsubmit onsuspend ontimeupdate ontoggle ontransitioncancel ontransitionend ontransitionrun ontransitionstart onvolumechange onwaiting ' +
    'onwheel ';
  var T = [
    'Attr name value',
    'CharacterData data length after before remove replaceWith',
    'Document fonts',
    'Element slot after before remove replaceWith',
    'HTMLAnchorElement download ping rel referrerPolicy text charset name target href origin protocol host hostname port pathname search hash hreflang type toString',
    'HTMLAreaElement alt download ping rel referrerPolicy origin protocol host hostname port pathname search hash target href toString',
    'HTMLBaseElement href target',
    'HTMLBodyElement text bgColor onblur onerror onfocus onload onresize onscroll',
    'HTMLButtonElement disabled form formAction formMethod formTarget name type value willValidate',
    'HTMLCanvasElement captureStream getContext toBlob toDataURL content',
    'HTMLDataElement value',
    'HTMLDataListElement options',
    'HTMLDetailsElement open name',
    'HTMLDivElement align',
    'HTMLElement hidden inert contentEditable isContentEditable offsetParent offsetTop offsetLeft offsetWidth offsetHeight innerText dataset tabIndex style blur focus *',
    'HTMLEmbedElement src type width height align name',
    'HTMLFieldSetElement disabled form name type elements',
    'HTMLFontElement size',
    'HTMLFormElement acceptCharset action autocomplete enctype method name noValidate target rel elements length submit',
    'HTMLFrameElement name src frameBorder contentDocument contentWindow',
    'HTMLFrameSetElement cols rows onblur onerror onfocus onload onresize onscroll',
    'HTMLHRElement align size width',
    'HTMLHeadingElement align',
    'HTMLIFrameElement src name sandbox allowFullscreen width height contentDocument referrerPolicy loading align frameBorder',
    'HTMLImageElement alt src srcset sizes crossOrigin useMap width height naturalWidth naturalHeight complete currentSrc referrerPolicy decoding loading name align border',
    'HTMLInputElement accept alt autocomplete defaultChecked checked disabled form files formAction formMethod formTarget height indeterminate max maxLength min multiple name pattern placeholder readOnly required size src step type defaultValue value width willValidate selectionStart selectionEnd align useMap select',
    'HTMLLIElement value type',
    'HTMLLabelElement form htmlFor',
    'HTMLLegendElement form align',
    'HTMLLinkElement disabled href crossOrigin rel media hreflang type as referrerPolicy sizes charset target integrity',
    'HTMLMapElement name',
    'HTMLMarqueeElement bgColor height loop width start',
    'HTMLMediaElement src currentSrc crossOrigin preload currentTime duration paused playbackRate ended autoplay loop controls volume muted canPlayType captureStream load pause play loading',
    'HTMLMetaElement name httpEquiv content media',
    'HTMLMeterElement value min max',
    'HTMLModElement cite dateTime',
    'HTMLOListElement start type',
    'HTMLObjectElement type name useMap form width height contentDocument contentWindow align border',
    'HTMLOptGroupElement disabled label',
    'HTMLOptionElement disabled form label selected value text index',
    'HTMLOutputElement form name',
    'HTMLParagraphElement align',
    'HTMLParamElement name value type',
    'HTMLPreElement width',
    'HTMLProgressElement value max',
    'HTMLQuoteElement cite',
    'HTMLScriptElement src type noModule charset async defer crossOrigin text referrerPolicy htmlFor integrity textContent innerText',
    'HTMLSelectElement autocomplete disabled form multiple name required size type length selectedOptions selectedIndex value willValidate',
    'HTMLSlotElement name',
    'HTMLSourceElement src type srcset sizes media width height',
    'HTMLStyleElement disabled media type',
    'HTMLTableCaptionElement align',
    'HTMLTableCellElement colSpan rowSpan align height width bgColor scope',
    'HTMLTableColElement span align width',
    'HTMLTableElement align border width bgColor cellPadding cellSpacing',
    'HTMLTableRowElement align bgColor',
    'HTMLTableSectionElement align',
    'HTMLTemplateElement htmlFor',
    'HTMLTextAreaElement autocomplete cols disabled form maxLength name placeholder readOnly required rows wrap type defaultValue value willValidate selectionStart selectionEnd select',
    'HTMLTimeElement dateTime',
    'HTMLTitleElement text',
    'HTMLTrackElement src label',
    'HTMLUListElement type',
    'HTMLVideoElement width height poster',
    'SVGAElement type',
    'SVGElement dataset tabIndex style blur focus *',
    'SVGScriptElement type',
    'SVGStyleElement type',
    'ShadowRoot delegatesFocus'
  ];
  // de objetos que llevan sus valores encima: en la clase, para quien pregunte
  var O = [
    'Blob size type',
    'Clipboard readText() write() writeText()',
    'DataTransfer dropEffect effectAllowed items types files clearData() getData() setData() setDragImage()',
    'File name lastModified',
    'FileReader readyState result',
    'History length scrollRestoration state back() forward() go() pushState() replaceState()',
    'Navigator maxTouchPoints userActivation geolocation doNotTrack permissions hardwareConcurrency cookieEnabled appCodeName appName appVersion platform product productSub userAgent vendor vendorSub language languages onLine webdriver plugins mimeTypes pdfViewerEnabled getGamepads() javaEnabled() sendBeacon() vibrate() mediaSession globalPrivacyControl clipboard deviceMemory getBattery()',
    'Performance timeOrigin clearMarks() clearMeasures() clearResourceTimings() getEntries() getEntriesByName() getEntriesByType() mark() measure() setResourceTimingBufferSize() toJSON() now() timing navigation eventCounts',
    'Permissions query()',
    'Request bodyUsed arrayBuffer() blob() formData() json() text() body bytes()',
    'Response body bodyUsed arrayBuffer() blob() formData() json() text() bytes()',
    'Screen availWidth availHeight width height colorDepth pixelDepth orientation',
    'TextDecoder encoding fatal ignoreBOM',
    'TransformStream readable writable',
    'TreeWalker root whatToShow filter currentNode',
    // SOMA_1039: lo que miran quienes envuelven las propiedades de la casa una por una
    'Event type target currentTarget isTrusted defaultPrevented timeStamp', 'MessageEvent data origin source ports lastEventId', 'CustomEvent detail', 'PromiseRejectionEvent promise reason', 'ErrorEvent message error filename lineno colno',
    'HTMLCollection length', 'NodeList length', 'FileList length', 'CSSRuleList length', 'StyleSheetList length', 'NamedNodeMap length', 'StyleSheet href ownerNode media disabled type title parentStyleSheet', 'Attr ownerElement localName namespaceURI prefix specified',
    'MutationRecord type target addedNodes removedNodes previousSibling nextSibling attributeName attributeNamespace oldValue', 'PerformanceEntry name entryType startTime duration', 'ImageData data width height', 'TextMetrics width', 'MediaError code message',
    'VisualViewport offsetLeft offsetTop pageLeft pageTop width height scale onresize onscroll'
  ];
  var FUERA = 'innerText style dataset offsetWidth offsetHeight offsetTop offsetLeft offsetParent tabIndex hidden contentEditable isContentEditable value checked ' +
    'defaultChecked defaultValue selected selectedIndex options selectedOptions form elements length files indeterminate selectionStart selectionEnd ' +
    'validity willValidate text type labels naturalWidth naturalHeight complete currentSrc contentWindow contentDocument index protocol host hostname port ' +
    'pathname search hash origin reset submit select inert onabort onanimationend onanimationiteration onanimationstart onauxclick onbeforeinput ' +
    'onbeforetoggle onblur oncancel oncanplay oncanplaythrough onchange onclick onclose oncontextmenu oncopy oncuechange oncut ondblclick ondrag ondragend ' +
    'ondragenter ondragleave ondragover ondragstart ondrop ondurationchange onemptied onended onerror onfocus onformdata ongotpointercapture oninput ' +
    'oninvalid onkeydown onkeypress onkeyup onload onloadeddata onloadedmetadata onloadstart onlostpointercapture onmousedown onmouseenter onmouseleave ' +
    'onmousemove onmouseout onmouseover onmouseup onpaste onpause onplay onplaying onpointercancel onpointerdown onpointerenter onpointerleave ' +
    'onpointermove onpointerout onpointerover onpointerup onprogress onratechange onreset onresize onscroll onscrollend onsecuritypolicyviolation onseeked ' +
    'onseeking onselect onselectionchange onselectstart onslotchange onstalled onsubmit onsuspend ontimeupdate ontoggle ontransitioncancel ontransitionend ' +
    'ontransitionrun ontransitionstart onvolumechange onwaiting onwheel click focus blur requestSubmit getContext toDataURL toBlob captureStream ', FUERA2 = 'src href action poster alt name placeholder rel target method htmlFor content charset media width height colSpan rowSpan maxLength min max step ' +
    'pattern accept autocomplete role download async defer disabled readOnly required multiple open noValidate crossOrigin integrity srcset sizes loading ' +
    'decoding referrerPolicy enctype label wrap cols rows size start scope slot useMap httpEquiv controls loop muted autoplay preload frameBorder ' +
    'allowFullscreen sandbox align bgColor border cellPadding cellSpacing noModule as hreflang ping span dateTime cite acceptCharset formAction formMethod ' +
    'formTarget ';
  var tiene = Object.prototype.hasOwnProperty, desc = Object.getOwnPropertyDescriptor;
  var busca = function (o, k) { for (; o; o = Object.getPrototypeOf(o)) { var d = desc(o, k); if (d) return d; } return null; };
  var HIJA = { HTMLMediaElement: 'HTMLVideoElement', CharacterData: 'Text' };
  // el dibujo 2D se prepara la primera vez que alguien lo mira
  if (g.__mkCanvas2d && !g.__cv2d) ['CanvasRenderingContext2D', 'CanvasGradient', 'CanvasPattern'].forEach(function (k) { Object.defineProperty(g, k, { configurable: true, enumerable: false, get: function () { if (!g.__cv2d) g.__cv2d = g.__mkCanvas2d(); return desc(g, k).value; }, set: function (v) { Object.defineProperty(g, k, { value: v, writable: true, configurable: true, enumerable: false }); } }); });
  T.forEach(function (l) {
    var w = l.replace('*', ON.trim()).split(' '), C = g[w[0]], P = C && C.prototype; if (!P) return;
    for (var i = 1; i < w.length; i++) { var k = w[i]; if (tiene.call(P, k)) continue; var d = busca(Object.getPrototypeOf(P), k) || busca(HP, k) || (HIJA[w[0]] && busca(g[HIJA[w[0]]].prototype, k)); if (d) { d.configurable = true; d.enumerable = true; Object.defineProperty(P, k, d); } }
  });
  FUERA.split(' ').forEach(function (k) { if (k) delete EP[k]; }); FUERA2.split(' ').forEach(function (k) { if (k) delete HP[k]; });
  var ya = false, blanda = g.__blanda; delete g.__blanda; O.forEach(function (l) {
    var w = l.split(' '), C = g[w[0]], P = C && C.prototype; if (!P) return;
    w.slice(1).forEach(function (k) {
      var f = k.slice(-2) == '()'; if (f) k = k.slice(0, -2);
      if (tiene.call(P, k)) return; var d = busca(Object.getPrototypeOf(P), k); if (d) return;
      var mal = function () { throw new TypeError('Illegal invocation'); };
      if (f) { Object.defineProperty(P, k, { configurable: true, enumerable: true, writable: true, value: function () { var x = this && this !== P && desc(this, k); return x && typeof x.value == 'function' ? x.value.apply(this, arguments) : mal(); } }); return; }
      Object.defineProperty(P, k, { configurable: true, enumerable: true, get: function () { if (this === P || !(this instanceof C)) mal(); if (ya) return undefined; ya = true; try { return this[k]; } finally { ya = false; } }, set: blanda(function (v) { Object.defineProperty(this, k, { value: v, writable: true, configurable: true, enumerable: true }); }) });
    });
  });
  // y estas, que se preguntan con in ('key' in KeyboardEvent.prototype) y se escriben a menudo: sin funciones, para que hacer un suceso cueste lo mismo
  ['UIEvent view detail which', 'MouseEvent screenX screenY clientX clientY ctrlKey shiftKey altKey metaKey button buttons relatedTarget pageX pageY x y offsetX offsetY movementX movementY', 'WheelEvent deltaX deltaY deltaZ deltaMode',
    'PointerEvent pointerId width height pressure tiltX tiltY tangentialPressure twist pointerType isPrimary', 'KeyboardEvent key code location ctrlKey shiftKey altKey metaKey repeat isComposing charCode keyCode', 'TouchEvent touches targetTouches changedTouches altKey metaKey ctrlKey shiftKey',
    'InputEvent data isComposing inputType', 'CompositionEvent data', 'FocusEvent relatedTarget', 'DragEvent dataTransfer', 'ClipboardEvent clipboardData', 'SubmitEvent submitter', 'HashChangeEvent oldURL newURL', 'PopStateEvent state', 'StorageEvent key oldValue newValue url storageArea',
    'ProgressEvent lengthComputable loaded total', 'AnimationEvent animationName elapsedTime pseudoElement', 'TransitionEvent propertyName elapsedTime pseudoElement', 'PageTransitionEvent persisted', 'ToggleEvent oldState newState', 'BeforeUnloadEvent returnValue'].forEach(function (l) {
    var w = l.split(' '), P = g[w[0]] && g[w[0]].prototype; if (P) w.slice(1).forEach(function (k) { if (!(k in P)) Object.defineProperty(P, k, { value: undefined, writable: true, configurable: true, enumerable: true }); }); });
  // las que solo se podian leer: React escribe defaultValue y defaultChecked; y element.classList = 'a b'
  var pone = function (n, k, f) { var P = g[n] && g[n].prototype, d = P && desc(P, k); if (d && d.get && !d.set) Object.defineProperty(P, k, { get: d.get, set: f, configurable: true, enumerable: true }); };
  pone('HTMLInputElement', 'defaultValue', function (v) { this.setAttribute('value', v); }); pone('HTMLInputElement', 'defaultChecked', function (v) { if (v) this.setAttribute('checked', ''); else this.removeAttribute('checked'); });
  pone('HTMLTextAreaElement', 'defaultValue', function (v) { this.textContent = v; }); pone('Element', 'classList', function (v) { this.className = v; });
  pone('HTMLSelectElement', 'length', function (v) { v = v >>> 0; while (this.options.length > v) this.remove(this.options.length - 1); while (this.options.length < v && v < 100000) this.appendChild(g.document.createElement('option')); });
  // SOMA_1128: document.createEvent da un suceso de su clase, con el init... de esa clase. Los usan bibliotecas que simulan pulsaciones y avisos (fifa.com se quedaba a medias)
  var VS = 'beforeunloadevent:BeforeUnloadEvent compositionevent:CompositionEvent customevent:CustomEvent dragevent:DragEvent event:Event events:Event focusevent:FocusEvent hashchangeevent:HashChangeEvent htmlevents:Event keyboardevent:KeyboardEvent messageevent:MessageEvent mouseevent:MouseEvent mouseevents:MouseEvent storageevent:StorageEvent svgevents:Event textevent:TextEvent uievent:UIEvent uievents:UIEvent', VM = {};
  VS.split(' ').forEach(function (x) { x = x.split(':'); VM[x[0]] = x[1]; });
  Object.defineProperty(g, '__sucesoViejo', { value: function (t) { var C = g[VM[String(t).toLowerCase()]]; if (!C) throw new DOMException("Failed to execute 'createEvent' on 'Document': The provided event type ('" + t + "') is invalid.", 'NotSupportedError'); return new C(''); } });
  var ini = function (n, k, f) { var P = g[n] && g[n].prototype; if (P) Object.defineProperty(P, k, { value: f, writable: true, configurable: true, enumerable: true }); }, nu = function (x) { return x === undefined ? null : x; };
  ini('CustomEvent', 'initCustomEvent', function initCustomEvent(t, b, c, d) { this.initEvent(t, b, c); this.detail = nu(d); });
  ini('UIEvent', 'initUIEvent', function initUIEvent(t, b, c, v, d) { this.initEvent(t, b, c); this.view = v || null; this.detail = d | 0; });
  ini('MouseEvent', 'initMouseEvent', function initMouseEvent(t, b, c, v, d, sx, sy, x, y, ct, al, sh, me, bo, re) { this.initUIEvent(t, b, c, v, d); this.screenX = sx | 0; this.screenY = sy | 0; this.clientX = this.pageX = this.x = x | 0; this.clientY = this.pageY = this.y = y | 0; this.ctrlKey = !!ct; this.altKey = !!al; this.shiftKey = !!sh; this.metaKey = !!me; this.button = bo | 0; this.relatedTarget = re || null; });
  ini('KeyboardEvent', 'initKeyboardEvent', function initKeyboardEvent(t, b, c, v, k, l, ct, al, sh, me) { this.initUIEvent(t, b, c, v, 0); this.location = l | 0; this.ctrlKey = !!ct; this.altKey = !!al; this.shiftKey = !!sh; this.metaKey = !!me; });
  ini('CompositionEvent', 'initCompositionEvent', function initCompositionEvent(t, b, c, v, d) { this.initUIEvent(t, b, c, v, 0); this.data = d === undefined ? '' : String(d); });
  ini('MessageEvent', 'initMessageEvent', function initMessageEvent(t, b, c, d, o, i, s, p) { this.initEvent(t, b, c); this.data = nu(d); this.origin = String(o === undefined ? '' : o); this.lastEventId = String(i === undefined ? '' : i); this.source = s || null; this.ports = p || []; });
  ini('StorageEvent', 'initStorageEvent', function initStorageEvent(t, b, c, k, a, n, u, s) { this.initEvent(t, b, c); this.key = nu(k); this.oldValue = nu(a); this.newValue = nu(n); this.url = String(u === undefined ? '' : u); this.storageArea = s || null; });
  ini('Event', 'initEvent', g.Event.prototype.initEvent);
  { var ST = Symbol.toStringTag; Object.getOwnPropertyNames(g).forEach(function (n) { if (!/^[A-Z]\w*Event$/.test(n)) return; var P = g[n] && g[n].prototype; if (P && (n == 'Event' || P instanceof g.Event) && !Object.prototype.hasOwnProperty.call(P, ST)) Object.defineProperty(P, ST, { value: n, configurable: true }); }); }
  // SOMA_1127: a.search = 'x=1' cambia ese trozo de la direccion y deja el resto. Escribia el href entero: rtve.es pedia "rtve.es/ver=..." y se quedaba sin su menu
  ['HTMLAnchorElement', 'HTMLAreaElement'].forEach(function (n) {
    var P = g[n] && g[n].prototype, de = function (e) { try { return e.hasAttribute('href') ? new URL(e.href) : null; } catch (x) { return null; } }; if (!P) return;
    'protocol username password host hostname port pathname search hash origin'.split(' ').forEach(function (k) {
      var propio = desc(P, k) || desc(EP, k), nada = k == 'protocol' ? ':' : '', directo = propio && propio.get;
      Object.defineProperty(P, k, { get: function () { if (!this.hasAttribute('href')) return nada; if (directo && k != 'origin') return directo.call(this); var u = de(this); return u ? u[k] : nada; },
        set: k == 'origin' ? undefined : function (v) { var u = de(this); if (u) { u[k] = v; this.setAttribute('href', u.href); } }, configurable: true, enumerable: true });
    });
    Object.defineProperty(P, 'toString', { value: function toString() { return this.href; }, writable: true, configurable: true, enumerable: true });
  });
  { var DP = g.Document.prototype, im = desc(DP, 'implementation'); if (im && 'value' in im) Object.defineProperty(DP, 'implementation', { get: function () { return im.value; }, configurable: true, enumerable: true }); }
  if (g.SVGStyleElement) Object.defineProperty(g.SVGStyleElement.prototype, 'sheet', Object.getOwnPropertyDescriptor(g.HTMLStyleElement.prototype, 'sheet'));      // SOMA_1003
  // SOMA_1008: las funciones que se quedaron sin nombre toman el de su propiedad (hay webs que miran String(funcion))
  [g, g.navigator, g.document, g.history].concat('Node Element HTMLElement Document DocumentFragment EventTarget Navigator History CharacterData Range'.split(' ').map(function (n) { return g[n] && g[n].prototype; })).forEach(function (o) {
    if (o) Object.getOwnPropertyNames(o).forEach(function (k) { var d = Object.getOwnPropertyDescriptor(o, k), f = d && d.value; if (typeof f == 'function' && !f.name && k[0] != '_') Object.defineProperty(f, 'name', { value: k, configurable: true }); });
  });
  // SOMA_1098_ENCAJE: los metodos de las interfaces de la web se ven con for (k in objeto). Zone.js (Angular) copia asi MutationObserver, IntersectionObserver y
  // FileReader, y se quedaban sin observe(): gog.com salia en gris
  'MutationObserver IntersectionObserver ResizeObserver PerformanceObserver FileReader XMLHttpRequest WebSocket EventSource AbortController AbortSignal Notification URL URLSearchParams Headers FormData Request Response Blob TextEncoder TextDecoder DOMParser XMLSerializer BroadcastChannel MessagePort DOMRectReadOnly DOMRect Range MediaQueryList ReadableStream WritableStream TransformStream Storage'.split(' ').forEach(function (n) {
    var P = g[n] && g[n].prototype; if (P) Object.getOwnPropertyNames(P).forEach(function (k) { if (k == 'constructor' || k[0] == '_') return; var d = desc(P, k); if (d && !d.enumerable && d.configurable) { d.enumerable = true; Object.defineProperty(P, k, d); } });
  });
  [['Image', 'HTMLImageElement'], ['Option', 'HTMLOptionElement'], ['Audio', 'HTMLAudioElement']].forEach(function (p) { if (g[p[0]] && g[p[1]] && !g[p[0]].prototype) Object.defineProperty(g[p[0]], 'prototype', { value: g[p[1]].prototype }); });
})(this);
