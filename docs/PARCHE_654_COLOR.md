# Parche 654 — La línea de órdenes en color y el uso de cada orden mientras se escribe

<!-- SOMA_654_COLOR -->

Antes de pulsar Intro ya se ve si lo escrito va a funcionar:

- La orden, en **verde** si existe; en **rojo** si no existe (en cuanto se escribe el espacio: mientras puede ser el principio
  de una orden, sin color); en **cian** si es una frase para SOMA («muestrame los archivos de Documentos»).
- Las opciones (`-c`, `-n`) en cian y el `"texto entre comillas"` en amarillo.
- Al escribir una orden y un espacio, su **uso** aparece atenuado detrás (`listar [carpeta] [patron] [-c] [-d] [-f] [-r]`),
  sacado de la ayuda de la propia orden. No se escribe nada: desaparece al seguir. Si el historial propone algo (651), manda
  el historial.

`tc_colorea` y `tc_pista_uso` (`terminal_core.c`, `tests/test_terminal_654.c`) son puras; `term_ui.c` las dibuja y
`gui_ventanas.c` les dice qué órdenes existen.
