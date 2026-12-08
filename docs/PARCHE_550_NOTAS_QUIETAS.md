# Parche 550 — Notas dice cuándo cambia

<!-- SOMA_550_NOTAS_QUIETAS -->

Sexto parche de la fase 1, como 546-549.

## El cambio

`notepad_version()` (`src/apps/notepad.c`) cambia:

- con cada llamada que puede cambiar el dibujo: iniciar, abrir en el navegador, clic (izquierdo y derecho), ratón, Esc, teclas,
  portapapeles, ventana nueva o cerrada, cambiar de ventana activa, y la escritura «en vivo» de SOMA (`notepad_live_begin`,
  `notepad_live_step`, `notepad_live_end`, que llama otro hilo);
- al cargar un archivo, **antes y después**: leer del disco puede ceder la CPU (la lección del parche 549);
- con el parpadeo del cursor de la ventana activa (cada 530 ms desde la última tecla) y, si hay un diálogo abierto, con el de su
  campo de texto (cada 400 ms): las mismas fórmulas que usa `notepad_render_window`.

Mientras se arrastra para seleccionar (el dibujo desplaza el texto solo) el botón del ratón está pulsado, y el escritorio ya hace
latidos completos en ese caso (545).

## Medido (QEMU TCG, Notas abierta y quieta, misma sesión)

Notas no tiene una orden que abra su ventana, así que se abre como lo haría una persona (tecla Windows, «notas», Intro) y se
muestrea igual que `tools/perfil_reposo.py`:

| | 544 | 550 |
|---|---|---|
| Tiempo en reposo (HLT) | 70 % | **86 %** |

## Lo que se ve no cambia

Secuencia en QEMU, 544 frente a 550 (tres capturas por paso): abrir Notas desde el panel, escribir `hola mundo`, Intro y `abc`,
flechas, borrar, quieta. **Idénticas** en los cinco pasos, cursor incluido.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/notepad.c`, `src/apps/notepad.h` | `np_ver` y `notepad_version()`; cargar un archivo, envuelto con la versión antes y después |
| `src/ui/gui_fotograma.c` | Notas, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- La medida y la secuencia de arriba, y `make soak-check` (abre y cierra Notas en cada ronda).
- Aplicar sobre una copia limpia del 549, `--comprobar` y `--revertir` deja los archivos idénticos.
