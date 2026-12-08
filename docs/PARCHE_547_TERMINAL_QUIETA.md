# Parche 547 — La Terminal dice cuándo cambia

<!-- SOMA_547_TERMINAL_QUIETA -->

Tercer parche de la fase 1. Como Dibujar en el 546, la Terminal no tenía **versión**, así que con su ventana abierta el escritorio
la recomponía entera 25 veces por segundo (con una suma de comprobación de toda la ventana en cada latido para decidir si podía
reutilizar su copia).

## El cambio

- `src/apps/term_ui.c`: `term_ui_version()`. Un contador (`tu_ver`) sube en cada función que puede cambiar el contenido:
  `term_print` (también cuando la llaman otros hilos con la salida de una orden o de Python), `term_clear`, `term_ui_init`,
  `term_set_prompt`, `term_note_input`, cambiar o cerrar de sesión, el menú, el ratón, la rueda y las teclas. A eso se le suma si el
  cursor está encendido, con la misma fórmula que usa `term_render` (fijo 1,2 s después de escribir; luego, medio segundo sí y medio
  no).
- `src/ui/gui_fotograma.c`: la versión de la Terminal para el escritorio es esa más lo que hay escrito en cada sesión (la orden a
  medias y la posición del cursor viven en `gui.c`, no en la Terminal).

Con el cursor parpadeando, la versión cambia dos veces por segundo: dos latidos completos por segundo en lugar de 25.

## Medido (`make perf-check`, QEMU TCG, Terminal abierta y quieta)

| | Antes (546) | Después |
|---|---|---|
| Tiempo en reposo (HLT) | 70-72 % | **95 %** |
| CPU del anfitrión | 37-40 % | **15 %** |
| Memoria al abrir / tras cerrar | +1597 / +1 KiB | +1324 / +17 KiB |

## Lo que se ve no cambia

Secuencia en QEMU, 544 frente a 547, tres capturas por paso (el parpadeo depende del instante exacto; el paso es correcto si
alguna coincide): escribir `echo hola`, Intro, `uptime` e Intro, quieta. **Idénticas** en los cuatro pasos, con las respuestas
de las dos órdenes y el cursor.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/term_ui.c`, `src/apps/term_ui.h` | `tu_ver` y `term_ui_version()` |
| `src/ui/gui_fotograma.c` | la versión de la Terminal con lo escrito en cada sesión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make perf-check`, la secuencia de arriba, `make soak-check` y `make hz-check`.
- Aplicar sobre una copia limpia del 546, `--comprobar` y `--revertir` deja los archivos idénticos.
