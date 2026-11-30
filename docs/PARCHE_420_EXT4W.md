# Parche 420 — Escribir en ext4 con cuidado

El primer paso para que El Minero pueda copiar **a otro disco interno** (y, más adelante, cortar y pegar entre discos): un motor
que escribe en ext4 sin estropear nada. En este parche no se enchufa todavía a la ventana; eso llega en el siguiente.

## Qué hace

- Crear carpetas y archivos (de cualquier tamaño, escribiendo a trozos), ponerles la fecha de modificación del original y borrar
  los archivos que haya creado él (para deshacer una copia a medias).
- Los archivos salen lo más seguidos posible: primero se busca un hueco de tamaño decente y solo si no hay se usan huecos pequeños.
  Si el disco está muy troceado, el árbol de extensiones crece hasta profundidad 2 (más de 400000 trozos con bloques de 4 KiB).
- Las carpetas crecen bloque a bloque cuando se llenan.
- Respeta lo reservado para root (el 5 % de siempre): el Linux de ese disco sigue arrancando aunque se llene.
- Al dueño de lo nuevo se le pone el de la carpeta donde va.
- Todas las sumas de control (metadata_csum o la antigua de los descriptores) y todos los contadores (grupos y superbloque),
  incluidos los grupos que mke2fs dejó sin inicializar.
- Orden de escritura: primero los mapas de bits y los descriptores, luego los datos, luego el inodo y por último la entrada en la
  carpeta. Si se corta la luz, como mucho quedan bloques marcados como usados que nadie usa (e2fsck los devuelve), nunca una
  entrada que apunta a algo a medias.

## Qué no toca (y lo dice)

- Un ext4 que no se desmontó bien: con el diario pendiente, montado o hibernado, con errores apuntados o con huérfanos. Se explica
  qué hacer (apagar Linux del todo o pasarle e2fsck).
- ext2 y ext3 (sin extensiones), bigalloc, cuotas, MMP, meta_bg y cualquier función que no conozca.
- Si la suma del superbloque o de un descriptor no cuadra.
- Carpetas con índice (htree), en línea (inline_data), cifradas o con casefold: se avisa de que se elija otra.

## Por dentro

`src/core/ext4w.c` y `ext4w.h`: `ext4w_abre`, `ext4w_mkdir`, `ext4w_crea` / `ext4w_escribe` / `ext4w_termina`, `ext4w_fecha`,
`ext4w_borra`, `ext4w_libre`, `ext4w_cierra` y `ext4w_error`. Lee con el lector de 409 (`ext4.c`) y le vacía sus memorias después
de cada escritura.

## Pruebas

`python3 tests/test_ext4w_420.py` (en `make test`, con ASan/UBSan; sin e2fsprogs, como en un Mac, se omite):
- Nueve variantes de mke2fs (bloques de 1, 2 y 4 KiB, con y sin metadata_csum, uninit_bg, 64bit, flex_bg y diario, inodos de 128
  bytes): copiar un árbol con nombres en UTF-8, un archivo vacío, uno de 9 MiB y una carpeta de 300 entradas; borrar; llenar hasta
  que no cabe. Cada vez, `e2fsck -fn` sin quejas, lo que saca `debugfs` idéntico con su fecha y lo reservado para root libre.
- Grupos de 8 MiB sin inicializar, y un disco muy troceado (árbol de extensiones de profundidad 1 y 2).
- Lo que no se toca: diario pendiente, montado, con errores, ext3, cuotas, MMP, suma mala, carpeta con índice y en línea.

No hace falta `make` para nada que se vea: el motor entra en el núcleo, pero hasta el parche siguiente no lo usa nadie.
