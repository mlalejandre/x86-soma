# Parche 548 — El visor de imágenes dice cuándo cambia

<!-- SOMA_548_IMAGENES_QUIETAS -->

Cuarto parche de la fase 1, como el 546 (Dibujar) y el 547 (Terminal).

## El cambio

`imgview_version()` (`src/apps/imgview.c`):

- sube con cada llamada que puede cambiar el dibujo: abrir un archivo, iniciar, clic, ratón (también la rueda), teclas,
  portapapeles, ventana nueva o cerrada, y cambiar de ventana activa;
- **las miniaturas de la galería se hacen al dibujar, dos por fotograma**. Si la ventana se sirviera de su copia guardada, las que
  faltan no llegarían a hacerse. Por eso, mientras el último dibujo haya hecho alguna miniatura, la versión cambia en cada consulta
  y el escritorio sigue dibujando; cuando ya no queda ninguna, se queda quieta.

El visor no tiene hilos propios ni nada que dependa del reloj al dibujar. `src/ui/gui_fotograma.c` lo añade a las aplicaciones
con versión (ya estaba entre las que guardan copia de su ventana).

## Medido (`make perf-check`, QEMU TCG, el visor abierto y quieto; las dos columnas en la misma sesión)

| | 544 | 548 |
|---|---|---|
| Tiempo en reposo (HLT) | 63 % | **84 %** |
| CPU del anfitrión | 41 % | **18 %** |

## Lo que se ve no cambia

Secuencia en QEMU, 544 frente a 548 (tres capturas por paso): abierto, imagen siguiente (`n`), zoom (`+` dos veces), girar
(`r`), fondo (`b`), ocultar y mostrar la galería (`g` dos veces, que la vuelve a leer y rehace las miniaturas), quieto. **Idénticas**
en los ocho pasos, con las miniaturas.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/imgview.c`, `src/apps/imgview.h` | `iv_ver`, `iv_pend` e `imgview_version()` |
| `src/ui/gui_fotograma.c` | el visor, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make perf-check`, la secuencia de arriba y `make soak-check` (abre y cierra el visor en cada ronda).
- Aplicar sobre una copia limpia del 547, `--comprobar` y `--revertir` deja los archivos idénticos.
