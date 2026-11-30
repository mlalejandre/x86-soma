# Parche 409 · El Minero (2): lector de ext2, ext3 y ext4

**Hace falta `make`** (entra `src/core/ext4.c` en el núcleo). Requiere el 408.

```
python3 parche_409_ext4.py
python3 parche_409_ext4.py --comprobar
```

## Para qué

Después de NTFS (408), los discos de Linux. Mismo planteamiento: solo lectura, lógica pura (la E/S de sectores entra por
funciones, `struct ext4_io`), probada en el anfitrión contra volúmenes reales. La aplicación El Minero llega en el 410.

## Qué lee

| | |
|---|---|
| Versiones | ext2, ext3, ext4 |
| Bloque | 1, 2, 4… 64 KiB |
| Descriptores de grupo | 32 y 64 bits, con y sin `meta_bg`, `sparse_super` y `sparse_super2` |
| Carpetas | lineales, con índice htree (se recorren igual: el índice va escondido en entradas vacías), en línea (`inline_data`) |
| Datos | árboles de extensiones de hasta 5 niveles, extensiones sin inicializar (ceros), bloques directos e indirectos (simple, doble y triple), huecos, datos en línea |
| Enlaces | simbólicos rápidos (en el inodo) y lentos; el destino es su «contenido» y no se siguen. Enlaces duros |
| Fechas | `mtime` con los bits de época de los inodos grandes (más allá de 2038) |

No lee: archivos o carpetas cifrados con fscrypt (`EXT4_E_UNSUP`), volúmenes comprimidos o con `dirdata` (Lustre).

## El diario, sin escribir nada

Si el volumen no se desmontó bien (`needs_recovery`: un apagón, Windows que reinició a lo bruto, un portátil sin batería), lo
que hay en los bloques del disco puede estar atrasado: lo último está en el diario. Linux lo aplicaría al montar, **escribiendo**
en el disco. Para un disco que se está rescatando eso no vale, así que SOMA hace la recuperación en memoria:

1. Lee el superbloque del diario (jbd2, v1 o v2) y recorre las transacciones desde `s_start`: descriptores con sus etiquetas
   (32/64 bits, formato v2 y v3), revocaciones y commits.
2. Solo cuentan las transacciones con su commit. Con sumas, se comprueban como en el núcleo y en `e2fsck`:
   - v2/v3 (CRC32C con la semilla del UUID del diario): descriptor, revocación y commit; si una falla, ahí acaba el diario. Un
     bloque de datos con la suma mala no se aplica (y se cuenta en `jmalos`).
   - v1 (CRC32 de los descriptores y sus bloques, guardada en el commit): si no casa, ahí acaba el diario.
3. Una revocación anula las copias de ese bloque de su transacción y de las anteriores. De cada bloque queda la copia más nueva.
4. Desde ahí, cada lectura de un bloque del volumen que tenga copia en el diario lee la copia (y le devuelve la firma a los
   bloques «escapados»). Los descriptores de grupo se vuelven a leer ya con el diario aplicado.

`v->diario` dice cómo quedó: `0` limpio, `1` repasado en memoria (con `jtrans` transacciones), `2` pendiente sin poder
repasarlo (diario en otro disco o demasiado grande); en ese caso El Minero avisará de que lo leído puede estar atrasado.

## Daños

Todo lo que viene del disco se comprueba: tamaños de bloque e inodo, número de grupos, que cada bloque esté dentro del volumen,
cabeceras de extensiones (firma, número de entradas, profundidad que baja de uno en uno, índices ordenados), longitudes de las
entradas de carpeta (una entrada rota hace saltar el resto de ese bloque, no la carpeta), atributos en línea, límites del diario.
Una entrada cuyo inodo no se puede leer se lista igual, marcada `danado`.

## Prueba (`make test` → `tests/test_ext4_409.py`)

No hace falta root: `mke2fs -d` llena el volumen desde una carpeta, `debugfs` añade lo que `mke2fs` no hace y `e2fsck` hace de
árbitro. En Linux suelen estar (también en GitHub).

1. **Piezas sueltas**: grupos con copia del superbloque (`sparse_super`, `sparse_super2`), detección, el vector de CRC32C.
2. **Seis volúmenes**: ext4 de 4 KiB; de 1 KiB con datos en línea; de 2 KiB con `meta_bg` y 64 bits; de 64 KiB; ext3 de 4 KiB;
   ext2 de 1 KiB. Con carpetas de 12 niveles, 3.000 archivos en una carpeta (con índice htree, `e2fsck -D`), nombres con
   tildes, sinogramas, emoji y de 255 bytes, `Mayus.txt` y `mayus.txt` juntos, archivos vacíos, de 60 bytes, de 9 MiB, uno
   disperso de 80 MiB (en ext2 usa el bloque indirecto triple), uno con 3.000 tramos (árbol de extensiones de 2 niveles, se
   comprueba con `debugfs ex`), extensiones sin inicializar (`debugfs fallocate`), enlaces simbólicos corto, largo y a carpeta,
   un enlace duro y una tubería. Se lee en trozos de tamaños raros y se compara ruta, tamaño y CRC-32: todos iguales.
3. **Diarios a medias** (ext4 de 4 y 1 KiB, ext3), con y sin sumas: `debugfs jw` deja dos transacciones (la primera cambia dos
   bloques de `grande.bin`, la segunda revoca uno). SOMA debe leer lo esperado y lo mismo que tras recuperar el volumen de
   verdad con `e2fsck`. Con v3, además, un bloque de datos del diario roto y el segundo commit roto: igual que `e2fsck`.
4. **Sin esas herramientas** (el Mac, o `SOMA_SIN_HERRAMIENTAS=1`): una imagen de 6 MiB guardada en
   `tests/ext4_409.img.gz.b64` (34 KB), ext4 de 1 KiB con datos en línea y el diario a medias con sumas v3: 188 de 188.
   Se genera con `python3 tests/test_ext4_409.py --fijo`.
5. **Imágenes estropeadas**: 120 + 300 con bytes cambiados al azar (también en el superbloque), leídas con ASan y UBSan.
