/* generado desde src/apps/web_js_glya.js por tools/js_a_h.py: no se edita */
static const char WEB_GLYA[] =
"(function (g) {\n"
"  'use strict';\n"
"  var carga = g.__glCarga; delete g.__glCarga; if (!carga || !g.HTMLCanvasElement) return;\n"
"  var CP = g.HTMLCanvasElement.prototype, gc = CP.getContext, L = 'WebGLRenderingContext WebGL2RenderingContext WebGLObject WebGLBuffer WebGLTexture WebGLProgram WebGLShader WebGLFramebuffer WebGLRenderbuffer WebGLVertexArrayObject WebGLSampler WebGLQuery WebGLSync WebGLTransformFeedback WebGLUniformLocation WebGLActiveInfo WebGLShaderPrecisionFormat WebGLContextEvent'.split(' '), ya = false;\n"
"  function pon() { if (ya) return; ya = true; L.forEach(function (n) { delete g[n]; }); if (CP.getContext === mio) CP.getContext = gc; var antes = CP.getContext; carga(); if (antes !== gc) { var de = CP.getContext; CP.getContext = function getContext() { return antes.apply(this, arguments); }; gc = de; } else gc = CP.getContext; }\n"
"  var mio = function getContext(t) { if (!ya && (t === 'webgl' || t === 'webgl2' || t === 'experimental-webgl')) pon(); return gc.apply(this, arguments); };\n"
"  Object.defineProperty(CP, 'getContext', { value: mio, writable: true, configurable: true, enumerable: true });\n"
"  L.forEach(function (n) { Object.defineProperty(g, n, { get: function () { pon(); return g[n]; }, set: function (v) { Object.defineProperty(g, n, { value: v, writable: true, configurable: true }); }, configurable: true, enumerable: false }); });\n"
"})(this);\n";
