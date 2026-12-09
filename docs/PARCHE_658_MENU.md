# Parche 658 — Tab abre un menú para elegir

<!-- SOMA_658_MENU -->

Cuando Tab tiene varias opciones, ya no las escribe en una línea gris: abre un **menú** junto al cursor (debajo; si no cabe,
encima).

- **Flechas** o **Tab** para moverse; **Intro** (o la flecha derecha) escribe la elegida; **Esc** cierra; seguir escribiendo
  también cierra (y lo escrito va a la línea).
- Las órdenes llevan su descripción corta al lado; los archivos y carpetas, su nombre (las carpetas con `/`, para seguir
  escribiendo dentro).
- Con más de 8 opciones se desplaza y dice cuál es (`3/13`).
- Un nombre con espacios se escribe entre comillas.

`tc_menu_opciones` y `tc_menu_aplica` (`terminal_core.c`, `tests/test_terminal_658.c`) son puras; el menú se dibuja en
`term_ui.c` (`term_menu_*`) y las teclas, en `gui.c`.
