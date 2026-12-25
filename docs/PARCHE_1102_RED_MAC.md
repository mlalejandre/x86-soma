# SOMA_1102_RED_MAC - las pruebas del 1101 enlazan en el Mac

El 1101 usaba dos funciones que algunas pruebas del anfitrion no llevan (`tcp_pendiente` y `kmutex_trylock`) con una referencia debil: si no estan, se salta. En Linux eso
enlaza; en macOS un nombre sin definir es un error aunque sea debil, y nueve pruebas no se podian compilar en el Mac.

Ahora hay una definicion debil de cada una con lo que toca cuando falta la buena. En SOMA no cambia nada: siempre estan las buenas.

`tools/audit.py --strict` avisa desde ahora de las referencias debiles nuevas en `src/net` y `src/core`.

## Pruebas

`tools/mac_check.py`: las 465 ordenes del compilador de las pruebas, compiladas y enlazadas para macOS, bien.
