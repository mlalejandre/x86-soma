# Parche 946: `make comprueba`, una vuelta de comprobaciones en segundos

<!-- SOMA_946_COMPRUEBA_CAMBIOS -->

Pedido por el autor: agilidad en cada vuelta de un parche. Las 543 pruebas del anfitrion tardan unos 37 minutos con 2 nucleos, y
elegir a mano cuales pasar se deja alguna: el 945 rompio una comprobacion de `test_dock_772.py` y lo encontro esta herramienta.

## Que hace

`make comprueba` compila el nucleo x86_64 (solo lo cambiado, con avisos como errores), pasa las pruebas que el cambio puede romper y
la auditoria. En el 945 fueron 11 segundos, con lo ya compilado en cache.

- `make comprueba DESDE=origin/main` mira todo lo que falta por publicar.
- `python3 tools/prueba_cambios.py [REF]` solo dice que pruebas elegiria y por que.

Una prueba se elige si el archivo cambiado sale en sus ordenes, si lo incluye alguna fuente que compila (tambien a traves de otras) o
si su texto lo nombra (las de Python que leen fuentes). Las que recorren el arbol entero (empaquetar las fuentes, montar discos) son
las lentas y no dependen de un archivo concreto: no se eligen, y se dice cuantas son.

**No sustituye nada:** antes de entregar un parche, `tools/github_check.py` como siempre (ya incluye `mac_check` y las dos
arquitecturas: no hace falta repetirlos aparte), y GitHub pasa todas.

## Pruebas

`tests/test_comprueba_cambios_946.py` (12 comprobaciones), con casos del arbol: por la orden, por un comodin, por `#include`
directo y a traves de otros, por el nombre y por una linea nueva del Makefile.
