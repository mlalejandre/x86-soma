# Parche 827: la consola de la página

Marca: `SOMA_827_CONSOLA`. Una de las piezas baratas que quedaban fuera de los cinco puntos del plan del navegador (consola,
modo privado, modo lector).

## Lo que cambia

- **Ctrl+Mayús+J**, o escribir «consola» en la barra, abre debajo de la página **la consola**, como la de las herramientas de
  Chrome. La página se encoge para dejarle sitio.
- Salen los mensajes de la página: `console.log` en blanco, `console.warn` en amarillo y los errores en rojo (también los que
  no recoge nadie).
- Abajo hay una línea para **escribir JavaScript**: Intro lo ejecuta en la página y debajo sale el resultado («← 3»), después
  de lo que haya escrito el propio código.
- Esc deja de escribir en ella; Ctrl+L la limpia; Ctrl+Mayús+J la cierra.

## Cómo

- `web_page.c`: el anillo de mensajes del 187A (`about:log`) guarda ahora también `console.log` y tiene 160 sitios.
  `wp_consola` da lo nuevo desde un número.
- Canal: `W3C_CONSOLA` (los mensajes) y `W3C_EVAL_RES` (ejecutar y devolver el resultado como texto).
- `browser.c`:
  - El hilo trabajador trae los mensajes cada 0,4 s, solo con la consola abierta.
  - `geo_of` le deja sitio; `con_render`, `con_tecla` y `con_clic` la dibujan y la atienden.

## Pruebas

- `tests/test_consola_827.py` (10 comprobaciones).
- `navegador consola` en QEMU: «BIEN: 4 de 4». Comprueba que llegan los tres niveles de mensajes, que `1+2` da 3, que el código
  ve la página (su título y su `console.log`) y que al cerrarla la página recupera su alto.
