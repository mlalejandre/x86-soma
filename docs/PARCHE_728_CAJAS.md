# Parche 728 — Cajas de juego hechas aquí

Marcador: `SOMA_728_CAJAS`

En un sistema recién instalado no hay carátulas descargadas, así que la Juegoteca entera se veía con las carátulas que dibuja
Consolas: un rectángulo de color con el título. Como es lo primero que se ve (y lo que saldrá en el vídeo), ahora parecen cajas de
la época.

## La caja

- **El lomo.** Arriba, una franja negra con el nombre de la consola y, debajo, una línea fina de su color, como en las cajas de
  verdad.
- **El fondo.** Un degradado del color de la consola, más oscuro abajo.
- **Un dibujo vectorial suave según el género**, que cambia un poco con cada título (posición y piezas, sacadas del título), para
  que dos juegos del mismo género no sean iguales:

  | Género | Dibujo |
  |---|---|
  | Plataformas | Sol, plataformas y monedas |
  | Disparos y matamarcianos | Estrellas y una nave |
  | Deportes | Un balón con sus costuras y el campo |
  | Carreras y conducción | Una carretera en perspectiva |
  | Puzles y tablero | Piezas de cuatro bloques |
  | Rol, aventura y estrategia | Montañas y la luna |
  | Lucha y beat'em up | Dos golpes cruzados |
  | Laberinto y acción | Pasillos y un punto |
  | Los demás | Círculos concéntricos |

- **El título.** Grande, en negrita y con sombra. Las líneas se ajustan al alto que queda.
- **Abajo.** Una franja oscura con el género y el año, en claro para que se lea también cuando la tarjeta está atenuada (juegos
  que no tienes).

Las carátulas de verdad (las de libretro-thumbnails o las tuyas) se siguen usando en cuanto están. Las cajas solo salen mientras
no hay ninguna.

## Arreglos

- **«Descargar…» en juegos que ya tienes.** La ficha de un juego que ya tenías ofrecía descargarlo. Fallo del parche 723: la línea
  de «Editar» rompió la cadena de `if`/`else`. Ahora un juego tuyo enseña Jugar (y Editar si es tuyo en Python), y nada de
  descargar.
- **La pista de la barra lateral** menciona el mando: «Flechas o mando · A abre · Start juega».

## Pruebas

**`test_mdapp_372`** (302, +1): la ficha de un juego tuyo tiene Jugar y no tiene ningún botón de descargar. Todas las capturas de
la Juegoteca salen ya con las cajas nuevas.
