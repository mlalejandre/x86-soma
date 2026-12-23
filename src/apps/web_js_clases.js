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
  O.forEach(function (l) {
    var w = l.split(' '), C = g[w[0]], P = C && C.prototype; if (!P) return;
    w.slice(1).forEach(function (k) {
      var f = k.slice(-2) == '()'; if (f) k = k.slice(0, -2);
      if (tiene.call(P, k)) return; var d = busca(Object.getPrototypeOf(P), k); if (d) return;
      var mal = function () { throw new TypeError('Illegal invocation'); };
      if (f) { Object.defineProperty(P, k, { configurable: true, enumerable: true, writable: true, value: function () { var x = this && this !== P && desc(this, k); return x && typeof x.value == 'function' ? x.value.apply(this, arguments) : mal(); } }); return; }
      Object.defineProperty(P, k, { configurable: true, enumerable: true, get: function () { if (this === P || !(this instanceof C)) mal(); return undefined; }, set: function (v) { Object.defineProperty(this, k, { value: v, writable: true, configurable: true, enumerable: true }); } });
    });
  });
  if (g.SVGStyleElement) Object.defineProperty(g.SVGStyleElement.prototype, 'sheet', Object.getOwnPropertyDescriptor(g.HTMLStyleElement.prototype, 'sheet'));      // SOMA_1003
  // SOMA_1008: las funciones que se quedaron sin nombre toman el de su propiedad (hay webs que miran String(funcion))
  [g, g.navigator, g.document, g.history].concat('Node Element HTMLElement Document DocumentFragment EventTarget Navigator History CharacterData Range'.split(' ').map(function (n) { return g[n] && g[n].prototype; })).forEach(function (o) {
    if (o) Object.getOwnPropertyNames(o).forEach(function (k) { var d = Object.getOwnPropertyDescriptor(o, k), f = d && d.value; if (typeof f == 'function' && !f.name && k[0] != '_') Object.defineProperty(f, 'name', { value: k, configurable: true }); });
  });
  [['Image', 'HTMLImageElement'], ['Option', 'HTMLOptionElement'], ['Audio', 'HTMLAudioElement']].forEach(function (p) { if (g[p[0]] && g[p[1]] && !g[p[0]].prototype) Object.defineProperty(g[p[0]], 'prototype', { value: g[p[1]].prototype }); });
})(this);
