# Parche 752: publicar.py comprueba en el Mac con Docker

Marcador: `SOMA_752_PUBLICAR_MAC`.

## Lo que pasó

La primera vez que el autor ejecutó `publicar.py` (en su Mac), `make ci-nucleo` falló al compilar el reproductor de vídeo:

    third_party/libavc/common/ih264_buf_mgr.c:60:10: fatal error: stdio.h: No such file or directory

En el Mac, `make` usa el compilador cruzado `x86_64-elf-gcc`. Ese compilador no trae las cabeceras de C que piden las bibliotecas
de vídeo (libavc, libxaac...). Por eso en el Mac SOMA se compila siempre dentro de Docker: es lo que hacen `ejecutar.py` y
`construyeimagen.py`. En cambio, `publicar.py` llamaba a `make` directamente. Esta vez se recompiló el reproductor porque el 750
tocó `mkv.h`.

No se subió nada: `publicar.py` paró antes de tocar GitHub, como debía.

## El arreglo

Si el equipo no es Linux, `publicar.py` hace las pruebas así:

1. **Compila dentro de Docker** con `make ARCH=x86_64 WERROR=1` y comprueba el límite de tamaño (`size-check`). Usa el mismo
   contenedor que `ejecutar.py` (`soma-toolchain`, el del `Dockerfile`). Si no existe, lo prepara la primera vez. Si Docker no
   está instalado o no está en marcha, lo dice y no sube nada.
2. **Arranca SOMA en el QEMU del Mac** (`boot-smoke`), con lo que se acaba de compilar.
3. **El resto de pruebas en QEMU** (`cpu-matrix`, `sbx-check`, `fault-check`, `soak-check`) las pasa GitHub Actions en cada
   subida: son de Linux.

En Linux no cambia nada: sigue con `make ci-nucleo`. La salida de todo va a `build/publicar_ci.log`.

## Para seguir donde se quedó

En tu copia ya están, como commits, el 751 y el que saca la imagen de git. Solo falta este parche:

    python3 aplicarparches.py
    python3 publicar.py

Con Docker Desktop abierto. Subirá los tres commits.

## Pruebas

`tests/test_publicar_751.py` (+2):

- en el Mac compila en Docker y no usa `make ci-nucleo`; un `docker` de mentira apunta lo que se le pide;
- en el Mac sin Docker lo dice y no sube nada.
