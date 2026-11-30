# Parche 428 — Escribir en NTFS con cuidado

El motor para que El Minero pueda copiar **a un disco de Windows**: crea carpetas y archivos nuevos en un NTFS sin tocar nada de
lo que ya hay. En este parche no se enchufa todavía a la ventana; eso llega en el siguiente (429).

## Qué hace

- Crear carpetas y archivos nuevos (de cualquier tamaño, escribiendo a trozos) y ponerles la fecha de modificación del original.
  Solo añade: no cambia ni borra nada que ya estuviera.
- Los archivos pequeños van dentro de su registro (residentes), como hace Windows; los demás, en clusters lo más seguidos posible.
- El índice de cada carpeta es un árbol B+: se mete cada nombre en su sitio (el orden de Windows, con `$UpCase`), y cuando un
  bloque se llena se parte en dos y la mitad sube. Cuando la raíz ya no cabe en el registro, baja a un bloque.
- Si hacen falta más registros, el `$MFT` crece (un octavo cada vez, para que no se trocee), y su copia `$MFTMirr` se mantiene.
- Las carpetas también crecen a trozos grandes (un cuarto cada vez).
- Deja libre un 2 % del volumen (como mucho 64 MiB) para que Windows siga arrancando aunque se llene.
- Seguridad: lo nuevo hereda la de la carpeta donde va (el mismo identificador de `$Secure` si lo tiene; si no, una copia de su
  descriptor, o uno que da control total a todos y tiene de dueños a los Administradores).
- Mientras escribe, el volumen queda marcado como **sucio**; al terminar bien se desmarca. Si se corta la luz o falla una
  escritura a medias, la marca se queda: Windows pasará chkdsk solo, y SOMA no vuelve a escribir ahí hasta entonces.
- Orden de escritura: primero los clusters y los datos, luego el registro del archivo y por último la entrada en la carpeta. Un
  archivo que falla a medias se deshace entero (clusters y registro) sin haber llegado a la carpeta.

## Qué no toca (y lo dice)

- Un NTFS marcado como sucio, con el diario (`$LogFile`) con cosas pendientes (mira la más nueva de sus dos páginas de reinicio)
  o con Windows hibernado / con inicio rápido
  (`hiberfil.sys` empieza por `hibr`): se explica cómo apagar Windows del todo.
- NTFS que no sea 3.1, sectores de 4096 bytes, un `$MFT` con lista de atributos.
- Carpetas comprimidas, cifradas, enlaces (como «Documents and Settings») o con lista de atributos: se avisa de que se elija otra.
- Nombres que Windows no admite (`" * / : < > ? \ |`, caracteres de control, acabados en espacio o punto, más de 255) y nombres
  que ya están (aunque sea con otras mayúsculas).
- Un archivo tan troceado (disco casi lleno o muy fragmentado) que sus tramos no caben en el registro: se descarta y se dice.

Es nuevo: después de escribir en un disco de Windows es buena idea arrancar Windows y pasar `chkdsk /scan` (no cambia nada,
solo mira).

## Por dentro

`src/core/ntfsw.c` y `ntfsw.h`: `ntfsw_abre`, `ntfsw_mkdir`, `ntfsw_crea` / `ntfsw_escribe` / `ntfsw_termina` / `ntfsw_descarta`,
`ntfsw_fecha`, `ntfsw_existe`, `ntfsw_registro`, `ntfsw_libre`, `ntfsw_cierra` y `ntfsw_error`. Lee con el lector de 408 (`ntfs.c`), que no guarda memorias de lo
leído (solo dónde está el `$MFT`, que se le actualiza cuando crece). Las rutas se buscan bajando por el árbol de cada carpeta, sin
recorrerlas enteras: 20000 archivos en una carpeta se escriben en un par de segundos.

## Pruebas

`python3 tests/test_ntfsw_428.py` (en `make test`, con ASan/UBSan; sin las herramientas de ntfs-3g, como en un Mac, se omite):
- Clusters de 512, 1024, 4096 y 65536 bytes: copiar un árbol (carpetas hondas, tildes, sinogramas y emoji, nombres de 200,
  vacío, residentes y no residentes justo en el borde, 9 MiB, una carpeta de 400). Lo que sale es idéntico (contenido y fecha)
  leído de tres maneras: `tests/ntfs_revisa.py`, el lector de SOMA y `ntfscat`/`ntfsls`.
- 6000 archivos en una carpeta; dos archivos escritos a la vez de cluster en cluster (muy troceados); llenar hasta que no cabe.
- Lo que no se toca: sucio, diario pendiente, hibernado, y 15 casos de nombres y rutas.
- Una escritura que falla (en 45 sitios distintos de una copia): el volumen queda marcado como sucio, o sin tocar y bien.
- Cada vez: `tests/ntfs_revisa.py` (índices en orden y a la misma altura, mapas de bloques y del `$MFT`, `$MFTMirr`, clusters
  sin pisarse y marcados, volumen limpio), `ntfsfix -n` y `ntfsresize -i -n` (que cuenta todos los clusters).
- Con root y FUSE (no en la CI): además, montado con ntfs-3g y escribiendo entre los 800 archivos de una carpeta hecha por él.

`python3 tests/ntfs_revisa.py IMAGEN` sirve sola para revisar cualquier imagen NTFS.

La CI instala `ntfs-3g` para tener `mkntfs`, `ntfscat`, `ntfsfix` y `ntfsresize`.

Hace falta `make` (el motor entra en el núcleo), aunque todavía no se ve nada nuevo: no lo usa nadie hasta el 429.
