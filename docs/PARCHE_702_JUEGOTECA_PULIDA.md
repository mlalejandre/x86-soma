# Parche 702 — Juegoteca (7): repaso desde el punto de vista del jugador

<!-- SOMA_702_JUEGOTECA_PULIDA -->

Un repaso de la Juegoteca usándola como la usaría un coleccionista, buscando lo que molesta, lo que se echa de menos y lo
que va lento.

## Más rápido de usar

- **Teclado en la cuadrícula:** con las flechas se mueve un cursor de tarjeta en tarjeta (la cuadrícula se desplaza para
  enseñarlo), Intro abre la ficha, Espacio juega si tienes la ROM, y empezar a escribir busca, sin tener que pinchar el buscador
  (también con `/`).
- **Teclado en la ficha:** ← y → pasan al juego anterior o siguiente de la lista, 1-9 y 0 ponen la nota (el 0 es un 10), F marca
  el favorito, Intro juega y Esc vuelve con el cursor en el último juego visto. Arriba a la derecha están los botones ‹ › y
  «7 de 158», y abajo, un recordatorio de las teclas.
- **Jugar desde la tarjeta:** el botón ► Jugar de cada tarjeta abre el juego directamente. Pinchar en el resto de la tarjeta
  sigue abriendo la ficha.
- **Seguir jugando:** en *Todos los juegos*, arriba, el último juego que jugaste con su carátula, consola, fecha y tiempo, y un
  botón grande para seguir.
- **Sin ROM:** si la biblioteca está vacía, una franja explica dónde copiarlas, y la enciclopedia se sigue viendo entera.

## Más agradable

- **Desplazamiento suave:** la rueda fija a dónde ir (media fila por paso) y la cuadrícula llega deslizándose, un tercio de lo
  que falta en cada tick. Tiene una barra de desplazamiento fina.
- **La tarjeta bajo el ratón** se levanta, con una sombra más honda y un borde claro. El cursor del teclado se marca en azul.
  Solo se repinta cuando cambia la tarjeta de debajo, no con cada movimiento del ratón.
- **Ficha con ambiente:** el fondo es la propia carátula reducida a 12 × 16, ampliada con suavizado y oscurecida. Cada juego
  tiene así su propio color.
- **Carátulas generadas:** el título va en negrita y con un tamaño según la tarjeta, y el género sale encima del año.

## Más rápido por dentro (con el 698)

- La lista se ordena por índices con mezcla estable, y las claves se calculan antes de ordenar (antes se buscaba en tu colección
  en cada comparación).
- Los nombres del catálogo se normalizan una sola vez (`jt_busca`), y la carátula de cada ROM se resuelve una vez por versión
  del índice.
- Los recortes de texto ya no rompen el recorte de la cuadrícula: los recortes se anidan.

## Pruebas

`test_mdapp_372` (121): las flechas por la cuadrícula, Intro, flechas en la ficha, el número y la F, Esc con el cursor en el
último juego, escribir para buscar, *Seguir jugando*, la rueda con su desplazamiento suave hasta llegar, y Jugar desde la
tarjeta. `prueba_consolas_577` en QEMU: 68 de 68.
