# Parche 969: escribir, seleccionar y copiar en cualquier página

<!-- SOMA_969_EDITAR -->

## Qué fallaba

`contenteditable` no hacía nada: ni cursor ni teclas. `getSelection()` y `createRange()` eran de mentira, así que cualquier editor moderno fallaba en su primera línea o se quedaba mudo. "Copiar" decía que sí y no copiaba.

## Cómo queda

- **`web_html.c`**: los trozos del documento (`Range`) y la selección son posiciones que se corrigen solas al insertar, quitar o cambiar nodos.
- **`web_sel.inc`**: pasa del DOM a la pantalla: dónde cae una posición, qué rectángulos ocupa un trozo, qué hay bajo un punto. Pinta el cursor.
- **`web_js_edita.js`**: `Range`, `Selection`, lo que hace cada tecla, `execCommand`, deshacer y los eventos `beforeinput`, `input`, `copy`, `cut`, `paste` y `selectionchange`.
- **`browser.c`**: Ctrl+B llegaba igual que la flecha izquierda. Ahora a la página le llega la letra.
- El texto que copia una página va al portapapeles por `W3C_SEL_TEXT`, y solo durante los 5 segundos siguientes a un clic o una tecla.

## Qué falta

- Arrastrar texto de un sitio a otro.
- Pegar con formato: el portapapeles de SOMA solo guarda texto e imágenes.
- `navigator.clipboard.readText`: la página no puede leer el portapapeles.

## Cómo se comprueba

```
sh tools/banco_web/motor.sh && python3 tests/test_motor_web_959.py 969
```
