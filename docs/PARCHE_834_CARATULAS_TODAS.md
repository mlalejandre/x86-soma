# Parche 834: la búsqueda de carátulas sigue hasta el final

Marca: `SOMA_834_CARATULAS_TODAS`.

## El problema

Dos fallos:

- **La búsqueda de carátulas se paraba sola.** En consolas con más de 2000 juegos, solo llegaban unas 400 o 500.
- **Faltaban carátulas aunque estuvieran.** En colecciones de varias consolas con miles de juegos no salían todas las que ya
  había en la carpeta.

Las causas:

1. **Un corte de red acababa con la tanda entera (725).** Cada servidor (thumbnails.libretro.com y GitHub) se marcaba «caído»
   al primer fallo de conexión, para toda la tanda. Con dos fallos seguidos, uno de cada servidor, todo lo que quedaba se daba
   por hecho sin probarlo, y salía «No hay conexión». Pasa a menudo, porque por cada juego se prueban hasta 26 direcciones y los
   servidores cortan alguna conexión de vez en cuando.
2. **La cola de descargas tenía 2048 huecos.** En una consola con 3000 juegos, los demás no se pedían.
3. **Los topes de la biblioteca.** Cabían 8192 ROM y 16384 carátulas. Con varias consolas grandes la lista se llenaba, y las
   carpetas que quedaban por mirar, con sus carátulas, no se leían.

## Lo que cambia

- **Cada juego vuelve a probar los dos servidores.** Un servidor que no contesta se salta solo en ese juego.
- **Un juego que no se pudo comprobar por la red vuelve al final de la cola**, hasta 3 veces. Antes del siguiente hay una pausa
  creciente: 2, 4, 8… hasta 60 s. La pausa duerme el hilo de las carátulas, no la ventana, y «Parar» la corta.
- **La búsqueda solo se da por perdida tras una caída larga de verdad**: 8 juegos seguidos sin respuesta de ningún servidor,
  con sus pausas (unos cuatro minutos), o un juego que falla por la red tres veces. Entonces sale el aviso de siempre.
- **La cola crece** según hace falta, hasta 32768 juegos.
- **El contador** («N de M») cuenta juegos, no reintentos.
- **Topes nuevos:** 16384 ROM en la biblioteca y 32768 carátulas en el índice. 32768 es el máximo de los índices de 16 bits
  que ya usa la Juegoteca.

## Pruebas

- `tests/test_caratula_698.c` (en `make test`), con lo nuevo:
  - un corte de red a mitad: las dos carátulas se encuentran al reintentar;
  - 3000 juegos en la cola, y los 3000 se prueban aunque falle la red al principio;
  - una caída larga se para tras 8 juegos y lo dice;
  - 20000 carátulas en el índice.
- `tests/test_caratulas_todas_834.py` (9 comprobaciones de fuente).
