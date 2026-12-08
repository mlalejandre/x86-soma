# Parche 563 — La versión de Ajustes, sin recorrer las fuentes

<!-- SOMA_563_AJUSTES_FUENTE -->

Corrección de un coste que añadió el parche 559. La versión de Ajustes resumía, entre otras cosas, la posición de la fuente del
escritorio en la lista ordenada (`desk_sel()`), que recorre todas las fuentes. La versión se consulta en cada latido: con Ajustes
abierto y quieto, esa búsqueda se llevaba el 5 % de la CPU (`font_get_sorted_id` en el perfil).

Ahora resume la fuente elegida (`font_get_current()`, una variable). Dicen lo mismo: la posición en la lista solo cambia si cambia
la fuente elegida o la lista, y el número de fuentes (`font_get_count()`) ya estaba en el resumen.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, Ajustes en Apariencia, quieta)

| | 562 | 563 |
|---|---|---|
| CPU activa | 13,2 % | **7,0 %** |
| `font_get_sorted_id` en las muestras | 5,3 % | — |

## Lo que se ve no cambia

El recorrido por las páginas de Ajustes (el de `docs/PARCHE_559_AJUSTES_QUIETOS.md`) sale idéntico al 544, salvo la posición
exacta del puntero en algún paso y las cifras vivas de Sistema, que también cambian entre dos ejecuciones del 544.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/settings.c` | `settings_version()` usa `font_get_current()` |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Aplicar sobre una copia limpia del 562, `--comprobar` y `--revertir` deja los archivos idénticos.
