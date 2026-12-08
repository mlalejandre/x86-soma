# Parche 559 — Ajustes dice cuándo cambia (en sus páginas sin datos vivos)

<!-- SOMA_559_AJUSTES_QUIETOS -->

Decimoquinto parche de la fase 1. Ajustes ya guardaba copia de su ventana, pero sin versión: la copia caducaba a los 70 ms, y
abierta y quieta el escritorio la volvía a pintar casi en cada latido.

## El cambio

Revisadas sus trece páginas, una por una, según lo que consultan al pintarse:

| Páginas | Qué muestran | Versión |
|---|---|---|
| Redes, IA, Voz, Sonido, Sistema, LCM, Fecha y hora | datos vivos (enlaces y WiFi, descargas de modelos, micrófono, tiempo encendido, lo aprendido, el reloj al segundo) | cambia en cada consulta: se pintan como hasta ahora |
| Apariencia, Fuentes, Pantalla, Iconos, Acerca de, Avisos | solo configuración | resumen de lo que leen más un contador |

En las páginas sin datos vivos, la versión resume también lo que puede cambiar desde fuera de la ventana: la fuente del escritorio
y la de la interfaz, el número de fuentes, la barra arriba o abajo, la resolución, la velocidad del puntero, los avisos de la
Agenda, la opacidad y el mensaje del pie. El contador lo suben las funciones de entrada (clic, ratón, rueda, tecla), las órdenes
`ajustes <página>` de la consola y la carga de `/etc/ui.conf`.

`src/ui/gui_fotograma.c` le da versión (ya estaba en la lista de copia).

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la página Apariencia, quieta, cada versión arrancada sola)

| | 544 | 559 |
|---|---|---|
| CPU activa | 37,2 % | **15,9 %** |
| Montículo con la ventana abierta | 1.702 KiB | 1.702 KiB (la copia ya existía) |

Con una página de datos vivos delante, el consumo es el de antes.

## Lo que se ve no cambia

| Prueba (544 frente a 559) | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones | Ajustes idéntica |
| Abierta, `-`, `+`, y un clic en Fuentes, Pantalla, Iconos, Sistema, Acerca de, Avisos, Fecha y hora, Redes y Apariencia, quieta | idénticas salvo la posición exacta del puntero en algún paso y las cifras vivas de Sistema, que también cambian entre dos ejecuciones del 544 |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/settings.c`, `src/apps/settings.h` | `settings_version()`; las funciones de entrada y los `ajustes <página>` suben el contador |
| `src/ui/gui_fotograma.c` | Ajustes, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 558, `--comprobar` y `--revertir` deja los archivos idénticos.
