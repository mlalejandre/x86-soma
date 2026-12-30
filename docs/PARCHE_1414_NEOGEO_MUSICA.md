# Parche 1414: música, efectos e instrumentos

<!-- SOMA_1414_NEOGEO_MUSICA -->

Va encima del 1413. En «Crear juegos», el sonido se compone dentro de la ventana y se oye en el chip de la consola.

## Qué trae

- `src/apps/neo_est_son.inc` y `neo_est_sac.inc`: los tres editores. Canciones en tabla, con piano y teclas; efectos con notas que se arrastran y
  «Sorpréndeme»; instrumentos FM, sencillos y voces, con «Traer un WAV…».
- La sala de sonido: un modo del juego de prueba que solo toca lo que le pide el estudio. No va en el cartucho exportado.
- `motor/sonido.asm` guarda las órdenes en una cola de 16, y `motor/sonido.ns`, las que pide el juego. Antes, si se pedían tres sonidos en el mismo
  cuadro, alguno se perdía.
- La orden 5 toca una nota suelta de cualquier instrumento.
- Al cambiar el sonido con el juego en marcha, se reinicia solo el Z80 y la partida sigue (`ng_estado_z80_nuevo`). La música vuelve a empezar.

## Arreglado de paso

- El listado de nombres del ensamblador (`salida/simbolos.txt`) salía en otro orden según cuántos nombres hubiera, y el estudio empezaba la partida de cero sin
  hacer falta. A igual dirección va ahora por el nombre.

## Pruebas

`tests/test_ng_1414.c`: mide lo que sale del chip al tocar canciones, efectos y notas; comprueba que leer y escribir cada archivo da los mismos datos,
los cambios mientras suena, los nombres en todos los archivos que los usan, deshacerlo todo, 1.500 gestos al azar y 400 canciones estropeadas.
