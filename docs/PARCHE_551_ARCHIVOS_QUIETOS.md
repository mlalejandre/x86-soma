# Parche 551 — Archivos dice cuándo cambia

<!-- SOMA_551_ARCHIVOS_QUIETOS -->

Séptimo parche de la fase 1, como 546-550.

## El cambio

`fm_version()` (`src/apps/fm.c`) cambia:

- con cada llamada que puede cambiar el dibujo: iniciar, clic, ratón y rueda, Esc, teclas, portapapeles, ventana nueva o cerrada,
  cambiar de ventana activa;
- al abrir una carpeta y al recargar, **antes y después**: leer un disco puede ceder la CPU (la lección del 549);
- con cada aviso de cambio de otra aplicación (`fm_avisa_cambio`, el Compresor al extraer), que Archivos atiende al dibujar;
- cuando aparece o caduca el aviso de cualquier ventana de Archivos (duran 5 s);
- en cada consulta **mientras el último dibujo haya decodificado una miniatura** de la vista de cuadrícula (se hace una por
  fotograma, al dibujar), para que el escritorio siga dibujando hasta tenerlas todas.

La miniatura del panel de detalles se hace una sola vez al cambiar la selección (con un clic o una tecla), así que no necesita nada
más.

## Medido (`make perf-check`, QEMU TCG, Archivos abierto y quieto, misma sesión)

| | 544 | 551 |
|---|---|---|
| Tiempo en reposo (HLT) | 70 % | **86 %** |
| CPU del anfitrión | 34 % | **17 %** |

## Lo que se ve no cambia

Secuencia en QEMU, 544 frente a 551 (tres capturas por paso): abierto, subir de nivel (`u`), bajar tres veces, vista de cuadrícula
(`v`), moverse, vista de lista, buscar (`/log`), quieto. **Idénticas** en todos los pasos.

Límite de la prueba: en QEMU no hay unidad del usuario, así que Archivos muestra «Mi unidad» vacía (por diseño solo enseña esa
unidad; `archivos /tmp` también abre ahí). Las miniaturas de la cuadrícula siguen el mismo esquema que las del visor de imágenes
(548) y del PDF (549), que sí se probaron, pero en Archivos no se han podido ejercitar.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/fm.c`, `src/apps/fm.h` | `fm_ver`, `fm_pend` y `fm_version()`; abrir carpeta y recargar, con la versión antes y después |
| `src/ui/gui_fotograma.c` | Archivos, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make perf-check`, la secuencia de arriba y `make soak-check` (abre y cierra Archivos en cada ronda).
- Aplicar sobre una copia limpia del 550, `--comprobar` y `--revertir` deja los archivos idénticos.
