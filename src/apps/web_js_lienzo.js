// SOMA_1011_LIENZO: createImageBitmap de cualquier cosa (tambien de un archivo de imagen, con recorte, tamano y vuelta), ImageBitmap, OffscreenCanvas y el contexto bitmaprenderer.
(function (g) {
  'use strict';
  var doc = g.document; if (!doc || !g.HTMLCanvasElement) return;
  var hide = function (o, k, v) { Object.defineProperty(o, k, { value: v, writable: true, configurable: true }); }, M = new WeakMap(), LL = {};
  class ImageBitmap {
    constructor(l, c) { if (l !== LL) throw new TypeError('Illegal constructor'); M.set(this, c); }
    get width() { var c = M.get(this); return c ? c.width : 0; }
    get height() { var c = M.get(this); return c ? c.height : 0; }
    close() { M.set(this, null); }
  }
  Object.defineProperty(ImageBitmap.prototype, '__bitmap', { get: function () { return M.get(this) || null; }, configurable: true });
  Object.defineProperty(ImageBitmap.prototype, Symbol.toStringTag, { value: 'ImageBitmap', configurable: true }); hide(g, 'ImageBitmap', ImageBitmap);
  var lienzo = function (w, h) { var c = doc.createElement('canvas'); c.width = w; c.height = h; return c; };
  var TIPO = "Failed to execute 'createImageBitmap' on 'Window': The provided value is not of type '(Blob or HTMLCanvasElement or HTMLImageElement or HTMLVideoElement or ImageBitmap or ImageData or OffscreenCanvas or SVGImageElement or VideoFrame)'.";
  var mal = function (m) { return new g.DOMException(m, 'InvalidStateError'); };
  function haz(s, w, h, a, o) {
    var x = 0, y = 0, sw = w, sh = h; if (a) { x = Math.trunc(a[0]); y = Math.trunc(a[1]); sw = Math.trunc(a[2]); sh = Math.trunc(a[3]); if (!sw || !sh) throw new RangeError('The crop rect ' + (sw ? 'height' : 'width') + ' is 0.'); if (sw < 0) { x += sw; sw = -sw; } if (sh < 0) { y += sh; sh = -sh; } }
    var W = o && +o.resizeWidth || 0, H = o && +o.resizeHeight || 0; if (!W && !H) { W = sw; H = sh; } else if (!W) W = Math.ceil(sw * H / sh); else if (!H) H = Math.ceil(sh * W / sw);
    var c = lienzo(W, H), t = c.getContext('2d'); if (o && o.resizeQuality == 'pixelated') t.imageSmoothingEnabled = false;
    if (o && o.imageOrientation == 'flipY') { t.translate(0, H); t.scale(1, -1); }
    hide(c, '__pm', o && o.premultiplyAlpha == 'none' ? 2 : 1);              // SOMA_1136: como lo quiere una textura de WebGL
    if (s.data && !s.tagName && W == sw && H == sh) {                        // tal cual, sin pasar por el dibujo: lo transparente conserva su color
      var r = new g.ImageData(W, H), e = new Uint32Array(r.data.buffer), v = new Uint32Array(s.data.buffer, s.data.byteOffset, s.width * s.height), al = o && o.imageOrientation == 'flipY';
      for (var i = Math.max(0, -y), n = Math.min(sh, s.height - y), i0 = Math.max(0, x), i1 = Math.min(s.width, x + sw); i < n && i0 < i1; i++) e.set(v.subarray((y + i) * s.width + i0, (y + i) * s.width + i1), (al ? H - 1 - i : i) * W + i0 - x);
      t.putImageData(r, 0, 0); return new ImageBitmap(LL, c);
    }
    if (s.data && !s.tagName) { var q = lienzo(s.width, s.height); q.getContext('2d').putImageData(s, 0, 0); s = q; }
    t.scale(W / sw, H / sh); t.drawImage(s, -x, -y); t.resetTransform(); return new ImageBitmap(LL, c);
  }
  hide(g, 'createImageBitmap', function createImageBitmap(s) {
    var n = arguments.length, a = n >= 5 ? [arguments[1], arguments[2], arguments[3], arguments[4]] : null, o = n == 2 ? arguments[1] : n >= 6 ? arguments[5] : null;
    return new Promise(function (ok, ko) {
      if (!s || typeof s != 'object') throw new TypeError(TIPO);
      if (s instanceof g.Blob) {
        var i = new g.Image(), u = g.URL.createObjectURL(s), fin = function () { g.URL.revokeObjectURL(u); };
        i.onload = function () { fin(); try { ok(haz(i, i.naturalWidth, i.naturalHeight, a, o)); } catch (e) { ko(e); } }; i.onerror = function () { fin(); ko(mal('The source image could not be decoded.')); }; i.src = u; return;
      }
      var w = 0, h = 0; if (s instanceof ImageBitmap) { w = s.width; h = s.height; s = s.__bitmap; if (!s) throw mal('The image source is detached.'); s = s.getContext('2d').getImageData(0, 0, w, h); }
      else if (s.tagName === 'IMG') { if (!s.complete || !s.naturalWidth) throw mal('The HTMLImageElement provided is in the \'broken\' state.'); w = s.naturalWidth; h = s.naturalHeight; }
      else if (s.tagName === 'CANVAS' || (s.data && s.width)) { w = s.width; h = s.height; } else if (!s.tagName) throw new TypeError(TIPO);
      if (!w || !h) throw mal('The image source is not usable.');
      ok(haz(s, w, h, a, o));
    });
  });
  // un OffscreenCanvas es por dentro un canvas que no esta en la pagina
  var fuera = new WeakSet(), OC = function OffscreenCanvas(w, h) { if (!new.target) throw new TypeError("Failed to construct 'OffscreenCanvas': Please use the 'new' operator, this DOM object constructor cannot be called as a function."); var c = lienzo(Math.max(0, +w || 0), Math.max(0, +h || 0)); marca(c); return c; };
  function marca(c) { fuera.add(c); hide(c, 'transferToImageBitmap', function transferToImageBitmap() { var b = haz(c, c.width, c.height); c.width = c.width; return b; }); return c; }
  Object.defineProperty(OC, Symbol.hasInstance, { value: function (x) { return !!x && typeof x == 'object' && fuera.has(x); } }); hide(g, 'OffscreenCanvas', OC);
  hide(g.HTMLCanvasElement.prototype, 'transferControlToOffscreen', function transferControlToOffscreen() { if (fuera.has(this)) throw mal('Cannot transfer control from a canvas for more than one time.'); return marca(this); });
  // bitmaprenderer: ensena un ImageBitmap tal cual
  var gc = g.HTMLCanvasElement.prototype.getContext, R = new WeakMap();
  class ImageBitmapRenderingContext { constructor(l, c) { if (l !== LL) throw new TypeError('Illegal constructor'); Object.defineProperty(this, 'canvas', { value: c, enumerable: true }); }
    transferFromImageBitmap(b) { var c = this.canvas; if (b === null) { c.width = c.width; return; } if (!(b instanceof ImageBitmap)) throw new TypeError("parameter 1 is not of type 'ImageBitmap'."); var s = b.__bitmap; if (!s) throw mal('The input ImageBitmap has been detached'); c.width = s.width; c.height = s.height; gc.call(c, '2d').drawImage(s, 0, 0); b.close(); } }
  hide(g, 'ImageBitmapRenderingContext', ImageBitmapRenderingContext);
  hide(g.HTMLCanvasElement.prototype, 'getContext', function getContext(t) { if (R.has(this)) return t === 'bitmaprenderer' ? R.get(this) : null; if (t === 'bitmaprenderer') { var r = new ImageBitmapRenderingContext(LL, this); R.set(this, r); return r; } return gc.apply(this, arguments); });
})(this);
