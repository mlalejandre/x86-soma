# Parche 571 — Fuzzers para lo que llega de fuera: discos, comprimidos, consolas y partituras

<!-- SOMA_571_FUZZ_ARCHIVOS -->

Hallazgo S3 del informe: varios analizadores de datos externos corren en ring 0 y solo FAT tenía fuzzer. Un pendrive, un archivo
descargado, una ROM o una partida guardada preparados a propósito podían llegar a código que nunca se había probado con datos rotos.

## Los fuzzers

| Fuzzer | Qué estropea | Qué hace con ello |
|---|---|---|
| `tests/fuzz_discos_571.c` | exFAT (creado ahí mismo con `exfat_format`), NTFS y ext4 (las imágenes guardadas de los parches 408 y 409): de 1 a 6 cambios en sectores con datos (en NTFS, solo el arranque, los registros FILE y los bloques INDX) | montar, recorrer todo el árbol (8 niveles), leer cada archivo entero y `stat` |
| `tests/fuzz_archivos_571.c` + `.py` | 34 muestras: ZIP (deflate y guardado), TAR, TAR.GZ, TAR.XZ, GZ, XZ, BZ2, cinco 7z (LZMA2, BCJ, BZip2, Deflate, con contraseña; si está `py7zr`) y los 22 RAR 4 y 5 del parche 462. Cortadas, con bytes cambiados en las cabeceras o en medio, o con trozos al azar | abrir con la capa del sistema de verdad (`arc.c`), listar y extraer |
| `tests/fuzz_consolas_571.c` | ROM de NES, Master System, Super Nintendo y Mega Drive (cabecera y código) y sus partidas guardadas; partituras ABC | cargar y jugar 3 cuadros; cargar la partida y jugar 2; leer el ABC y volver a escribirlo |

Todo con ASan y UBSan; un bucle sin fin cuenta como fallo. Al fallar queda la entrada estropeada en `build/fuzz/` para
reproducirlo. `make fuzz-archivos` hace la pasada larga (100.000 por sistema de archivos, 2.000 por muestra de comprimido y 20.000
por consola; `FUZZ_DISCOS`, `FUZZ_COMPRIMIDOS`, `FUZZ_CONSOLAS`, `FUZZ_SEED`). `make test` hace una pasada corta (~75 s).

## Lo que encontró (y queda arreglado)

| Dónde | Fallo | Arreglo |
|---|---|---|
| `src/core/ntfs.c`, `atr_es` | el nombre de un atributo se comparaba con un desplazamiento leído del disco sin mirar si cabía en el atributo: lectura fuera del registro | `atr_es` recibe el largo del atributo y comprueba `desplazamiento + nombre <= largo` |
| `src/core/ntfs.c`, `nodo` | `o + 16` y `o + el` en 32 bits con `o` leído del disco: con un valor cercano a 4 GiB la suma daba la vuelta y se leía muy lejos (SEGV) | las comparaciones en 64 bits |
| `src/core/ntfs.c`, `atr_lee` | con un atributo mal formado tras otros ya leídos, se salía sin liberar lo leído (fuga de memoria en cada intento) | se libera antes de salir |
| `src/core/ntfs.c`, `atr_anade` y `lee_comprimido` | suma que podía dar la vuelta; desplazamiento de 32 bits por un valor del disco antes de comprobarlo | suma en 64 bits; se comprueba antes de desplazar |
| `src/apps/snes_apu.c` y `snes.c` | una partida guardada dañada con la posición de una voz negativa leía fuera de su tabla de 12 muestras | índice sin signo; al cargar la partida, los índices de las voces y del eco se devuelven a su rango |
| `src/apps/nes.c` | partida dañada: desplazamiento negativo con el registro x fuera de sus 3 bits; contador del envolvente negativo que se desbordaba | `x & 7`; un contador negativo recarga |
| `src/apps/md_m68k.c` | al arrancar, la pila y el PC iniciales se formaban desplazando un `int` 16 bits (indefinido con ROM de vectores altos) | se desplaza como `uint32_t` |

Con datos buenos todo da exactamente lo mismo: cada arreglo solo cambia lo que pasa con valores que un volumen, una ROM o una
partida válidos no tienen.

## Resultado

- `make fuzz-archivos FUZZ_SEED=7`: exFAT, NTFS y ext4, 100.000 iteraciones limpias cada uno; 34 muestras de comprimidos, 2.000
  cada una; ABC, Mega Drive, NES, Master System y Super Nintendo, 20.000 cada una.
- Sin regresiones: `test_ntfs_408` (con su fuzz de 300 imágenes), `test_nes_379`, `test_snes_380`, `test_md_372`, `test_sms_378`.

## Archivos

| Archivo | Cambio |
|---|---|
| `tests/fuzz_discos_571.c`, `tests/fuzz_archivos_571.c`, `tests/fuzz_archivos_571.py`, `tests/fuzz_consolas_571.c` | nuevos |
| `Makefile` | `fuzz-archivos` y su pasada corta en `make test` |
| `src/core/ntfs.c`, `src/apps/snes_apu.c`, `src/apps/snes.c`, `src/apps/nes.c`, `src/apps/md_m68k.c` | los arreglos |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

Necesita `make` (cambian el lector de NTFS y los emuladores).
