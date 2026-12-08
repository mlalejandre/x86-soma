# Parche 553 — El Maquetador dice cuándo cambia

<!-- SOMA_553_MAQUETADOR_QUIETO -->

Noveno parche de la fase 1. La ventana propia del Maquetador (la que se abre desde Horizonte o el dock, «Maquetador») no tenía
versión: con un documento abierto y sin tocar nada, el escritorio la copiaba entera en cada latido y la CPU estaba activa un
tercio del tiempo.

## El cambio

- El Maquetador ya tenía `layout_version()` desde el parche 457, para que el Procesador de textos supiera cuándo repintar su
  vista maquetada. Esa versión subía con los mensajes de estado, la exportación, el zoom y la vista, pero no con la entrada de
  la propia ventana. Ahora sube también en `layout_init`, `layout_handle_click`, `layout_mouse`, `layout_escape`,
  `layout_clip_op` y `layout_handle_key`, y al abrir un archivo (antes y después de leerlo, porque leer cede la CPU).
- `src/ui/gui_fotograma.c`: la ventana del Maquetador, con esa versión.

Los campos de texto del Maquetador no tienen cursor que parpadee, así que no hace falta nada más.

## Medido (QEMU TCG, `demo_web.html` abierto en la ventana del Maquetador, quieta; muestreo de HLT por el monitor)

| | 544 | 553 |
|---|---|---|
| CPU activa | 33-35 % | **12 %** |

## Lo que se ve

| Prueba | Resultado |
|---|---|
| `latex /workspace/demo_web.html` (Procesador de textos): abierto, AvPág, zoom +, zoom −, RePág, quieto | idénticas en los seis pasos |
| Ventana del Maquetador desde Horizonte: abrir, AvPág, zoom + | idénticas |
| La misma, después de Tab (pasa a ver la fuente) | distinta: ver abajo |

El Maquetador y la vista maquetada del Procesador de textos comparten el estado. Al pulsar Tab en el Maquetador, los dos pasan a
ver la fuente. En el 544, el Procesador de textos que quedaba detrás seguía mostrando la página anterior hasta que algo lo
obligaba a repintarse, porque esa tecla no subía la versión. En el 553 los dos coinciden. Es la única diferencia, y es una
corrección de algo que se veía mal.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/layout.c` | la versión sube con la entrada de la ventana y al abrir un archivo |
| `src/ui/gui_fotograma.c` | la ventana del Maquetador, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 552, `--comprobar` y `--revertir` deja los archivos idénticos.
