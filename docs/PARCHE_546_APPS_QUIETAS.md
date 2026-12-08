# Parche 546 — Dibujar dice cuándo cambia (y su ventana quieta ya no gasta CPU)

<!-- SOMA_546_APPS_QUIETAS -->

Segundo parche de la fase 1. El 545 hace que, con todo quieto, el latido del escritorio solo repinte la barra, pero únicamente si
todas las ventanas son de aplicaciones con **versión** (un número que cambia cuando puede cambiar lo que se ve). Dibujar no la
tenía: con su ventana abierta el escritorio seguía recomponiendo la pantalla entera 25 veces por segundo.

## El cambio

`paint_version()` (`src/apps/paint.c`) devuelve un número que cambia:

- con cualquier llamada que pueda tocar el dibujo: iniciar, abrir un archivo, clic, ratón, tecla, portapapeles, ventana nueva o
  cerrada, encargo a la IA (`pt_ver`);
- cuando aparece o caduca el aviso de cualquier ventana de Dibujar (duran 4 s);
- con el parpadeo del cursor del campo de la IA, si está abierto;
- **en cada consulta mientras la IA está dibujando**: así Dibujar se repinta siempre, igual que antes, durante esa animación.

`src/ui/gui_fotograma.c` añade Dibujar a las aplicaciones con versión (`her_app_version`) y con copia de su ventana
(`her_bc_app_ok`).

## Medido (`make perf-check`, QEMU TCG, Dibujar abierto y quieto)

| | Antes (545) | Después |
|---|---|---|
| Tiempo en reposo (HLT) | 64-70 % | **95 %** |
| CPU del anfitrión | 34-37 % | **13 %** |
| Memoria con la ventana abierta | +610 KiB | +2517 KiB (la copia de la ventana; se libera al cerrar: +10 KiB) |

La copia de la ventana es el mismo intercambio que hacen ya las otras 20 aplicaciones con versión: unos 1,9 MiB mientras la
ventana está abierta a cambio de no volver a dibujarla.

## Lo que se ve no cambia

Secuencia en QEMU, capturas tras cada paso, 544 frente a 546: un trazo con el pincel arrastrando el ratón dentro del lienzo,
la tecla `e` (goma, con su aviso), la pantalla al cabo de 1 s, a los 5 s (aviso caducado) y quieta. **Idénticas** en los cinco
momentos. Y `tools/pixeles_iguales.py` con Dibujar: idéntica.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/paint.c`, `src/apps/paint_ia.inc`, `src/apps/paint.h` | `pt_ver` y `paint_version()` |
| `src/ui/gui_fotograma.c` | Dibujar, con versión y copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make perf-check`, la secuencia de arriba y `make soak-check` (la prueba de ventanas de cada ronda abre y cierra Dibujar).
- Aplicar sobre una copia limpia del 545, `--comprobar` y `--revertir` deja los archivos idénticos.
