# Parche 1442: sonidos en las animaciones

<!-- SOMA_1442_NEOGEO_PISADAS -->

Va encima del 1441. Un personaje solo podía sonar al saltar, atacar, herirlo o morir. Ahora cualquier dibujo de una animación puede llevar su sonido: las pisadas, el
aleteo, el martillo al dar en el suelo.

## Qué hay

- En **Animaciones**, con un paso elegido, el altavoz de la derecha abre la lista de efectos. El paso que suena lleva un altavoz pequeño.
- A mano, detrás del tiempo: `anim anda: 2*6 3*6+pisada 2*6 4*6+pisada`.
- Suena cada vez que sale ese dibujo, y solo si el personaje está en la pantalla. En una animación que no se repite, el último suena una vez.
- Un personaje puede llevar 16 efectos distintos. En la lucha, los sonidos siguen yendo en los golpes.

## Arreglos

- Al cambiar el nombre a un efecto, también se cambia en las animaciones, en los golpes de la lucha y en las zonas de los niveles. Antes, en los golpes y en las zonas se
  quedaba el nombre viejo y el juego dejaba de montarse.
- Un efecto recién creado sale enseguida en los menús de los personajes.

## Pruebas

`tests/test_ng_1442.c`: lo pone con el ratón, cuenta las veces que suena en la consola emulada andando, parado y al repetirse, cambia el nombre del efecto, lo quita, y mira lo que
se dice cuando está mal escrito.
