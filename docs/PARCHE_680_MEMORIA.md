# Parche 680 — La Terminal gasta mucha menos memoria

<!-- SOMA_680_MEMORIA -->

Medido en QEMU con `ram` (heap del kernel), una Terminal y tres pestañas más (673):

| | Antes | Ahora |
|---|---|---|
| Lo que guarda una Terminal (`struct term_core`) | 228 KB fijos | 89,5 KB |
| Heap con 4 pestañas abiertas | 60,7 MiB | 46,1 MiB (**−14,6 MiB**) |
| Líneas guardadas | 1000 | hasta 1500 (o 64 KB de texto) |
| Línea más larga | 223 bytes (se cortaba) | 511 bytes |

**1. El texto, seguido** (`term_core.c`). Cada línea reservaba 224 bytes aunque midiera 30 (lo normal). Ahora el texto va en un
anillo de bytes (`arena`, 64 KB) y cada línea ocupa lo que mide (`struct tc_line`: puntero, largo, visibles, sitio). Al dar la
vuelta se descartan las más viejas. La interfaz (`tc_add`, `tc_replace_last`, `tc_replace_id`...) no cambia:
- la línea viva del prompt, si crece, se vuelve a poner al final (`tc_pop` devuelve su sitio);
- una línea de en medio que crece (el eco de una orden al acabar, 660) se muestra en un sitio nuevo; si mucho después ese sitio se
  pisa, la línea vieja queda vacía en vez de enseñar texto de otra (`reserva`).

**2. Las pestañas de detrás no guardan su imagen** (`gui_fotograma.c`). Cada ventana guardaba una copia de sus píxeles para no
repintarse (547): ~3,7 MB en una Terminal grande. Las ventanas tapadas en una pila (las pestañas de detrás, 477/673) no se
dibujan, así que ya no la guardan; al traerlas delante se pintan una vez. Vale para cualquier aplicación apilada.

**3.** Las líneas largas de la salida ya no se parten en trozos de 214 bytes al escribirse (`gui.c`): se ven, se copian y se
buscan (Ctrl+F) enteras.

Pruebas: `tests/test_termcore.c`: `test_memoria` (12 000 líneas de 0 a 300 bytes, muchas vueltas, la última que crece y líneas de
en medio que crecen: cada línea viva conserva exactamente su texto), y las 218 000 comprobaciones de antes.
