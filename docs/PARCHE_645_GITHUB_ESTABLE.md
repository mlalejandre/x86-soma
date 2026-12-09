# Parche 645 — GitHub sin sorpresas (y la publicación 641-645)

<!-- SOMA_645_GITHUB_ESTABLE -->

El objetivo es que GitHub no vuelva a ponerse en rojo cuando nadie ha tocado nada, y que cada parche llegue ya comprobado con
los compiladores de GitHub. Además pone al día el README para publicar del 641 al 645. **No necesita `make`**: solo cambia
las comprobaciones, las herramientas y la documentación, no el sistema.

## Por qué fallaba

`ubuntu-latest` es una etiqueta que GitHub mueve a su antojo. Entre el 19 de octubre y el 19 de noviembre de 2026 pasó de
Ubuntu 24.04 (gcc 13) a Ubuntu 26.04 (gcc 15, binutils 2.46, QEMU 10). El mismo código que pasaba empezó a fallar (642).
`macos-latest` hace lo mismo con macOS.

## Qué cambia

**1. Las comprobaciones que cuentan van en máquinas fijas** (`.github/workflows/ci.yml`): `ubuntu-24.04` para compilar,
arrancar y las pruebas, y para el contenedor Debian; y `macos-26` para las pruebas en macOS. Ubuntu 24.04 es exactamente la
máquina en la que se prueban los parches (gcc 13.3 y QEMU 8.2), así que lo que pasa aquí pasa allí.

**2. Un aviso temprano que no bloquea.** El trabajo «Aviso: compilador nuevo» va en `ubuntu-latest` y `macos-latest`: compila
las dos arquitecturas con `-Werror` y ejecuta `make ci`. Lleva `continue-on-error`, así que si falla la ejecución sigue en
verde, y no llega un correo de fallo. En la página de la ejecución se ve en rojo: hay tiempo para arreglarlo antes de mover las
máquinas fijas.

**3. `tools/github_check.py`**: reproduce aquí lo que hará GitHub, con tres compiladores:

| Nombre | Compilador | Qué representa |
|---|---|---|
| `sistema` | gcc 13 de Ubuntu 24.04 | las comprobaciones que cuentan |
| `gcc15` | gcc 15.2 + binutils 2.46 de Ubuntu 26.04 | el aviso (`ubuntu-latest`) |
| `gcc12` | gcc 12 (o el propio contenedor, si hay Docker) | el contenedor Debian del `Dockerfile` |

- Modo rápido (en cada parche, 10-20 minutos): x86_64 y aarch64 con `-Werror`, `size-check` y arranques, con cada compilador.
- `--completo` (antes de publicar, 2-3 horas): además `make ci` con el gcc de GitHub y con gcc 15, todas las pruebas de QEMU de
  la CI (`prueba_aarch64`, `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check`, `soak-check`) y, con `--clang`, `make ci`
  con clang, lo más parecido a macOS.
- Cada compilador trabaja en su copia del árbol, que se actualiza solo con lo que cambia: la segunda vez es mucho más rápido.
- Busca los fallos en **toda** la salida (errores del compilador, del ensamblador y del enlazador, y `ERROR al compilar` de
  `lote_cc`), no solo en la última línea. Solo da por bueno «`TODO BIEN`» (salida 0); si falta un compilador, sale 2.
- Informe completo en `build/github_check.txt`.

**4. `tools/compiladores_github.sh`** instala gcc 12 y gcc 15 sin tocar el compilador del sistema (en `/opt/soma-cc`, en un
minuto). gcc 15 sale de los paquetes de Ubuntu 26.04, desempaquetados sin instalar.

**5. Instrucciones en `CLAUDE.md`** para las siguientes iteraciones: `github_check` en verde en cada parche y `--completo` antes de
publicar; lo que gcc 14 y gcc 15 ya no perdonan; y qué hacer cuando el aviso se ponga en rojo.

**6. Limpieza.** Los parches 643 y 644 dejaron por error cinco archivos `a-*.d` en la raíz (dependencias de una compilación
de prueba). Se borran, y `.gitignore` los evita.

**7. README y exportadores.** Aviso de la publicación 641-645 y temas `github` y `arranque` en
`tools/exporta_para_claude.py`.

## Los tres fallos de la subida del 642 (prioridad 0)

Con el 642, GitHub ya compilaba en todas partes (el contenedor Debian y aarch64, en verde). Quedaban tres fallos, que aparecían
porque las máquinas `*-latest` habían cambiado:

| Comprobación | Qué pasaba | Arreglo |
|---|---|---|
| Pruebas en host (macOS) | `test_lanzador_emb_278` esperaba 10 s una respuesta del lanzador y no llegaba. El lanzador ya aceptaba conexiones, pero antes de atenderlas preparaba el certificado TLS (573): averiguar las IP del equipo (en el macOS de GitHub, buscar el propio nombre tarda mucho) y ejecutar openssl. | `tools/soma_lanzador.py` prepara el TLS **en un hilo, después** de empezar a atender por HTTP; `/v1/certificado` aparece en cuanto está. Las cuatro pruebas que arrancan el lanzador lo hacen sin TLS (`SOMA_IA_TLS=0`, no lo prueban y así no escriben en la carpeta personal ni abren el 8443), y dos que pasaban su salida a un tubo que nadie leía la mandan a un archivo. |
| Pruebas en host (Ubuntu) | La máquina Ubuntu 26.04 de GitHub ya no trae `ffmpeg`, y `test_sbc_608` lo ejecutaba sin mirar si estaba: `FileNotFoundError`. | Mira antes si está (`shutil.which`) y, si no, se omite como las demás pruebas con ffmpeg. Las otras cuatro (`test_h264_616`, `test_aac_625`, `test_yt_service_250`, `test_video`) ya lo hacían: comprobado sin ffmpeg. |
| Compilar y arrancar x86_64 | `fault-check` falló en Ubuntu 26.04 (QEMU 10). En Ubuntu 24.04 (QEMU 8.2) pasan sus 21 apartados. | Con las máquinas fijas, esta comprobación vuelve a Ubuntu 24.04. El QEMU 10 de Ubuntu 26.04 necesita una glibc más nueva que la de aquí y no se puede reproducir. El aviso no ejecuta `fault-check`: si algún día hay que pasar a 26.04, antes se mira con el registro completo. |

También se quita el aviso «Node.js 20 is deprecated»: `actions/checkout@v4` pasa a `@v5`.

Además, todas las pruebas del anfitrión se han ejecutado con Python 3.15, el del macOS de GitHub. Así aparecieron otros dos
fallos que GitHub aún no había llegado a ver:

- `test_doc_fmt_445`: sin PIL, el JPEG de la prueba es solo una cabecera y LibreOffice no lo dibuja en el PDF. Ahora, en ese
  caso, espera tres imágenes y no cuatro.
- `test_grub_492` (lo rompió el 643): esperaba como mucho una línea `module` antes de `boot`, y ya hay dos (fuentes y
  programas). Es justo lo que `github_check --completo` habría encontrado antes de entregar el 643.

## Pruebas

- `tests/test_github_ci_645.py` (en `make ci`; sin PyYAML, que en macOS no está) comprueba:
  - que lo que cuenta en `ci.yml` usa máquinas fijas;
  - que solo el aviso sigue a `*-latest` y que no bloquea;
  - que ningún `name` con «: » va sin comillas;
  - que el detector de `github_check` encuentra los errores reales del 637-642 y no confunde una orden con `-Werror` con un error.
- `python3 tools/github_check.py` sobre el 645: `TODO BIEN` con los tres compiladores.
