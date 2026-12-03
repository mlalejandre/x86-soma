# Parche 453: las fuentes del sistema vuelven a caber (SRCFS v03, bloques LZMA)

## El problema

SOMA guarda su propio código fuente en el disco (SRCFS) para leerlo en marcha (`src_ls`, `src_cat`, `src_grep`, el agente). La
región mide 4 MiB (LBA 8192–16383) y está **pegada a BIGFS**, el almacén de archivos grandes, que empieza en el LBA 16384 en
todos los discos: no puede crecer sin mover los archivos de todo el mundo. Comprimidas archivo a archivo con zlib, las fuentes de
x86_64 ocupaban ya 4029 de 4032 KiB: el siguiente parche con código habría dejado fuera, la primera, la tabla de la fuente
vectorial (`vfont_data.h`, 1,7 MB), y después código.

## Las opciones que se miraron

| Opción | Resultado |
|---|---|
| Dejar fuera `vfont_data.h` | pierde funcionalidad (el agente ya no puede leer esa tabla) y solo aplaza el problema |
| Agrandar la región | exige mover BIGFS: rompe los discos existentes |
| zlib en bloques (sin tocar el núcleo) | 3776 KiB: un 6 % menos, poco margen |
| zlib con diccionario común | parecido, y hace falta cambiar el descompresor |
| **LZMA en bloques de 512 KiB** | **3159 KiB: un 22 % menos, ~870 KiB libres** |

## Qué cambia

- **Formato `SRCFSv03`**: las fuentes, por orden de ruta (las de una carpeta se parecen y comprimen juntas), van en bloques de
  ~512 KiB; un archivo mayor (la tabla de la fuente vectorial) va solo en el suyo. Cada bloque está comprimido con **LZMA** (el de
  xz y 7-Zip, `lc=3 lp=0 pb=0`) y lleva su **CRC-32**. La entrada de cada archivo dice su bloque y dónde empieza dentro.
- **Núcleo** (`src/fs/srcfs.c`): lee la tabla de bloques; para leer una fuente descomprime su bloque y guarda en memoria los **dos
  últimos** (paginar con `src_cat` o buscar en archivos vecinos no repite trabajo). Comprueba todo: bloque fuera de la región,
  tamaños imposibles, método desconocido o CRC que no cuadra → error. Los discos `SRCFSv01` y `SRCFSv02` se siguen leyendo.
- **Descompresor propio** (`src/apps/lzma_dec.c`, unas 150 líneas, según la especificación de referencia de LZMA): sin memoria
  dinámica, cada lectura y escritura comprobada. En x86_64 corre en el **servicio aislado zdec** (ring 3, nueva operación
  `SBX_LZMA_DECODE`), como ya el zlib y el zstd: unos datos malintencionados solo pueden tumbar ese proceso. En aarch64 (sin
  modo usuario todavía) se llama directamente, como los demás descompresores.
- **Empaquetador** (`ejecutar.py`): `lzma` es de la biblioteca estándar de Python (si faltara, comprime los bloques con zlib, que
  también cabe). Un hilo por bloque: liblzma suelta el GIL y en un Mac de varios núcleos tarda menos de un segundo.

## Velocidad

El descompresor va a ~85 MB/s: un bloque de 512 KiB en ~6 ms, la tabla grande (1,7 MB) en ~20 ms; antes, cada archivo se
inflaba por separado. En el uso normal (abrir un archivo, paginarlo, buscar en él) la diferencia no se nota.

## Pruebas

- `test_lzma_453`: 31 vectores hechos por liblzma (texto, binario, aleatorio, repetitivo, fuentes reales; varias `lc/lp/pb` y
  diccionarios) salen idénticos; recortados, con el tamaño de más o con bytes cambiados al azar dan error sin salirse de los
  búferes (ASan).
- `test_srcfs`: el lector del núcleo lee los 787 archivos que escribe el empaquetador real y salen idénticos; `--roto`: con un
  byte cambiado en cada bloque no se lee ninguno (lo pilla el CRC), con la tabla imposible solo fallan los bloques malos, con la
  cabecera imposible se rechaza el índice.
- `test_srcfs_pack.py`: bloques de ~512 KiB, el archivo grande en el suyo, lo incompresible tal cual, la región nunca se pasa, y
  quedan al menos 512 KiB libres en cada arquitectura.
- `make sbx-check` (QEMU): el núcleo lee las fuentes de un disco v03 y las descomprime en el servicio aislado zdec.

No hace falta nada más que compilar: `make` (la próxima vez que arranques con `ejecutar.py`, el disco se reempaqueta solo).
