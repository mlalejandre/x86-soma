# Parche 555 — Captura, Cámara y Grabadora dicen cuándo cambian

<!-- SOMA_555_MEDIOS_QUIETOS -->

Undécimo parche de la fase 1. Estas tres aplicaciones no tenían versión: abiertas y quietas, el escritorio las volvía a pintar
enteras en cada latido.

## El cambio

Las tres pintan solo a partir de la estructura de estado de su servicio (`scrcap_info`, `camera_info`, `micrec_info`) y de unas
pocas variables de su archivo. Su versión es un resumen de todo eso:

- **Captura** (`capapp_version`): el estado de la captura, el retardo, la escala, las imágenes por segundo y el mensaje.
- **Cámara** (`camapp_version`): el estado de la cámara (con el número de la última imagen de la vista previa y el tiempo
  grabado), los modos, el sonido, el mensaje y los últimos archivos guardados.
- **Grabadora** (`recorder_version`): el estado del micrófono (nivel, tiempo, reproducción), la lista de grabaciones, la
  selección, el desplazamiento, las confirmaciones, el mensaje y el panel de transcripción. Mientras transcribe, los puntos
  animados (cada 150 ms) y los segundos que lleva.

Así la versión cambia en cuanto cambia algo que se ve, sin depender de que cada función se acuerde de subir un contador. La
estructura se pone a cero antes de pedirla, para que los bytes de relleno no cuenten. `src/ui/gui_fotograma.c` las conecta.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la aplicación abierta y quieta)

| | 553 | 555 |
|---|---|---|
| Captura | 38,4 % activa | **12,1 %** |
| Cámara | 37,5 % | **13,1 %** |
| Grabadora | 35,7 % | **14,4 %** |

El ahorro de CPU se paga en memoria: la copia guardada de la ventana (ancho × alto × 4 bytes) mientras está abierta, como en el
554. Al cerrarla se libera; si no hay memoria para ella, la ventana se pinta en cada latido, como antes.

| Montículo con la ventana abierta (`ram -v`) | 553 | 555 |
|---|---|---|
| Captura | 1 KiB | 1.613 KiB |
| Cámara | 1 KiB | 1.685 KiB |
| Grabadora | 1 KiB | 1.774 KiB |

## Lo que se ve no cambia

| Prueba (544 frente a 555) | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones | Captura, Cámara y Grabadora idénticas |
| Captura: abierta, P (imagen), ratón, quieta | idénticas |
| Cámara: abierta, C (encender), espacio (foto), ratón, quieta | idénticas |
| Grabadora: abierta, P, espacio dos veces, L, ratón, quieta | idénticas |

En QEMU no hay cámara, micrófono ni almacén BIGFS, así que las pruebas ven los estados y los mensajes de error, no una grabación
en marcha. La grabación va cubierta porque el tiempo grabado y la imagen de la vista previa están en la estructura de estado.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/capapp.c`, `src/apps/capapp.h` | `capapp_version()` |
| `src/apps/camapp.c`, `src/apps/camapp.h` | `camapp_version()` |
| `src/apps/recorder.c`, `src/apps/recorder.h` | `recorder_version()` |
| `src/ui/gui_fotograma.c` | las tres, con versión y en la lista de copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 554, `--comprobar` y `--revertir` deja los archivos idénticos.
