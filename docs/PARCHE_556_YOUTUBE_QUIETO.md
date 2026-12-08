# Parche 556 — YouTube dice cuándo cambia

<!-- SOMA_556_YOUTUBE_QUIETO -->

Duodécimo parche de la fase 1. YouTube no tenía versión: abierto y quieto, el escritorio lo volvía a pintar entero en cada
latido.

## El cambio

`youtube_version()` (`src/apps/youtube.c`):

- **Mientras algo se mueve** cambia en cada consulta, y la ventana se pinta como hasta ahora: el vídeo reproduciéndose,
  cargando o llenando el búfer, una búsqueda en marcha, la IA trabajando (con sus puntos y su contador de segundos), la ficha del
  vídeo cargándose, o resultados nuevos por adoptar.
- **Quieto**, es un resumen de lo que decide el dibujo y llega de otros hilos (la fase y el estado del reproductor, la posición,
  las miniaturas, los resultados, la ficha, la transcripción, la conversación con la IA, el aviso bajo la barra) más un contador
  que suben todas las funciones de entrada de la ventana y el tic cuando cambia algo (resultados adoptados, vídeo terminado).

YouTube usa el tic para saber que la ventana sigue abierta (si no, a los 4 s corta la descarga). El escritorio llama al tic en
cada latido aunque la ventana no se pinte, así que eso no cambia.

`src/ui/gui_fotograma.c` le da versión y copia de la ventana.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la ventana abierta y quieta)

| | 553 | 556 |
|---|---|---|
| CPU activa | 37,5 % | **14,9 %** |
| Montículo con la ventana abierta (`ram -v`) | 1 KiB | 4.445 KiB |

El ahorro de CPU se paga en memoria: la copia de la ventana (ancho × alto × 4 bytes) mientras está abierta. Al cerrarla se
libera; si no hay memoria para ella, la ventana se pinta en cada latido, como antes.

## Lo que se ve no cambia

| Prueba (544 frente a 556) | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones | YouTube idéntica |
| Abierta, escribir `gatos`, Intro (sin red: error de la búsqueda y aviso de la IA), 4 s de espera, ratón, quieta | idénticas en los seis pasos |

Sin red no se puede reproducir un vídeo en la prueba. Mientras se reproduce, la versión cambia en cada consulta y la ventana se
pinta como siempre.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/youtube.c`, `src/apps/youtube.h` | `youtube_version()`; las funciones de entrada y el tic suben el contador |
| `src/ui/gui_fotograma.c` | YouTube, con versión y en la lista de copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 555, `--comprobar` y `--revertir` deja los archivos idénticos.
