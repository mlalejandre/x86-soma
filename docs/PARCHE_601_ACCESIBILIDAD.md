# Parche 601 — Accesibilidad: lector de pantalla, contraste, lupa y teclas pegajosas

<!-- SOMA_601_ACCESIBILIDAD -->

Sugerencia 8 de la valoración. Ya estaban las voces (Piper) y el tamaño de letra de todo el sistema. Faltaba lo demás.

## Lo nuevo

- **Lector de pantalla.** Al cambiar de ventana dice su nombre. **Control+Alt+L** lee la ventana activa entera, en orden de
  lectura; Esc calla.
  - Sirve para cualquier aplicación sin tocarla: todo el texto que dibuja una ventana pasa por `wf_draw` o `font_draw_string`.
    Mientras se lee, esas dos funciones entregan cada trozo con su posición (`acc_texto_hook`).
  - Se ordena de arriba abajo y de izquierda a derecha. Si hay una calle vertical que ningún texto cruza (una barra lateral, un
    panel), se lee primero una columna entera y luego la otra.
  - La voz es la de siempre, aunque el orbe no lea sus respuestas, y admite textos largos. El texto queda en `/tmp/lector.txt`.
- **Colores de la pantalla**: normales, **alto contraste**, **invertidos** o **escala de grises**. Se aplican al volcar a la pantalla
  (el dibujo de las aplicaciones no cambia), en todos los caminos: el normal, el escalado, el puntero y las líneas en paralelo.
- **Lupa** de 2x a 6x: un recuadro que sigue al puntero y amplía lo que tiene alrededor (también con la resolución escalada).
- **Teclas pegajosas**: Control o Mayúsculas pulsadas y soltadas **solas** se quedan puestas para la tecla siguiente (Control,
  suelta, C = copiar). Pulsarlas otra vez sola las quita.
- **Ajustes > Accesibilidad** (justo debajo de Pantalla; también `ajustes accesibilidad`): todo lo anterior y el tamaño del texto.
  Orden `accesibilidad`: `contraste | invertir | grises | normal | lupa 2..6|off | pegajosas on|off | lector on|off | leer`.
  Se guarda en `/etc/accesibilidad.conf`.

## Comprobado

- `tests/prueba_accesibilidad_601.py` (nueva, QEMU, con el escritorio y teclas de verdad por el monitor):
  - al abrir Ajustes el lector dice «Ajustes»;
  - Control+Alt+L lee la página Accesibilidad entera, por columnas (la barra lateral y luego la página) y en orden;
  - con colores invertidos, 39 197 de 39 325 puntos de la pantalla salen exactamente invertidos;
  - la lupa aparece junto al puntero (9/9).
- x86_64 y aarch64 compilan sin avisos (en aarch64 no hay voz: el lector deja el texto en `/tmp/lector.txt`). Necesita `make`.
