# Parche 430 · Listo para publicar en GitHub (parches 387 a 429)

Lo publicado en GitHub llega hasta el 386. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después (sobre todo El Minero, la seguridad de la sesión y el asistente de primeros pasos) y deja la CI en verde: se ha repetido
en local cada paso del workflow.

## Lo que comprueba GitHub, repetido aquí

Todo en un Ubuntu 26.04 montado con `debootstrap` (gcc 15.2 y Python 3.14, como `ubuntu-latest`), salvo lo que se dice:

| Paso de `.github/workflows/ci.yml` | Resultado en local |
|---|---|
| `make ci` (`make test STRICT=1` + `tools/audit.py --strict`) | 228 grupos, 0 fallos; auditoría limpia. Las pruebas nuevas de El Minero, con ntfs-3g y e2fsprogs de verdad |
| … sin ntfs-3g (`SOMA_SIN_HERRAMIENTAS=1`, como un `ubuntu-latest` que no lo traiga) | `test_ntfsw_428` falla: por eso el paso nuevo |
| … con clang (Ubuntu 24.04, clang 18; macOS lo hace la CI) | 218 de 228 grupos bien, también las de El Minero. Los 10 que enlazan el motor web (`test_jsrun_274`, `test_web_*`) no arrancan en ese Linux: «unexpected PLT reloc type» del cargador. Pasa igual con el 386 publicado, así que no es de estos parches |
| `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1`, desde cero | sin un aviso |
| El C con gcc 12 (el del contenedor Debian del trabajo `docker-build`; el C++ con g++ 13) | sin un aviso |
| `size-check SIZE_FALLAR=90` | 75,5 % del límite (34,7 de 46 MiB) |
| `boot-smoke` (x86_64 y aarch64), `prueba_aarch64.py` (22 órdenes por la consola serie), `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check`, `soak-check` | todo bien |

Además, en local, las pruebas de El Minero en QEMU (`tests/prueba_minero_421.py` y `tests/prueba_minero_429.py`) y
`tests/test_ntfsw_428.py` con FUSE (montando con ntfs-3g), que la CI no puede hacer.

## Arreglo para que no falle

**`make ci` en Ubuntu necesita ntfs-3g.** `tests/test_ntfsw_428.py` (el motor que escribe en NTFS) se exige en Linux x86_64, como
las pruebas de ext4 con e2fsprogs, y necesita `mkntfs`, `ntfscat`, `ntfsfix` y `ntfsresize`. El 428 las instaló en el trabajo
que compila y arranca, pero `make ci` corre en otro (`host-tests`), y la imagen de `ubuntu-latest` no las trae garantizadas: sin
ellas la prueba para con «hacen falta mkntfs, ntfscat, ntfsfix, ntfsresize (ntfs-3g)». Ahora ese trabajo las instala antes de
`make ci`, solo en Ubuntu; en macOS la prueba se omite, como siempre.

## README

- Arriba, junto al aviso de la pre-beta: qué trae esta publicación.
- Secciones nuevas: **El Minero** (qué lee y escribe de cada sistema de archivos, qué hace, las órdenes y cómo se prueba),
  **Bloqueo, llavero y lo que un agente no puede hacer** (394, 395, 387, 397, 398, 388, 390, 389, 391 y 392), **Primeros pasos:
  el asistente** (400 a 403 y 406) y **La IA de un servidor de tu red, sin teclear claves** (410 a 412).
- En el escritorio, la fluidez (396, 404, 405 y 407); en las aplicaciones, El Minero y el Asistente; en el almacenamiento, el
  SRCFS seguido (426); en *Pruebas*, las herramientas que piden las pruebas de El Minero y `soak-check`; en la estructura, los
  archivos nuevos de `src/core` y `src/apps`.

## Exportadores

| Exportador | Temas nuevos |
|---|---|
| `exportar_txt.py` | `minero`, `seguridad`, `primeros`, `iaservidor`, `fluidez` |
| `tools/exporta_para_claude.py` | `minero`, `seguridad`, `primeros`, `iaservidor`, `fluidez` |

Probados los diez: ninguno lleva un `.conf`, una clave ni las imágenes de prueba (`*.img.gz.b64`).

## Antes de subir

```
python3 subir_github.py --comprobar
```

Entre los parches nuevos tienen que aparecer del 387 al 430. Desde el 386 no se ha borrado ni renombrado ningún archivo, así que
`subir_github.py` no debería echar nada en falta. Si quieres que la imagen ya compilada de `imagen/` lleve esta versión,
regenérala antes con `python3 construyeimagen.py --carpeta`.
