# SOMA_1100_PAGINA - lo que quedaba pendiente en web_page.c

Lo que se quedo fuera de los parches 1098 y 1099 porque `src/apps/web_page.c` esta protegido. Tocado con permiso.

- **`<label for>` con `click()` dentro de un arbol sombra**: busca su casilla en ese mismo arbol, no en el documento.
- **`content: url(...)`** en `::before`, en `::after` y en cualquier elemento: la imagen se ve y ocupa su sitio. Muchas webs ponen asi sus iconos y sus logotipos.
- **`getComputedStyle`** de `flex`, `gap`, `inset`, `outline`, `background`, `transform-origin`, `border-radius`, `margin-block` y las que se les parecen, y de `top`,
  `right`, `bottom` y `left` puestos en %. Algunos salian vacios y otros con el valor de una sola de sus partes.

## Pruebas

`tests/web/pagina_1100.html` da los mismos valores en SOMA y en Chrome. `python3 tests/test_motor_web_959.py 1100`

## Limites

`scrollbar-gutter` no hace nada todavia.
