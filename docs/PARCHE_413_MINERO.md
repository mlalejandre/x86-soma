# Parche 413 · El Minero (3): leer los cuatro y copiar para rescatar

**Hace falta `make`** (entra `src/core/minero_core.c` en el núcleo). Requiere el 412.

```
python3 parche_413_minero.py
python3 parche_413_minero.py --comprobar
```

## Qué es

El corazón de El Minero, sin nada del núcleo: lógica pura que se prueba en el anfitrión. El 414 lo conecta con los discos del
equipo y añade la orden `minero`; el 415 pone la ventana.

### Leer (`mn_abre`, `mn_lista`, `mn_stat`, `mn_abre_arch` + `mn_lee`)

| Sistema | Con qué |
|---|---|
| NTFS | `ntfs.c` (408): archivos por número de registro del MFT |
| ext2/3/4 | `ext4.c` (409): por inodo, con el diario repasado en memoria si estaba a medias (`MN_AVISO_DIARIO`) |
| FAT12/16/32 | `fat.c` para carpetas; los datos con un cursor propio sobre la cadena de clusters, juntando los seguidos |
| exFAT | `exfat.c` (`exfat_open` + `exfat_pread`) |

`mn_detecta` mira los primeros 4 KiB de la partición. Los que no se pueden abrir se reconocen para decirlo:

| Lo que ve | Qué es |
|---|---|
| `-FVE-FS-` en el byte 3 | BitLocker (`MN_E_CERRADO`: hace falta la clave) |
| `LUKS\xba\xbe` | LUKS (cifrado de Linux) |
| `LABELONE` en el sector 1 | LVM |
| `SWAPSPACE2` al final de los primeros 4 KiB | intercambio de Linux |
| `XFSB` | XFS |
| `NXSB` en el byte 32 | APFS |
| `H+`/`HX` en el byte 1024 | HFS+ |
| `ReFS` en el byte 3 | ReFS |

Btrfs (firma a 64 KiB) se queda como «no reconocido» por ahora.

### Copiar (`mn_copia_cuenta`, `mn_copia`, `mn_copia_informe`)

El destino son funciones (`struct mn_dest`): en SOMA serán las de las unidades (`/usuario`, `/usb/...`).

- **Nombres** (`mn_nombre_seguro`):
  - los caracteres que exFAT no admite pasan a `_`;
  - un punto o espacio al final pasa a `_`;
  - los nombres reservados de Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`9`, `LPT1`–`9`) llevan `_` delante;
  - como mucho 255 caracteres UTF-16, cortando por caracteres enteros;
  - el UTF-8 roto pasa a `_`.
- **Choques** (`mn_nombre_libre`): `foto (2).jpg`, `a.tar (2).gz`, `.bashrc (2)`. El destino decide qué es «el mismo nombre».
- **Sectores malos**: si un trozo no se lee, se reintenta de 4 KiB en 4 KiB y, si falla, de 512 en 512 bytes. Lo ilegible queda
  a ceros y el archivo sale como `PARCIAL … N KiB ilegibles rellenos con ceros`.
- **Verificar**: después de escribirlo, se lee otra vez del destino y se compara el CRC-32 con el de lo leído del origen.
- **Parar**: sin sitio (`MN_E_SITIO`), el destino falla (`MN_E_DESTINO`) o se cancela (`MN_E_CANCELA`). El archivo a medias se
  borra.
- **Saltar**: enlaces simbólicos (no se siguen) y dispositivos o tuberías.
- **Informe**: una línea por incidencia (`ERROR`, `PARCIAL`, `SALTADO`, `RENOMBRADO`, `PARADO`, `CANCELADO`) y un resumen.

Las carpetas se listan enteras antes de bajar a ellas: listar dentro del listado de otra carpeta reutilizaría los búferes del
lector (lo encontró la prueba con NTFS y ext4). No hay búferes `static`: dos volúmenes se pueden usar a la vez desde dos hilos (el
mismo volumen, con un cerrojo, en el 414).

## Prueba (`make test` → `tests/test_minero_413.py`)

Sin root ni herramientas especiales:

1. **Leer** y comparar ruta, tamaño y CRC-32 con la lista de cada imagen:

   | Imagen | Entradas iguales |
   |---|---|
   | NTFS (la del 408) | 137 de 137 |
   | ext4 (la del 409, con el diario a medias) | 188 de 188 |
   | FAT16 de `tools/mkfat.py`, con MBR y fragmentado | 57 de 57 |
   | FAT32 de `tools/mkfat.py`, con MBR y fragmentado | 317 de 317 |
   | exFAT hecho con el `exfat.c` de SOMA | 124 de 124 |

2. **Copiar el volumen entero** a una carpeta que se porta como exFAT (sin distinguir mayúsculas): todos los archivos iguales y
   verificados.
   - ext4: se saltan los 3 enlaces simbólicos y la tubería, y `Mayus.txt` y `mayus (2).txt` quedan los dos.
   - FAT: `con:dos puntos.txt` pasa a `con_dos puntos.txt`.
3. Un archivo suelto y una carpeta.
4. **Un sector malo** en medio de un archivo de 6 MiB en FAT16: se copia con exactamente esos 512 bytes a ceros y lo demás igual.
5. **Sin sitio** y **cancelar**: paran y no dejan el archivo a medias.
6. **240 imágenes estropeadas** (NTFS, ext4, FAT16, exFAT) con ASan/UBSan: ningún fallo de memoria.
7. Piezas: nombres (41 comprobaciones), choques, fechas DOS, reconocer cada tipo, CRC-32.
