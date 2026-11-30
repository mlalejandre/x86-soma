# Parche 425 — El Minero (13): buscar por firmas solo en lo libre

Buscar por firmas recorre el disco entero y encuentra también los archivos que siguen ahí (que se pueden copiar sin más). Ahora se
puede buscar **solo en lo libre** de un volumen, como hace PhotoRec: es donde quedan los archivos borrados, va más rápido y la lista
sale limpia.

- En la ventana: Borrados > **Firmas en lo libre** (junto a Por firmas).
- Con órdenes: `minero firmas sda1 libre` o `minero firmas sda1 fotos libre`. Hace falta un volumen (sda1), no el disco entero: es
  su sistema de archivos el que dice qué está libre.
- Lo libre se lee del mapa de ocupación de cada sistema, poco a poco (64 KiB de mapa cada vez): `$Bitmap` en NTFS, los mapas de
  bloques de cada grupo en ext4 (los grupos que mke2fs dejó sin inicializar se calculan, quitando lo suyo), la FAT en FAT12/16/32 y
  el mapa de exFAT. Lo que empieza en lo libre se mide entero aunque luego siga por lo ocupado.
- En un ext4 con el diario a medias, el mapa puede estar un poco atrasado respecto a lo último que se hizo.

## Pruebas

- `python3 tests/test_minero_425.py` (en `make test`, con ASan/UBSan): ext4 (también con grupos sin inicializar y con bloques de
  1 KiB), FAT32, FAT16, NTFS y exFAT, cada uno con archivos que siguen y otros borrados (con debugfs y mdel) o escritos en sitios
  libres (NTFS y exFAT; ntfscluster confirma que lo son). Lo libre tiene que ser lo mismo que dicen dumpe2fs, fsck.vfat, ntfsinfo o
  el lector de exFAT; en lo libre salen los borrados, enteros, y no los que siguen; en todo salen todos.
- `python3 tests/prueba_minero_425.py` (QEMU, a mano): un NTFS con dos archivos que siguen y dos fotos en lo libre.

Hace falta `make`.
