# Parche 1428: la lucha se hace con los editores

<!-- SOMA_1428_NEOGEO_LUCHA -->

Va encima del 1427. En «Duelo en el muelle», la plantilla de lucha, dónde pegaba cada golpe y por dónde se le daba a cada luchador eran números escritos
en el código. Ahora se ven y se mueven con el ratón.

## Qué cambia

- Marina y Roque son personajes: `personajes/marina.txt` y `personajes/roque.txt`. Salen en el árbol, con sus pestañas de Animaciones y Dibujo.
- Las cajas de cada dibujo (1425) son las que usa el juego: la roja del dibujo del puñetazo es donde pega el puñetazo; la verde del dibujo agachado es
  por donde se le da agachado. La tabla `GOLPES` del código se queda con lo que no se dibuja: cuánto tarda y cuánto quita cada golpe.
- En Animaciones, con «Solo este dibujo», pulsar un dibujo de la tira de abajo lo enseña para mover sus cajas, sin añadirlo a la animación. Los dibujos
  con cajas suyas llevan una marca.

El combate es el mismo: las cajas son las que había en el código.

## Para hacer otro juego de lucha

Se cambia el dibujo de un luchador (o se trae otro PNG de 96x96 por dibujo), se ajustan sus cajas en Animaciones y se tocan los tiempos en `GOLPES`. El
código lee las cajas con `PERSONAJES[P_MARINA].cajas[dibujo]`.

## Pruebas

`tests/test_ng_1428.c`: el puñetazo da; sin la caja de golpe de su dibujo, deja de dar; con la caja del otro en una esquina, no le llega; y en el estudio
se elige el dibujo del puñetazo, se ve su caja y se mueve.

## Lo que queda de la lista

De lo que salió al repasar la suite, esto sigue sin hacer: comparar dos versiones de un juego con la misma partida grabada, abrir en esta ventana los
juegos desmontados con el Deconstructor, que el explorador sepa jugar géneros que no sean plataformas o naves, un editor para los efectos de línea,
importar música de otros formatos, y que el ayudante vea la pantalla.

## Sin verificar

El equilibrio del combate no lo ha probado nadie jugando. No está probado en una consola real.
