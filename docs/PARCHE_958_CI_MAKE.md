# Parche 958: la CI de GitHub compilaba el núcleo en mitad de las pruebas

<!-- SOMA_958_CI_MAKE -->

Los dos fallos vienen del 939 (la CI en paralelo), no de los parches 946 a 957.

## Ubuntu

`pruebas_rapidas.py` lee la receta de `make test` con `MAKE=true` y de cada `true objetivo` hace un grupo `make objetivo`. Tomaba la primera
palabra como objetivo. De

    $(MAKE) --no-print-directory fuzz-archivos FUZZ_DISCOS=1500 ...

quedaba `make --no-print-directory STRICT=1`: el objetivo por defecto, es decir, el núcleo y la ISO. El trabajo de pruebas de GitHub no
instala `xorriso`, y ahí fallaba (después de gastar 20 minutos compilando). En un equipo con todo instalado pasaba sin decir nada, y la
pasada corta de `fuzz-archivos` no se hacía. `orden_make()` conserva ahora la línea entera y rechaza un `$(MAKE)` sin objetivo.

## macOS

El Makefile corta en un Mac sin compilador cruzado todo lo que no esté en una lista de objetivos que no compilan el núcleo. `ci-rapido` y
`test-rapido` no estaban.

## Pruebas

`test_ci_rapida_939.py`: `orden_make` con opciones delante, todos los `make` de la receta con objetivo, y la lista del Mac con los dos
objetivos y los que llaman por dentro. Aquí: `fuzz-archivos` pasa (2 min) y, simulando el Mac (`SOMA_MAC_NO_TOOLCHAIN=1`), `ci-rapido` ya no
se corta. No he podido ejecutarlo en los equipos de GitHub.
