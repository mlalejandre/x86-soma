# Parche 557 — Media dice cuándo cambia

<!-- SOMA_557_MEDIA_QUIETA -->

Decimotercer parche de la fase 1. SOMA Media no tenía versión: abierta y quieta, el escritorio la volvía a pintar entera en cada
latido.

## El cambio

`media_version()` (`src/apps/media.c`):

- **Reproduciendo, cargando o esperando datos** cambia en cada consulta, y la ventana se pinta como hasta ahora.
- **Parada, en pausa o terminada** es un resumen de lo que pinta y escribe el hilo reproductor (estado, posición, duración, imagen
  actual, medidores de audio, contadores, aviso, archivo) más un contador que suben las funciones de entrada (reproducir, pausa,
  parar, saltar, clic, tecla, orden) y la búsqueda de archivos.

Media usaba su propio dibujo como señal de que la ventana sigue abierta: si deja de pintarse unos segundos, el reproductor se
para («Ventana cerrada: reproducción detenida»). Como ahora puede no pintarse, la consulta de versión da también esa señal. El
escritorio pregunta la versión de cada ventana visible en cada latido, así que la señal llega igual que antes.

`src/ui/gui_fotograma.c` le da versión y copia de la ventana.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la ventana abierta y quieta)

| | 553 | 557 |
|---|---|---|
| CPU activa | 33,1 % | **16,5 %** |
| Montículo con la ventana abierta (`ram -v`) | 1 KiB | 1.969 KiB |

El ahorro de CPU se paga en memoria: la copia de la ventana mientras está abierta. Al cerrarla se libera; si no hay memoria para
ella, la ventana se pinta en cada latido, como antes.

## Lo que se ve no cambia

| Prueba (544 frente a 557) | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones | Media idéntica |
| Abierta, espacio, N, S, ratón, quieta | idénticas en los seis pasos |

En QEMU no hay vídeos ni audio en la biblioteca, así que la prueba no reproduce nada. Mientras reproduce, la versión cambia en cada
consulta y la ventana se pinta como siempre.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/media.c`, `src/apps/media.h` | `media_version()`; las funciones de entrada suben el contador |
| `src/ui/gui_fotograma.c` | Media, con versión y en la lista de copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 556, `--comprobar` y `--revertir` deja los archivos idénticos.
