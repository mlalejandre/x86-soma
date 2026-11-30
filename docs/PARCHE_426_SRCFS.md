# Parche 426 — SRCFS: las fuentes, seguidas y sin huecos

SOMA lleva dentro una copia de su código (`src/`), comprimida en una región fija del disco (LBA 8192..16383, unos 4 MiB, pegada a
BIGFS). Cada archivo empezaba en un sector nuevo, así que de media se perdía medio sector por archivo: con unas 800 fuentes, unos
200 KiB. Con El Minero la región se llenó del todo (4032 KiB de 4032) y la siguiente fuente ya dejaba fuera una tabla de datos, con
lo que fallaba `tests/test_srcfs_pack.py` (exige que quepa todo).

Ahora los archivos van **seguidos**, uno detrás de otro. El formato sigue siendo "SRCFSv02": el byte donde empieza cada archivo
dentro de su primer sector va en los bits 8..16 de `flags`; si son 0, se lee como antes (los discos ya empaquetados se siguen
leyendo). Con todo `src/` quedan **207 KiB libres** en vez de 0.

- `ejecutar.py`: `_pack_junto()` empaqueta seguido (con la misma política si no cabe: primero ceden las tablas de datos, nunca se
  escribe fuera de la región). `SRCFS_JUNTO = False` vuelve al empaquetado de antes.
- `src/fs/srcfs.c`: lee un archivo que empieza a mitad de sector; la caché distingue dos archivos que empiezan en el mismo sector;
  el modo RAM copia hasta el final real del último.

## Pruebas

- `tests/test_srcfs_pack.py` (en `make test`): sus pruebas de siempre con el empaquetado nuevo, y ahora dice lo que de verdad ocupan
  las fuentes (3824 KiB de 4032).
- `tests/test_srcfs.c` (en `make test`): el lector real del kernel lee byte a byte lo que escribe el empaquetador real.
- `make sbx-check` (QEMU, `tools/sbx_check.py --srcfs`): índice, `src_cat`, `src_grep` y la descompresión aislada.

Hace falta `make` (cambia `src/fs/srcfs.c`).
