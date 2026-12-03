# Parche 460: el Compresor (ZIP, TAR, GZ y TAR.GZ)

SOMA ya sabe abrir y crear archivos comprimidos: una aplicación nueva, **Compresor**, el gestor de archivos (doble clic en un
comprimido, **Extraer aquí**, **Extraer en una carpeta**, **Comprimir en ZIP**) y tres órdenes de la consola.

## Qué sabe hacer

| Formato | Abrir y extraer | Crear |
|---|---|---|
| ZIP | guardado y deflate; ZIP64 (más de 4 GiB o de 65 535 entradas); nombres en UTF-8, en CP437 (los ZIP antiguos de Windows) y los de Info-ZIP; ZIP autoextraíbles (con un programa delante); **contraseña** ZipCrypto y **AES** de WinZip (128, 192 y 256 bits, AE-1 y AE-2, con su firma HMAC) | deflate con niveles 0-9 (lo ya comprimido, como JPG, MP3 o ZIP, va guardado); **contraseña con AES-256** (WinZip AE-2: lo abren 7-Zip, WinZip, WinRAR, pyzipper...); ZIP64 cuando hace falta |
| TAR | ustar, GNU (nombres largos y tamaños en base 256) y pax (nombres en UTF-8 y tamaños grandes); los enlaces se listan pero no se crean | ustar, con nombres largos GNU |
| TAR.GZ / TGZ | sí (se reconoce también por dentro, aunque se llame `.gz`) | sí |
| GZ | uno o varios miembros seguidos (comprobando el CRC y el tamaño de cada uno) | sí (un archivo) |
| 7Z, XZ, BZ2, ZST, LZMA | desde el parche 461 (ver `PARCHE_461_FORMATOS.md`) | — |
| RAR | desde el parche 462 (ver `PARCHE_462_RAR.md`) | — |

- **Ver lo que hay dentro** por carpetas (doble clic entra, Retroceso o la barra de ruta suben), con tamaño, comprimido, fecha y un
  candado en lo que lleva contraseña.
- **Extraer todo** o **lo elegido** (clic, Ctrl+clic, Mayús+clic; una carpeta elegida va con todo lo que tiene, sin las carpetas
  de arriba). Si algo ya existe: guardar los dos (`nombre (2).ext`), reemplazar o saltar. Si hace falta contraseña, se pide (y
  se vuelve a pedir si no es la buena) **antes** de escribir nada.
- **Probar**: lo descomprime todo sin escribir y comprueba las sumas.
- **Nuevo comprimido**: qué comprimir (rutas, una por línea), dónde, formato, compresión (sin, rápida, normal, máxima) y
  contraseña en ZIP.
- El trabajo va en un hilo, con barra de progreso y **Cancelar** (lo que se estaba escribiendo se borra). La ventana sigue viva.
- Se escribe en **Mi unidad** y en los **USB con exFAT**; se lee de ahí, de los USB con FAT y de los archivos del sistema.

### Gestor de archivos

- Doble clic en un comprimido: lo abre el Compresor.
- Botón derecho en un comprimido: **Abrir con el Compresor**, **Extraer aquí**, **Extraer en una carpeta** (`fotos.zip` →
  `fotos/`; un `.gz` se extrae al lado).
- Botón derecho en un archivo o carpeta: **Comprimir en ZIP** (sin preguntar: `nombre.zip` al lado) y **Comprimir...** (con el
  diálogo). Al acabar, las ventanas del gestor se actualizan solas.

### Órdenes

```
comprimir <destino.zip|.tar|.tar.gz|.tgz|.gz> <archivo o carpeta>... [-n 0-9] [-c contraseña]
extraer <archivo> [carpeta] [-c contraseña] [-s] [-p]
comprimido <archivo>
compresor [archivo]
```

Las rutas sin `/` son de Mi unidad. `extraer` sin carpeta crea una nueva al lado con el nombre del archivo (un `.gz`, al lado);
`-s` reemplaza lo que exista; `-p` solo prueba. El agente puede usarlas (son seguras: no leen archivos con secretos).

## Cómo está hecho

| Pieza | Qué hace | Dónde corre |
|---|---|---|
| `arc_core.c` | formatos, directorio central del ZIP (y ZIP64), cabeceras TAR y gzip, nombres seguros, CP437, fechas DOS, CRC-32, AES (128/192/256), ZipCrypto, AES de WinZip (PBKDF2-HMAC-SHA1 y HMAC), escribir ZIP y TAR | núcleo (solo cabeceras, con los límites comprobados) |
| `arc_inflate.c` | DEFLATE **por trozos** con todo el estado en una estructura plana (32 KiB de ventana): entradas de cualquier tamaño con memoria fija | **servicio aislado zdec** (ring 3) en x86_64; el estado viaja con cada trozo y el servicio lo sanea al recibirlo |
| `arc_deflate.c` | compresor DEFLATE: LZ77 con cadenas de hash y emparejamiento perezoso, Huffman dinámico de longitud limitada; elige en cada bloque entre guardado, fijo y dinámico. Tamaños como zlib | núcleo (solo comprime lo del usuario) |
| `arc_ops.c` | sacar una entrada (descifrar, descomprimir, comprobar CRC y tamaño), flujos gzip y TAR, meter en ZIP/TAR | puro (lo prueban en el anfitrión) |
| `arc.c` | el sistema: leer (unidades, USB FAT, RamFS), escribir en las unidades (en trozos de 512 bytes; las cabeceras del ZIP se corrigen en memoria o reescribiendo sectores enteros), carpetas, nombres libres, órdenes | núcleo |
| `arc_gui.c` | la ventana | núcleo |

**Seguridad.** Los nombres de dentro nunca se usan tal cual (`arc_ruta_segura`): se quitan `..`, las rutas absolutas, las letras
de unidad y los caracteres que exFAT no admite, así que nada se escribe fuera de la carpeta elegida («zip slip»). Los enlaces no se
crean. Una entrada que descomprime más de lo que dice medir se para (bombas de descompresión) y se borra. Lo que devuelve el servicio
aislado (estado, bytes usados y producidos) se comprueba en el núcleo antes de usarlo.

## Pruebas

- `test_arc_460` (C, ASan/UBSan): ida y vuelta de deflate en todos los niveles con escrituras y lecturas a trozos al azar y el
  estado copiado entre trozos; 3000 estados estropeados a propósito; flujos cortados y con basura; AES con los vectores de FIPS-197;
  CRC-32 y fechas DOS.
- `test_arc_460.py` (con `tests/arc_cli_460.c`): lee lo que hacen `zip`/`unzip` (también con `-P`), `zipfile` (ZIP64, CP437,
  bzip2 → «método que todavía no se sabe leer»), `pyzipper` (AES-128/192/256), `tar` de GNU y `tarfile` (ustar, gnu, pax, enlaces),
  `gzip` (varios miembros); ZIP autoextraíble; lo nuestro lo leen `zipfile`, `unzip -t`, `pyzipper`, `7z` (si está), `tarfile`,
  `tar` y `gzip`; rutas peligrosas; 150 archivos dañados al azar con ASan; una bomba; un CRC mal.
- `test_arc_gui_460`: la ventana y la capa del sistema sobre una unidad falsa con las reglas de exFAT: crear un ZIP con contraseña
  con el diálogo, abrirlo, entrar en carpetas, extraer lo elegido (contraseña mala y buena), guardar los dos, saltar, probar,
  extraer todo, TAR.GZ, «Comprimir en ZIP», «Extraer en una carpeta», GZ al lado, cancelar y archivos que no son comprimidos.
- Probado en QEMU con el servicio aislado: listar, extraer y probar ZIP con AES, TAR.GZ y GZ; crear ZIP con AES-256, TAR.GZ y GZ
  (y comprobados con Python fuera); 35 MB de texto → 5 MB y de vuelta; el gestor de archivos con su menú.

Hay que recompilar (`make`).
