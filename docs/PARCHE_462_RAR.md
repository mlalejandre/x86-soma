# Parche 462: el Compresor abre RAR (RAR 5 y RAR 2.9/3.x/4.x)

El Compresor ya **abre y extrae RAR**: los de WinRAR 5, 6 y 7 (formato RAR 5) y los de WinRAR 3 y 4 (formato RAR 2.9, el
más común en archivos antiguos), también con contraseña y con los nombres cifrados. Funciona en la ventana del Compresor, en
el gestor de archivos (doble clic, **Extraer aquí**, **Extraer en una carpeta**) y en las órdenes `extraer` y `comprimido`.

Crear RAR no: el formato lo puede leer cualquiera, pero crear archivos RAR exige la licencia de WinRAR. Para crear siguen ZIP
(con AES-256), TAR, TAR.GZ y GZ.

## Qué sabe abrir

| | RAR 5 (WinRAR 5-7) | RAR 2.9-4.x (WinRAR 3-4) |
|---|---|---|
| Compresión | LZ de RAR 5 (también el de los RAR de WinRAR 7); guardado | LZ de RAR 3 y **PPMd** (variante H, el «texto» de WinRAR); guardado |
| Filtros | x86 (E8, E8E9), ARM y Delta | los programas estándar de su máquina virtual: x86 (E8, E8E9), Itanium, Delta, RGB (imágenes) y audio |
| Sólidos | sí (se descomprime de seguido hasta el último que se quiere) | sí (también mezclando PPMd y LZ) |
| Contraseña | AES-256 con PBKDF2-HMAC-SHA256; se comprueba **antes** de escribir nada (con su valor de control) | AES-128 con la clave de RAR 3 (SHA-1 repetido 262 144 veces); no trae comprobación: una contraseña mala se nota por el CRC |
| Nombres cifrados | sí (la ventana pide la contraseña al abrirlo) | sí |
| Sumas | CRC-32 y **BLAKE2sp** (y su versión HMAC en los cifrados) | CRC-32 |
| Nombres | UTF-8 | los «Unicode» de RAR 3 y los antiguos (CP437 de DOS/Windows) |
| Autoextraíbles | sí (un `.exe` o un programa de Linux con el RAR detrás) | sí |

Lo que no se sabe abrir se dice claro: **varios volúmenes** (`.part1.rar`, `.r00`), RAR 1.5 y 2.0 (y su cifrado), programas de
la máquina virtual que no son los estándar y modelos PPMd de más de 40 MiB (WinRAR usa unos 15 por omisión; hasta 128 si se
le pide) o diccionarios de más de 40 MiB con archivos más grandes que eso. Los enlaces (simbólicos y duros) y las «copias de
archivo» de RAR 5 se listan pero no se crean, como en los TAR.

## Cómo está hecho

| Pieza | Qué hace | Dónde corre |
|---|---|---|
| `arc_rardec.c` | los descompresores de RAR 5 y de RAR 3 **por trozos**, con el estado en una estructura plana: un símbolo solo se descodifica si queda entrada de sobra (o el bloque entero está), así nunca hay que volver atrás; los filtros solo se anotan (dónde y cuáles) | servicio aislado **zdec** (ring 3) en x86_64 |
| `arc_ppmd.c` | PPMd variante H con el descodificador de rango de RAR: el modelo vive en un montón aparte (el que pide el flujo) con referencias de 32 bits; **cada acceso al montón se comprueba** y los bucles tienen tope | zdec |
| `arc_vdec.c` | los mete detrás de la misma llamada que LZMA, bzip2 y zstd; el estado ahora puede llevar el montón de PPMd detrás (y pedir más: el núcleo lo agranda y vuelve a llamar) | zdec |
| `arc_flujos.c` | la etapa que llama al descompresor: aplica los filtros a la salida (la historia se queda sin filtrar) y, en los sólidos, sigue con el siguiente archivo sin perder la ventana | núcleo |
| `arc_util.c` | los filtros de RAR (x86, ARM, Delta, Itanium, RGB, audio), BLAKE2sp y las claves de RAR 5 y RAR 3 | núcleo |
| `arc_rar.c` | las cabeceras de RAR 5 y RAR 4 (también cifradas), la lista, los bloques sólidos y las sumas | núcleo |

**Seguridad.** Todo lo del 460 y el 461 sigue: nombres saneados (nada fuera de la carpeta), enlaces sin crear, bombas paradas,
lo que devuelve el servicio aislado comprobado (y ahora también que el estado que vuelve no cambia de tamaño ni de tipo). Las
cabeceras se leen con límites (2 MiB por cabecera de RAR 5, 4096 caracteres por nombre). Los filtros se aplican en el núcleo
sobre bloques de tamaño acotado (4 MiB en RAR 5, 256 KiB en RAR 3), como los BCJ del 461.

## Órdenes

```
extraer Descargas/fotos.rar
extraer Descargas/copia.rar Copias -c contraseña
comprimido Descargas/secreto.rar -c contraseña     (si los nombres van cifrados)
```

## Pruebas

- `test_arc_462.py`:
  - **21 muestras** hechas con rar 5.50 (`tests/arc_462_muestras.py`, con generadores para rehacer los contenidos): RAR 4 con
    LZ y ventana pequeña, PPMd (también con orden y memoria a mano), sólido mezclando PPMd y LZ, los cinco filtros, AES-128 en
    los datos y en las cabeceras, nombres Unicode; RAR 5 con LZ, sólido, filtros x86 y Delta, AES-256 en datos y cabeceras,
    BLAKE2sp con y sin contraseña. Contraseña mala y sin contraseña; un autoextraíble.
  - los descompresores solos (`tests/arc_dec_462.c`) con trozos al azar, el estado (y el montón de PPMd) copiado entre llamadas
    y **estropeado a propósito** (ASan: nada se rompe).
  - si el equipo tiene `rar`, archivos nuevos con datos al azar (RAR 5; y RAR 4 si sabe hacerlos) y varios volúmenes.
  - 210 pruebas con archivos dañados o cortados, con ASan.
- `test_arc_gui_460` ampliado: un RAR con los nombres cifrados pide la contraseña al abrirlo (mala y buena) y se extrae.
- Además, contrastado con unrar 7.0 sobre las pruebas de RAR de libarchive y de rarfile (unos 150 archivos, también los dañados a
  propósito): mismo resultado en todos los que unrar extrae bien, salvo varios volúmenes, RAR 1.5/2.0 y enlaces.
- Probado en QEMU con el servicio aislado: RAR 4 sólido con PPMd y los nombres cifrados, RAR 5 sólido con filtro x86 y
  contraseña, 30 MB de texto en RAR 5 con diccionario de 32 MB y en RAR 4 con un modelo PPMd de 24 MB (comparados fuera con
  su MD5).

Hay que recompilar (`make`).
