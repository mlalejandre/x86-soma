# Parche 461: el Compresor abre 7Z, XZ, BZ2, ZST y LZMA

El Compresor del parche 460 ya sabe **abrir y extraer** los otros formatos frecuentes: 7-Zip (también con contraseña, y con los
nombres cifrados), xz, bzip2, Zstandard y lzma, sueltos o con un TAR dentro (`.tar.xz`, `.tar.bz2`, `.tar.zst`...). Funciona en la
ventana del Compresor, en el gestor de archivos (doble clic, **Extraer aquí**, **Extraer en una carpeta**) y en las órdenes
`extraer` y `comprimido`. RAR llega en el parche 462 (`PARCHE_462_RAR.md`). Crear sigue siendo ZIP, TAR, TAR.GZ y GZ.

## Qué sabe abrir

| Formato | Qué entiende |
|---|---|
| 7Z | LZMA, LZMA2, BZip2, Deflate y sin comprimir; los filtros BCJ (x86), PowerPC, ARM, ARM Thumb, SPARC y Delta delante; sólido o no; archivos vacíos y carpetas vacías; cabeceras comprimidas; **contraseña AES-256** (en los datos y también en los nombres: entonces se pide la contraseña al abrirlo) |
| XZ / TXZ | uno o varios flujos seguidos (con relleno), varios bloques (`xz -T`), sumas CRC32, CRC64, SHA-256 o ninguna (todas se comprueban), los mismos filtros que en 7Z; el índice y el pie se comprueban; el tamaño se sabe por el índice |
| BZ2 / TBZ2 | uno o varios flujos seguidos, CRC de cada bloque y del flujo; el tamaño no se sabe sin descomprimir (se ve «—») |
| ZST / TZST | una o varias tramas, tramas que se saltan, suma XXH64; el tamaño, si la trama lo dice |
| LZMA / TLZ | el formato antiguo de `lzma` (13 bytes de cabecera) |
| TAR dentro | se reconoce por dentro aunque se llame `.xz`, `.bz2` o `.zst`, y se ve como carpetas |

Lo que no se sabe leer se dice claro y no se escribe nada: PPMd y BCJ2 de 7-Zip, los 7Z en varios volúmenes, los bloques
«aleatorizados» de bzip2 0.9.0 y los diccionarios de más de 40 MiB cuando los datos también pasan de 40 MiB («supera los límites»).
Un `.xz`, `.bz2`, `.zst` o `.lzma` suelto se extrae al lado, con el nombre sin la extensión.

## Cómo está hecho

| Pieza | Qué hace | Dónde corre |
|---|---|---|
| `arc_lzma.c` | LZMA y LZMA2 **por trozos**, con todo el estado en una estructura plana (como el inflate del 460) | servicio aislado **zdec** (ring 3) en x86_64 |
| `arc_bz2.c` | bzip2 por bloques (Huffman, MTF, BWT inversa), varios flujos | zdec |
| `zstd_dec.c` | el descompresor zstd de la Wiki, ahora también **por bloques** con su estado plano (y saneado) | zdec |
| `arc_vdec.c` | junta los tres detrás de una sola llamada (`SBX_ARC_VDEC`) | zdec |
| `arc_flujos.c` | las «etapas»: un rango del archivo → [AES] → descompresor → [filtro]; los contenedores xz y zstd (con sus sumas), gz, bz2 y lzma; el tamaño de lo que hay dentro | núcleo (solo cabeceras y sumas) |
| `arc_7z.c` | la cabecera de 7-Zip (también comprimida o cifrada), las carpetas y sus cadenas de coders, los substreams y sus CRC | núcleo |
| `arc_util.c` | CRC-64, XXH64, AES para descifrar, la clave de 7-Zip (SHA-256 repetido), UTF-16 y los filtros BCJ y Delta | núcleo |

**La ventana de historia.** El servicio aislado no guarda nada entre llamadas: con cada trozo de entrada viajan el estado
(saneado al llegar) y los últimos bytes descomprimidos que el formato puede volver a usar (el diccionario). El núcleo guarda esa
ventana (hasta 40 MiB) y comprueba lo que vuelve (bytes usados y producidos) antes de usarlo. En aarch64 los descompresores van
en el núcleo, con las mismas comprobaciones.

**Seguridad.** Todo lo del 460 sigue: nombres saneados, nada fuera de la carpeta, enlaces sin crear, bombas paradas. Las
cabeceras de 7-Zip se leen con límites (número de archivos, de carpetas y de coders, tamaños) y una contraseña mala se nota antes
de escribir nada.

## Órdenes

```
extraer Descargas/fotos.7z -c contraseña
extraer Descargas/linux.tar.xz Fuentes
comprimido Descargas/datos.7z -c contraseña     (si los nombres van cifrados)
```

## Pruebas

- `test_arc_461.py` compila dos herramientas con ASan/UBSan:
  - `tests/arc_dec_461.c`: LZMA y LZMA2 de liblzma (lc, lp, pb y diccionarios variados), bzip2 de Python (todos los niveles y
    varios flujos) y zstd (niveles, con y sin suma, varias tramas), con trozos de tamaño al azar, el estado copiado entre
    llamadas, la ventana recortada y el estado **estropeado a propósito**.
  - `tests/arc_sis_461.c` sobre la capa del sistema de verdad (`arc.c`): xz con las cuatro sumas, los seis filtros, varios
    flujos y bloques (`xz -T2`), `.lzma`, `.bz2` de dos flujos, `.zst`, los TAR dentro y 7Z de `py7zr` (LZMA2, LZMA, BZip2,
    Deflate, copia, BCJ, ARM, Delta, AES y cabecera cifrada; contraseña mala y sin contraseña) y del `7z` de la línea de órdenes
    si está (PPMd: «todavía no»). Lo sacado se compara byte a byte. Más de 200 pruebas con archivos dañados o cortados, con ASan, y un
    diccionario demasiado grande.
- `test_arc_gui_460` ampliado: un 7Z con los nombres cifrados pide la contraseña al abrirlo (mala y buena), se extrae sin
  volver a pedirla, `.bz2` sin tamaño, `.xz` con el del índice, y Cancelar.
- Probado en QEMU con el servicio aislado: 7Z con AES y los nombres cifrados, 7Z con BCJ, `.tar.zst`, y 30 MB de texto en `.xz`
  y en `.bz2` (comparados fuera con su MD5).

Hay que recompilar (`make`).
