# Parche 1319: CSS que faltaba: letra inicial, espacio entre palabras, tabuladores, @scope y páginas oscuras

<!-- SOMA_1319_CSS -->

Va encima del 1318. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Lo que más usan las webs de lo que el navegador no tenía (punto 11 del guion).

## Qué cambia

- **`::first-letter`**: la primera letra del primer renglón, con los signos que lleve pegados («, ¿), va en su propia caja: con `float: left` sale la letra capital de las revistas. Vale en un bloque, un elemento de lista, una celda o un `inline-block`, y pasa al primer bloque de dentro. El texto se sigue seleccionando y copiando entero.
- **`word-spacing`**, también negativo y junto con el justificado.
- **`tab-size`** y tabuladores que llegan a la parada siguiente. Antes un tabulador eran siempre cuatro espacios; ahora ocho si la página no dice otra cosa, como en Chrome.
- **`text-align-last`**.
- **`@scope (raíz) to (límite)`**, con `:scope` dentro.
- **`color-scheme: dark`** en la raíz: fondo oscuro y letra clara si la página no pone otros. `light-dark()` da el color que toca (antes, siempre el claro).
- **`CSS.supports('selector(&)')`** dice que sí: las reglas anidadas ya funcionaban, pero así preguntan las webs.
- `image-rendering: pixelated` se lee; lo usa el parche siguiente.

## Cómo está hecho

El texto con letra inicial va en trozos (`struct wii`): `todo` y `ntodo` son el texto entero y `base` lo que hay delante del trozo; lo usan la selección, el cursor y los rectángulos. `word-spacing` viaja en `wfrag.jsp`, el hueco extra de cada blanco que ya usaba el justificado.

## Pruebas

`tests/web/1319/texto.html` (43 medidas) y `scope.html` (12), con lo que da Chrome. Las 16 webs grabadas se ven igual que antes.

## Lo que queda

- `getComputedStyle` de estas propiedades: está en `web_page.c`, que es un archivo protegido.
- Los campos de formulario no se oscurecen con `color-scheme: dark`, ni se lee `<meta name="color-scheme">`.
- Sin hacer: `writing-mode` vertical, `zoom` y `@scope` sin raíz dentro de un `<style>` suelto.

## Archivos protegidos

Ninguno.
