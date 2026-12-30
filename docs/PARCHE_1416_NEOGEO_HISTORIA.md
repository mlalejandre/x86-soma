# Parche 1416: la historia, los textos y la partida en el estudio

<!-- SOMA_1416_NEOGEO_HISTORIA -->

Va encima del 1415. Lo que el motor aprendió en él se hace ahora desde la ventana «Crear juegos».

## Qué trae

- `src/apps/neo_est_his.inc`: el editor de escenas, la tabla de textos por idiomas y los créditos, dibujados con las letras de la consola.
- «Verla en el juego» prueba una escena sola.
- En los personajes: control, muelle, plataforma, arma, llave y puerta; cómo atacan, qué sueltan y qué dicen.
- En los niveles: el título en cada idioma y la escena de antes. En el juego: jugadores, vidas, continuar, menú, imagen del título.
- Al quitar o cambiar de nombre un personaje, una canción o una escena, se arregla en todos los archivos que lo nombran.
- Si las casillas de abajo no caben, se bajan con la rueda.

`src/apps/neo_textos.h` lleva los textos del motor y el paso a las letras de la consola; lo comparten el estudio y el que monta el cartucho.

## Pruebas

`tests/test_ng_1416.c`: hace una escena, la juega, la cambia en marcha, añade un idioma, cambia textos, hace los créditos, prueba los campos
nuevos, cambia nombres, quita cosas, lo deshace todo y da 1.200 gestos al azar.
