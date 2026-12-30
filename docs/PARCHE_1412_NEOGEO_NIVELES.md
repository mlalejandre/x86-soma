# Parche 1412: el editor de niveles

<!-- SOMA_1412_NEOGEO_NIVELES -->

Va encima del 1411. En «Crear juegos», los niveles se pintan y se llenan de cosas con el ratón, el teclado o el mando, y el juego en marcha los va
enseñando.

## Qué trae

- `src/apps/neo_est_map.inc`: pincel, goma, relleno y rectángulo, con una casilla o con un trozo de la hoja (arrastrando en ella). El botón derecho
  coge lo que hay debajo.
- Cada casilla puede ser aire, sólida, tablón o pincho; se elige junto a la hoja y se ve encima del mapa.
- Las cosas se colocan con los pies en el suelo, se arrastran y se afinan con las flechas.
- «Jugar desde donde pulses» empieza la partida en ese punto.
- Debajo del mapa se ve el nivel entero, y en rojo los sitios donde se pedirían más de 96 tiras de sprites en una línea, que es lo que la consola no
  llega a pintar. Cuenta los planos y todo lo colocado, no las balas ni lo que se mueva hasta ahí.
- El nivel cambia de tamaño (hasta 1024 casillas de ancho o 256 de alto): crece por la derecha y por arriba, y el suelo no se mueve.

## Pruebas

`tests/test_ng_1412.c`: cada herramienta, con la partida en marcha; que lo pintado se vea en el juego sin empezar otra vez; que deshacerlo todo deje el
archivo como estaba; y 400 archivos de nivel estropeados.
