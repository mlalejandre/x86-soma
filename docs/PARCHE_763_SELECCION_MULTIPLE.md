# Parche 763: seleccionar varios en Archivos

Marca: `SOMA_763_SELECCION_MULTIPLE`. Segundo paso del plan de Archivos y arrastrar y soltar (`CLAUDE.md`, «Lo siguiente»).

## Lo que cambia

Archivos ya trabaja con varios elementos a la vez, como los gestores de archivos habituales:

- **Ratón:** clic, uno; **Ctrl+clic** añade o quita; **Mayús+clic** marca del último elegido hasta ese (con Ctrl, además de lo que
  hubiera). Arrastrar desde un hueco dibuja un **rectángulo** que marca lo que toca (con Ctrl o Mayús, además de lo que había) y,
  en los bordes, desplaza la lista. Un clic sobre un elemento del grupo deja el grupo mientras se pulsa (para arrastrarlo, 764)
  y, al soltar sin mover, queda solo ese. El clic derecho sobre el grupo no lo deshace.
- **Teclado:** flechas, Inicio, Fin, RePág y AvPág mueven; con **Mayús** marcan un tramo; con **Ctrl** solo mueven el foco.
  **Ctrl+A** todo, **Supr** a la Papelera (Mayús+Supr, para siempre), **Ctrl+N** carpeta nueva (Ctrl+Mayús+N, archivo),
  **Ctrl+R** renombrar, **Ctrl+F** o `/` buscar, **Ctrl+Z** deshacer, **Intro** abrir, **Retroceso** subir, **Esc** deja solo
  el elemento activo. Las **letras ya no son órdenes**: teclear salta al nombre que empieza así (una letra repetida va pasando por
  los que empiezan por ella; sin distinguir mayúsculas ni tildes).
- **Con varios:** Copiar y Cortar ponen todas las rutas en el portapapeles (una por línea; el motor del 762 las pega en
  segundo plano), Eliminar los manda todos a la Papelera con una sola confirmación («3 elementos: a.txt, b.txt, c.txt»), la
  barra de estado dice «3 seleccionados (30 B)» y el panel de detalles resume cuántas carpetas y archivos y cuánto ocupan.
  Renombrar es de uno en uno.

F2 para renombrar no se puede: las teclas F2-F12 no llegan a las aplicaciones y `src/ui/console.c` está protegido. Si el autor lo
quiere, es una línea en `console.c` (como F1 con `kbd_help_count`); mientras, Ctrl+R.

## Cómo está hecho

- `src/apps/fm_sel.h`: la lógica pura (clic con Ctrl y Mayús, mover con el teclado, todo, nada, teclear para saltar). La marca
  es un byte de cada `fm_item` (`marca`: bit 0 seleccionado, bit 1 lo estaba al empezar el rectángulo); `selected_idx` sigue
  siendo el elemento activo (foco) y cada ventana guarda su ancla.
- `src/ui/clipboard.c`: `clip_set_file` admite hasta 512 KiB de rutas (antes 200 bytes, una sola).
- Las teclas se distinguen con `keyboard_last_mods()` (Ctrl, Mayús y tecla especial): Ctrl+A no es Inicio aunque las dos lleguen
  como el código 1.

## Pruebas

- `tests/test_fm_sel_763.c` (26): clic, Ctrl, Mayús, Ctrl+Mayús, teclado, todo, nada y teclear para saltar.
- `tests/test_fm_seleccion_763.py`: Archivos lo usa en el dibujo, el clic, el ratón, las teclas, Esc, copiar, cortar, eliminar y
  el menú. También entra en `make test` `tests/test_fm_trabajo_762.py`, que el 762 dejó fuera.
- `tests/prueba_seleccion_763.py` (a mano, QEMU con un pendrive de verdad): Ctrl+A, Ctrl+C, Ctrl+V en otra carpeta, Mayús+flecha
  para marcar tres, Supr e Intro; mira el pendrive desde fuera.

## Lo siguiente

764 arrastrar y soltar.
