# Parche 770: pestañas en Archivos

Marca: `SOMA_770_PESTANAS`. Lo último de la auditoría de Archivos (tras 768 y 769).

## Lo que cambia

Varias carpetas en la misma ventana de Archivos. La tira de pestañas sale bajo la barra de herramientas **solo cuando hay dos o
más**; con una, Archivos se ve como siempre.

| Cómo | Qué hace |
|---|---|
| **Ctrl+T**, el **+** de la tira o «Nueva pestaña» en el menú del hueco | otra pestaña en la carpeta que se ve |
| «Abrir en una pestaña nueva» en el menú de una carpeta | esa carpeta, en otra pestaña |
| Un clic en una pestaña | se ve esa |
| **Ctrl+W** o la **×** de la pestaña | se cierra (se ve la de al lado) |
| **Ctrl+Tab** / **Ctrl+Mayús+Tab**, **Ctrl+AvPag** / **Ctrl+RePag** | la siguiente / la anterior |
| Soltar algo arrastrado (764) sobre una pestaña | va a su carpeta (Mover aquí, o copiar con Ctrl) |

Cada pestaña recuerda su carpeta, dónde estaba la lista y su historial (Atrás y Adelante). Como mucho 8 por ventana. Si una
pestaña estaba mostrando los resultados de buscar (767), al irse de ella vuelve a la carpeta.

## Cómo está hecho

- `src/apps/fm_pestanas.h`: las cuentas (ancho, a cuál se pasa al cerrar, la siguiente, qué hay bajo el ratón, el nombre que se
  ve; puro, `tests/test_fm_pestanas_770.c`).
- `src/apps/fm_pestanas.inc` (incluido en `fm.c`): la pestaña que se ve vive en la ventana de siempre (`current_folder`,
  historial...); las otras se guardan en `fm_tab`. El arreglo se pide al abrir la segunda (8 × ~8 KB) y se libera al cerrar la
  ventana (`fm_inst_drop`). `fl_make` baja el cuerpo `FMP_ALTO` cuando hay tira.
- La opción del menú de una carpeta usa la fila de «Abrir con...» (que en una carpeta no tenía sentido): así no cambia la forma
  de los menús.

## Pruebas

- `tests/test_fm_pestanas_770.c` y `tests/test_pestanas_770.py` (en `make test`).
- `tests/prueba_pestanas_770.py` (a mano, QEMU con el pendrive de SOMA): abre Proyecto en otra pestaña desde el menú, vuelve a
  Docs, arrastra carta.txt a la pestaña de Proyecto (mira en el pendrive que se ha movido), Ctrl+T, Ctrl+Tab y Ctrl+W.
