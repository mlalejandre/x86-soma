# Parche 572 — Las copias con la memoria de los procesos, con red

<!-- SOMA_572_COPIA_CON_RED -->

Hallazgo S8 del informe: las copias entre el núcleo y la memoria de un proceso de ring 3 (`copy_from_user`, `copy_to_user` en
`usermode.c`) se fiaban de la comprobación previa (`user_range`) y no tenían ninguna recuperación. Varias llamadas reabren las
interrupciones entre la comprobación y la copia; si algún día el mapa del proceso cambiara en medio (otro hilo, una región bajo
demanda), el fallo de página caería en el núcleo y lo pararía.

## El cambio

- **`uacc_copia`**: la copia es un `rep movsb` (con SMAP abierto solo durante la copia, como antes). Su dirección va a una tabla
  `uacc_fix`, igual que la de `msr_fix` del parche 166.
- **`isr_exception_handler`** (`idt.c`): un fallo de página en ring 0 cuya dirección está en `uacc_fix` sigue en la salida de error
  de la copia, con AC a cero (la memoria de usuario vuelve a quedar cerrada).
- **`usermode_syscall`**: si alguna copia falló durante la llamada, devuelve EFAULT (y cuenta el fallo en `uacc_fallos`). Lo que no
  se llegó a copiar hacia el núcleo queda a cero, nunca con restos.
- **Autoprueba al iniciar el modo usuario**: leer la ventana de usuario sin proceso tiene que fallar y recuperarse. En el arranque:
  `USERMODE: copias con usuario protegidas ante fallos de pagina`.

Con memoria buena el resultado de cada copia es idéntico; solo es más rápida (`rep movsb` frente a un bucle byte a byte).

## Archivos

| Archivo | Cambio |
|---|---|
| `src/arch/x86_64/usermode.c` | `uacc_copia`, las dos copias, `efault`, `usermode_syscall` envuelve a `usermode_syscall_cuerpo`, la autoprueba |
| `src/arch/x86_64/idt.c` | la tabla `uacc_fix` en el fallo de página |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- QEMU con SMEP y SMAP: la autoprueba sale bien; `usfuzz` (24 procesos hostiles × 3000 llamadas y la segunda tanda): limpio, sin
  fugas, monton consistente.
- `make sbx-check` (servicios aislados, web y SRCFS): todo bien. `make ci`.
- Necesita `make`.
