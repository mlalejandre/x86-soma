# Parche 1436: encoger sprites

<!-- SOMA_1436_NEOGEO_ENCOGE -->

Va encima del 1435. La Neo Geo encoge los sprites sin gastar procesador, y hasta ahora solo se podía desde el código. Ahora está en la ficha de cada personaje.

## En el estudio

En un personaje:

- **Tamaño, por ciento**: de 5 a 100. La consola encoge, pero no agranda: hay que dibujarlo al tamaño más grande. Sus cajas encogen con él y sigue pisando
  donde pisaba, así que los niveles no se tocan.
- **Crece al salir** (vista Completa): llega a su tamaño en esos cuadros, como si viniera de lejos. Mientras, no se mueve ni hace daño. Una bala crece volando.
- **Se encoge al morir**, o al cogerlo si es una moneda o una llave.
- **Late hasta** y **Late cada**: se encoge y vuelve, sin parar.

En *Animaciones*, el recuadro «En el juego» lo enseña con su tamaño y en marcha. En el mapa sale como se va a ver.

En el archivo del personaje: `tamano: 60`, `crece: 40`, `encoge: si`, `late: 80`, `late_cada: 40`.

## En código

- `talla(actor, n)`: encoge un actor. Con 255 está entero y con 128, a la mitad. Le pueden dar donde se le ve; con las paredes choca como si estuviera entero.
- `pinta_a(casilla, cx, pies, cols, filas, paleta, modo, tanto)`: un dibujo a `tanto`/256 de su tamaño, centrado y con los pies en su sitio.

De ancho va de 16 en 16 avos, que es lo que permite la consola. De alto es exacto, salvo con 16 casillas justas, que va de 16 en 16 puntos.

## Lo que se ha arreglado de paso

- `pinta_encogido` dejaba ver, por debajo del dibujo, casillas de lo que hubiera pintado antes en esas tiras. La consola encoge el dibujo y no el hueco por
  el que se ve. Ahora el hueco se recorta y lo que sobra se vacía.
- Un dibujo podía salir con las casillas del fondo del nivel anterior, si usaba las mismas tiras.
- **La música del título podía no sonar.** El Z80 tarda más de un cuadro en empezar de cero, y las órdenes que llegaban mientras tanto se perdían.
- En *Por dentro → Vídeo*, los sprites encogidos salían más bajos de lo que son.

## En las plantillas

El corazón de las plataformas late, y en las naves los enemigos se encogen al caer.

## Pruebas

`tests/test_ng_1436.c` mira la imagen de la consola: el dibujo a 64 altos y 16 anchos, del derecho y del revés, sin que asome nada por debajo; un personaje a la mitad,
latiendo, creciendo y encogiéndose, con sus cajas; el jugador encogido, que anda y salta; y el estudio.

## Sin verificar

En una consola real, la tabla con la que se saltan líneas puede dejar el dibujo una línea más alto o más bajo.
