# Parche 906 — 32X: juegos que no cargan, sin sonido o con un pitido

<!-- SOMA_906_32X_JUEGOS -->

El autor probó juegos de 32X en el ThinkPad: unos no cargan, otros no suenan y otros dan un pitido estridente. El emulador del 711 solo
se había probado con su propio cartucho de prueba; no tengo los juegos comerciales, así que este parche arregla lo que se ve con
cartuchos hechos como los de verdad y añade lo necesario para encontrar el resto con los juegos del autor.

## Qué se ha comprobado con el arranque de verdad

Todos los juegos del 32X empiezan con el mismo código de arranque de Sega en 0x3F0 (comprueba "MARS", enciende el adaptador, suelta los
SH-2, mira si dieron error y espera a que la BIOS le pase la suma de la cabecera). El cartucho del 711 no lo usaba. Con un cartucho
local que lleva ese código (del kit libre de 32X de Chilly Willy, no se incluye en SOMA), arranca bien: los SH-2 escriben "M_OK" y
"S_OK", la 68000 llega a 0x880800 y los dos SH-2 corren el programa del cartucho.

## Qué cambia

- **Reconocer la ROM.** No todas dicen «SEGA 32X» en la cabecera (las hechas con el kit de Chilly Willy dicen «SEGA GENESIS»). Un
  `.bin`, `.md` o `.gen` así se abría como de Mega Drive y no arrancaba. Ahora también vale si el vector de arranque de la 68000 es
  0x3F0, el arranque estándar del 32X. El Deconstructor lo acepta igual.
- **El condensador de la salida del PWM.** En la consola la salida PWM pasa por un condensador que quita la continua. Aquí no: un juego
  que deja el PWM quieto lejos del centro (lo normal al no sonar nada: el valor 1) sumaba un nivel fijo de -12000 al sonido de la Mega
  Drive, que se saturaba (un sonido estridente o roto, o tan bajo que no se oía). Ahora la salida pasa por un paso alto de unos 14 Hz.
- **La DMA de los SH-2 con TCR a 0** hace 0x1000000 transferencias, como el chip. Antes acababa en la primera: un juego que mueve el
  sonido o los gráficos por DMA con ese valor se quedaba sin datos.
- **`emulacion.txt`.** El Deconstructor (que juega 30 s con el emulador) escribe en la carpeta lo que vio: si los SH-2 se soltaron,
  dónde está cada procesador, las instrucciones ilegales de cada SH-2, los registros de comunicación, las interrupciones lanzadas, el
  PWM (control, ciclo, pulsos sin muestra, escrituras con la cola llena, peticiones de DMA atendidas o sin DMA preparada) y las 16
  primeras direcciones que no se emulan que tocó el juego. Con eso se arregla lo siguiente sin tener los juegos.

## Comprobado

`tests/test_32x_906.c` (19): reconocer (SEGA GENESIS con arranque en 0x3F0 sí, en 0x200 no, SEGA 32X sí, sin SEGA no); con el PWM
quieto en 1 el sonido empieza en -12000 y medio segundo después está en 0 (antes se quedaba en -12000); un tono de 30 Hz sigue sonando
fuerte; la DMA con TCR a 0 sigue tras 0x100000 transferencias y con TCR a 3 acaba en tres; y el texto de `emulacion.txt`.
`test_32x_711` (63) sigue bien.

## Qué falta

Los juegos concretos del autor: con el nombre de cada uno y `emulacion.txt` de su carpeta del Deconstructor se ve qué toca.
