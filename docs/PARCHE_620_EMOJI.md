# Parche 620 — Emoji en color y selector de emoji

<!-- SOMA_620_EMOJI -->

Completa la sugerencia 18 de la valoración (el historial del portapapeles ya existía: Control+Y). SOMA dibuja emoji en color en
todo el texto y tiene un selector para escribirlos.

## Cómo se usa

- **Control+.** abre el selector desde cualquier sitio donde se escriba (una aplicación, el panel de SOMA...). También se abre con
  la orden `emoji`.
- **Qué tiene**:
  - siete categorías: caras, gestos, corazones, naturaleza, comida, objetos y símbolos (354 emoji);
  - la pestaña **Recientes**, con los últimos 20 usados, que es la que se abre si ya se usó alguno.
- **Cómo se maneja**:
  - clic o Intro para escribir el emoji;
  - la rueda o las flechas para moverse;
  - Tab para cambiar de categoría;
  - Esc para cerrar.
- **Dónde va lo elegido**: se escribe donde se estaba escribiendo, como si se tecleara (el mismo camino que el dictado), cuando el
  selector ya se ha cerrado.
- **Emoji en cualquier texto**: los que llegan de fuera (un correo, un aviso, un archivo) también salen en color si están entre
  los 354.

## Cómo funciona

- **Imágenes**:
  - las de 32x32 de Noto Emoji (Google; ver `third_party/noto_emoji/LEEME_SOMA.md`), comprimidas por series: 663 KB en vez de 1,4 MB
    (`src/fonts/emoji_datos.inc`, generado por `tools/emoji_datos.py`);
  - se descomprimen y se escalan al tamaño de la letra (filtro de área ponderado por el alfa) cuando hacen falta, con una caché de
    48 imágenes ya escaladas.
- **Texto**:
  - los dos motores de texto preguntan a `emoji_tiene()` por cada carácter a partir de U+00A9: el de la interfaz y el navegador
    (`web_font.c`), y el de las fuentes vectoriales (`gui_font.c`), incluido el terminal;
  - si es un emoji, lo dibujan en color, del alto de la letra y algo más ancho (1,25 em);
  - los selectores de variante (U+FE00–FE0F) no ocupan.
  - En el proceso aislado del navegador y en las pruebas de anfitrión no se enlazan (símbolos débiles): ahí no cambia nada.
- **Lo que no hay**:
  - secuencias con varios puntos de código (banderas, familias, tonos de piel): se ven sus partes;
  - búsqueda por nombre en el selector.

## Pruebas

- `tests/test_emoji_620.c` (en `make test`):
  - los 354 se descomprimen enteros y no están vacíos;
  - el índice los encuentra, y no da como emoji letras ni acentos;
  - al escalar se conserva el color y la transparencia;
  - UTF-8.
- `tests/prueba_emoji_620.py` (QEMU):
  - un aviso con 😀 y ❤️ sale en color en el centro de avisos;
  - Control+. abre el selector con las caras en color;
  - flecha e Intro escriben 😃;
  - el selector vuelve a abrirse dentro del panel de SOMA, Tab cambia de categoría y escribe 👋;
  - y lo escrito se ve en color en el campo del panel.
