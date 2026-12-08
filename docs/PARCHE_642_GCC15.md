# Parche 642 — GitHub con gcc 15 (prioridad 0)

<!-- SOMA_642_GCC15 -->

GitHub Actions ha cambiado la máquina de `ubuntu-latest`: ahora trae **gcc 15** (antes, gcc 13) y binutils 2.45. Con el
compilador nuevo, lo publicado (640) fallaba en casi todas las comprobaciones: compilar x86_64, compilar aarch64, el contenedor
Debian (gcc 12) y `make ci`. En macOS la ejecución se canceló. **Necesita `make`.**

## Lo que fallaba y cómo se arregla

| Comprobación | Qué pasaba | Arreglo |
|---|---|---|
| Compilar x86_64 y aarch64 (gcc 15) | En `red.c` y `smb.c`, gcc 15 creía que `put()` podía escribir antes del principio del búfer (`writing 1 byte into a region of size 0`, `-Werror=stringop-overflow`). No era así, pero el código no le dejaba verlo: el cero final se escribía en `o[cap - 1]` cuando la posición ya estaba fuera. | `put()` se reescribe para que el límite se vea a simple vista. Hace exactamente lo mismo: si la posición ya está fuera, pone el cero en el último byte y no avanza. Hay 19 copias de la misma función en otros archivos, y se cambian todas, porque cualquier día otra versión del compilador las mira igual. |
| Compilar x86_64 (gcc 15) y el contenedor Debian (gcc 12) | En `montaje_guarda`, el nombre del archivo del proyecto se construía a mano, y `def[p] = 0` podía caer, según el compilador, una posición después del final de `def[192]`. | El nombre se construye con `soma_str_put`, que nunca se sale del búfer. `def` empieza vacío. |
| `make ci` en Ubuntu (gcc 15) | `tests/test_fuentes_517.c` usaba `fb_draw_mask8` (la imitación de la prueba) antes de declararla. Desde gcc 14 esto ya no es un aviso sino un error, aunque se compile con `-w`. | Se declara antes de incluir `vfont.h`. |
| (la misma prueba) | Dos textos de prueba tenían escapes `\x` seguidos de una letra que también es cifra hexadecimal (`\x91and`, `\xbfcomi`): el compilador los leía como un solo número demasiado grande. | Se parte la cadena justo después del escape. El texto es el mismo. |

## Cómo se ha comprobado

Con los compiladores de GitHub (gcc 15.2 y binutils 2.45 de Ubuntu, sacados del archivo de Ubuntu) y con gcc 12, que es el del
contenedor Debian:

- `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1` con gcc 15, sin errores;
- `make ARCH=x86_64 WERROR=1` con gcc 12, sin errores;
- `size-check SIZE_FALLAR=90` y `boot-smoke` en las dos arquitecturas, con la imagen de gcc 15;
- `make ci` completo con gcc 15 (pruebas con ASan y UBSan, `-Werror` y la auditoría estricta);
- y con el gcc 13 de antes, todo lo que ya pasaba sigue pasando.

Lo único que no se puede probar aquí es macOS (clang de Apple). Los cambios no tocan nada propio de clang.
