# Parche 830: buscar en la página como Chrome

Marca: `SOMA_830_BUSCAR`.

## Lo que cambia

Antes, Ctrl+F llevaba la vista al primer párrafo que contenía el texto, sin marcar nada ni decir cuántas veces salía. Ahora:

- **Se busca al escribir**: cada letra actualiza la búsqueda.
- **Todas las coincidencias en amarillo**, y la actual en naranja.
- La barra dice **«3 de 12»**, o «Sin resultados» en rojo.
- **Intro** va a la siguiente y **Mayús+Intro** a la anterior. Dan la vuelta al final y al principio, y la vista va a la
  coincidencia si no se ve.
- La primera es la primera desde lo que se está viendo, como en Chrome.
- **Sin distinguir mayúsculas ni tildes**: «leon» encuentra «león» y «LEONA».
- **Esc** borra los colores y cierra la barra. Ctrl+F vuelve a abrirla vacía.

## Cómo

- `web_layout.c` (`wl_busca`): recorre los textos de la página con el mismo recorrido que la selección (818). Guarda como mucho
  500 coincidencias y marca sus textos (`WNF_BUSCA`); al pintar, cada fragmento marcado pone su color antes que la selección y
  las letras.
- `web_html.c`: `wd_al_liberar` avisa cuando se libera un documento, para no dejar punteros colgando.
- `web_page.c` (`wp_busca`) lleva la vista a la coincidencia; canal `W3C_BUSCA`.
- `browser.c`: la barra de búsqueda y su cuenta.

## Pruebas

- `tests/test_web_buscar_830.c` (en `make test`, 12 comprobaciones). Comprueba:
  - sin tildes ni mayúsculas, en los dos sentidos;
  - siguiente y anterior, con la vuelta;
  - la primera desde la vista y sin resultados;
  - el pintado en naranja y amarillo, y sin color al borrar;
  - que con otra página se empieza de cero.
- `tests/test_buscar_830.py` (9 comprobaciones).
- `navegador buscar` en QEMU: «BIEN: 5 de 5». Comprueba la cuenta al escribir, la siguiente, que la vista va a la de abajo, sin
  resultados y cerrar.

## Lo que no hace todavía

Una coincidencia partida entre dos elementos (por ejemplo, «le<b>ón</b>») no se encuentra.
