// SOMA_1136_WEBGL: web_js_gl.js es grande y casi ninguna pagina lo usa: se analiza la primera vez que alguien pide un contexto o nombra una de sus clases.
(function (g) {
  'use strict';
  var carga = g.__glCarga; delete g.__glCarga; if (!carga || !g.HTMLCanvasElement) return;
  var CP = g.HTMLCanvasElement.prototype, gc = CP.getContext, L = 'WebGLRenderingContext WebGL2RenderingContext WebGLObject WebGLBuffer WebGLTexture WebGLProgram WebGLShader WebGLFramebuffer WebGLRenderbuffer WebGLVertexArrayObject WebGLSampler WebGLQuery WebGLSync WebGLTransformFeedback WebGLUniformLocation WebGLActiveInfo WebGLShaderPrecisionFormat WebGLContextEvent'.split(' '), ya = false;
  function pon() { if (ya) return; ya = true; L.forEach(function (n) { delete g[n]; }); if (CP.getContext === mio) CP.getContext = gc; var antes = CP.getContext; carga(); if (antes !== gc) { var de = CP.getContext; CP.getContext = function getContext() { return antes.apply(this, arguments); }; gc = de; } else gc = CP.getContext; }
  var mio = function getContext(t) { if (!ya && (t === 'webgl' || t === 'webgl2' || t === 'experimental-webgl')) pon(); return gc.apply(this, arguments); };
  Object.defineProperty(CP, 'getContext', { value: mio, writable: true, configurable: true, enumerable: true });
  L.forEach(function (n) { Object.defineProperty(g, n, { get: function () { pon(); return g[n]; }, set: function (v) { Object.defineProperty(g, n, { value: v, writable: true, configurable: true }); }, configurable: true, enumerable: false }); });
})(this);
