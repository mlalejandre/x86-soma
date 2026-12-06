# Parche 531 — Alpine.js funciona: `AsyncFunction` de verdad

<!-- SOMA_531_ALPINE -->

Punto 9 del plan de `docs/NAVEGADOR_ANALISIS_523.md`.

## El fallo

Alpine.js (y lo que se monta con Alpine y htmx) no arrancaba: `x-text`, `x-show` y `@click` no hacían nada, sin error a la vista.

Alpine convierte cada expresión del HTML en una función con
`new (Object.getPrototypeOf(async function(){}).constructor)(...)`, es decir, con el constructor `AsyncFunction`. En SOMA las
funciones `async` compartían el prototipo de las normales, así que ese «constructor» era `Function`. La función que salía no era
async, y al llamarla no devolvía una promesa: el `.then()` de Alpine fallaba (`then no es una funcion`).

## El arreglo (`src/apps/web_js_lib.c`, `web_js_run.c`, `web_js_i.h`)

- Hay un `AsyncFunction.prototype` (hereda de `Function.prototype`) y las funciones `async` (no las generadoras) cuelgan de él.
- Su constructor `AsyncFunction` monta `(async function anonymous(args) { cuerpo })`, igual que `Function`. No es global, como en
  el estándar.
- `Object.prototype.toString` da `[object AsyncFunction]`.

## Pruebas

| Prueba | Resultado |
|---|---|
| `alpine.html` en QEMU (`x-text`, `x-show`, `@click`) | antes: `render` y `clic` mal; ahora los dos bien (`N=1`, y tras el clic `N=2` con el párrafo visible) |
| React, Vue, Preact, jQuery, lodash/dayjs/marked, Bootstrap, Bulma, Chart.js en QEMU | las 19 pruebas bien, igual que antes |
| `jsrun_host_274`: caso «AsyncFunction», comparado con Node | 42 casos OK |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, css, html, jsrun): 55 bien, ninguna falla |
