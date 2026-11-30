# Parche 408 · El Minero (1): lector de NTFS

**Hace falta `make`** (entra `src/core/ntfs.c` en el núcleo). Requiere el 407.

```
python3 parche_408_ntfs.py
python3 parche_408_ntfs.py --comprobar
```

## Para qué

El Minero explorará los discos internos del equipo cuando SOMA arranque desde un pendrive. La mayoría de esos discos son
de Windows, así que lo primero es leer NTFS. Este parche solo añade el lector (solo lectura), con su prueba; la aplicación
llega en el 410 y el ext4 en el 409.

## Qué lee

| | |
|---|---|
| Sector | 512, 1024, 2048 o 4096 bytes |
| Clúster | de 512 bytes a 64 KiB |
| Registro del MFT | 1 KiB o 4 KiB, con su corrección de sectores (*fixups*) |
| `$MFT` | fragmentado: sus tramos se leen del registro 0 antes que nada |
| Carpetas | `$INDEX_ROOT` y bloques INDX de `$INDEX_ALLOCATION`, filtrados por `$BITMAP` |
| Nombres | UTF-16 → UTF-8, incluidos los pares sustitutos (emoji); se ocultan los nombres cortos de MS-DOS |
| Datos | residentes, en tramos, dispersos (los huecos son ceros), comprimidos con LZNT1, `init_size` menor que el tamaño |
| Registros grandes | `$ATTRIBUTE_LIST`: atributos repartidos en varios registros |
| Volumen | etiqueta, versión y número de serie |

No lee los archivos cifrados con EFS (devuelve «no soportado»). No usa `$UpCase`: compara los nombres sin distinguir
mayúsculas con su propia tabla (latín, griego y cirílico).

## Daños

Todo lo que viene del disco se comprueba antes de usarse: desplazamientos y longitudes de atributos, tramos que se salen del
volumen, fixups que no casan, bloques INDX con firma mala (se saltan y el resto de la carpeta se lista). Los bloques de
índice se recorren en orden, sin seguir punteros del árbol, así que un índice roto no puede hacer un bucle. Un disco que no es NTFS da `NTFS_E_NOFS`; uno roto, `NTFS_E_CORRUPT`, nunca un fallo de memoria.

## API (`src/core/ntfs.h`)

El lector no sabe de discos: recibe una función que lee sectores (`struct ntfs_io`), así funciona igual con un disco AHCI,
NVMe o USB en SOMA y con un archivo de imagen en el anfitrión.

- `ntfs_detect`, `ntfs_mount`, `ntfs_unmount`
- `ntfs_list(v, ruta, todo, cb, u)`: entradas de una carpeta (`todo` = también los archivos de sistema)
- `ntfs_stat`, `ntfs_read(v, ruta, desplazamiento, buf, n)`, `ntfs_read_mref` (por número de registro, para copiar rápido)

## Prueba (`make test` → `tests/test_ntfs_408.py`)

1. **Piezas sueltas** (`--piezas`): tramos con desplazamientos negativos y huecos, fixups, LZNT1, UTF-16.
2. **Volúmenes de verdad**, si hay root, `mkntfs`, `ntfs-3g` y FUSE (se prueba a montar antes): dos imágenes, con clúster de
   4096 y de 512, llenadas por el NTFS de Linux con carpetas de 12 niveles, una carpeta con 700 archivos, nombres con
   tildes, sinogramas y emoji, nombres de 200 caracteres, archivos vacíos, residentes, de 5 MiB, fragmentados, dispersos,
   comprimidos, enlaces duros y un archivo con 9 nombres (que obliga a `$ATTRIBUTE_LIST`). SOMA los lee en trozos de
   tamaños raros (1, 511, 4097, 70001 bytes...) y se compara ruta, tamaño y CRC-32 con los originales: 1.197 de 1.197.
3. **Sin esas herramientas** (GitHub, el Mac): una imagen de 8 MiB guardada en `tests/ntfs_408.img.gz.b64` (57 KB) con su
   lista `tests/ntfs_408.lista`: 137 de 137. La imagen se genera con `python3 tests/test_ntfs_408.py --fijo`.
4. **Imágenes estropeadas**: 150 + 300 copias con bytes cambiados al azar, leídas con ASan y UBSan: ningún fallo.

Si el compilador no tiene ASan (algún Mac), la prueba se omite salvo en Linux x86_64.
