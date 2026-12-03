# Parche 467 · Listo para publicar en GitHub (parches 431 a 466)

Lo publicado en GitHub llega hasta el 430. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después (el Procesador de textos completo, el Compresor, las Partituras con IA, la Wikipedia sin conexión, la red local y los
problemas paso a paso de la Calculadora), añade una guía para seguir el proyecto con Claude y deja la CI en verde: se ha repetido
en local cada paso del workflow.

## Lo que comprueba GitHub, repetido aquí

| Paso de `.github/workflows/ci.yml` | Resultado en local |
|---|---|
| `make ci` (`make test STRICT=1` + `tools/audit.py --strict`) | 152 grupos, 0 fallos; auditoría limpia |
| … con clang (Ubuntu 24.04, clang 18, sin ASan: aquí no está su biblioteca) las pruebas del 431 al 466 y las que tocan | 54 grupos bien (una caía: ver abajo) |
| … compiladas para ARM (`clang --target=aarch64-linux-gnu -fsigned-char`, como el Mac de la CI) todas las pruebas | todas compilan salvo las que ya se omiten fuera de x86_64 y las 3 de la I219 (ver abajo). Las que usan `__builtin_setjmp` no compilan para Linux ARM pero sí en macOS (ya pasaban en la CI del 430) |
| `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1`, desde cero | sin un aviso |
| `size-check SIZE_FALLAR=90` | 81,8 % del límite (37,6 de 46 MiB; quedan 8,4) |
| `boot-smoke` (x86_64 y aarch64), `prueba_aarch64.py` (22 órdenes por la consola serie) | bien |
| `cpu-matrix` | bien (la primera vez `-cpu max` tardó demasiado con la máquina ocupada; repetido, bien) |
| `sbx-check`, `idle-check`, `soak-check` | bien |
| `fault-check` | fallaba (ver abajo); con el arreglo, los 21 casos bien |

El trabajo `docker-build` (Debian bookworm, gcc 12) no se ha podido repetir aquí: no hay Docker ni gcc 12. El C se ha compilado
con gcc 13 y clang 18 sin avisos, y desde el 430 no ha cambiado el `Dockerfile` ni las banderas de compilación.

## Arreglo para que no falle

**`fault-check`: `media list`.** El 435 (Media) hizo que la lista mire también las carpetas Videos, Audio y Descargas, y el texto
de la orden pasó de «4 archivo(s) de audio/video en BIGFS» a «… (carpetas Videos, Audio y Descargas, y BIGFS)».
`tools/fault_check.py` esperaba el texto viejo y daba «media list no encuentra los 4 archivos». Ahora espera
«4 archivo(s) de audio/video», que vale con los dos. En `CLAUDE.md` queda la regla: antes de cambiar un mensaje de la consola,
buscar quién lo espera en `tools/` y `tests/`.

**Las pruebas de la Ethernet I219 en el Mac.** `test_e1000e_441`, `_442` y `_443` incluyen el driver (`e1000e.c`), que lleva
`pause`, `mfence`, `lfence` y `clflush`: en el Mac con Apple Silicon de la CI no compilan. Ahora solo corren en x86_64 y en otro
equipo dicen «SE OMITE», como la del WiFi (`test_iwl_rx_447`).

**Partituras sin inicializar en dos pruebas.** `pt_carga`, `pt_de_midi` y `pt_de_musicxml` sustituyen la partitura que se les
pasa (liberan la que tenga). `test_partitura_451` y `test_partitura_gui_451` les pasaban una sin inicializar: con gcc y ASan
salía bien por suerte; con clang se caía al liberar basura. Ahora empiezan a ceros, y `partitura.h` lo dice.

## Documentación

- **README**: el aviso de esta publicación arriba (el del 430 pasa a «Publicación anterior»); secciones nuevas **Wikipedia sin
  conexión** (438) y **Red local** (437 y 450); en las aplicaciones, Media (435), los archivos .py/.c/.js (436), Wikipedia, Red
  local y las consolas en el núcleo (449); Noticias que busca con IA (432 y 433); el hardware nuevo (Ethernet I219, WiFi n/ac,
  rueda del ratón y apagado: 441 a 443 y 434); las marcas del Procesador (431, 439 y 440); la estructura con los archivos nuevos.
- **`CLAUDE.md`** (nuevo): lo que hace falta saber para seguir el proyecto en una conversación nueva con Claude: qué es SOMA, mapa
  del código y piezas que se repiten, cómo se compila y se prueba, qué hace la CI, lo que rompe la CI de macOS, cómo son los
  parches, las reglas de diseño, el estado y lo pendiente, y por dónde empezar una tarea. Claude Code lo lee solo al abrir el
  repositorio; en claude.ai basta con pedirle que lo lea primero.
- **`docs/INDICE.md`** (nuevo): un renglón por documento de parche (número, título y archivo), generado por
  `python3 tools/indice_docs.py`; con `--comprobar` dice si está al día sin tocar nada.
- **`CHANGELOG.md`**: el apartado de este parche.

## Exportadores

| Exportador | Temas nuevos |
|---|---|
| `exportar_txt.py` | `compresor`, `partituras`, `problemas`, `wiki`, `redlocal`, `procesador` |
| `tools/exporta_para_claude.py` | `compresor`, `partituras`, `problemas`, `wiki`, `redlocal`, `procesador` |

Probados los doce: 183 archivos distintos entre todos, ninguno es un `.conf`, una clave ni una imagen de prueba (`*.img.gz.b64`).

## Antes de subir

```
python3 subir_github.py --comprobar
```

Entre los parches nuevos tienen que aparecer del 431 al 467. Desde el 430 no se ha borrado ni renombrado ningún archivo (202 nuevos y 94
cambiados), así que `subir_github.py` no debería echar nada en falta. Si quieres que la imagen ya compilada de
`imagen/` lleve esta versión, regenérala antes con `python3 construyeimagen.py --carpeta`.

## Para la próxima conversación con Claude

Con el repositorio en GitHub, basta con darle el enlace y pedirle que empiece por `CLAUDE.md`; para un tema concreto,
`docs/INDICE.md` lleva al documento de cada parche y los exportadores (`--tema problemas`, `--tema procesador`...) preparan los
archivos justos en un `.txt`.
