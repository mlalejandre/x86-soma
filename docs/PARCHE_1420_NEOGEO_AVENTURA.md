# Parche 1420: El faro dormido, un juego entero

<!-- SOMA_1420_NEOGEO_AVENTURA -->

Va encima del 1419. Añade una plantilla que es un juego terminado y la lista de comprobación del cartucho.

## El juego

A un faro le han quitado la linterna. Nora, y Teo si alguien coge el segundo mando, van a buscarla: la playa, el pinar, la cueva de sal, el faro por dentro y
Tenazón, un cangrejo ermitaño que la lleva de concha. Son cinco niveles con música propia, ocho clases de enemigo, un jefe, escenas, carteles, créditos y
demostraciones en el título, en español e inglés.

Todo está hecho aquí: los dibujos, las canciones y los niveles salen de `tools/neo_arte_faro.py`.

## Lo que ha cambiado en el motor y en el explorador

- Las cosas de un nivel aparecen y se guardan también según lo alto, no solo según lo ancho. En un nivel que sube, antes se intentaban crear todas en cada cuadro
  y el juego iba a la mitad.
- El explorador sabe ir a por la llave antes que a la meta, y en un nivel más alto que ancho cuenta lo que sube.

## La lista del cartucho

`src/apps/neo_est_lis.inc`, en la pestaña Cartucho. Cada línea sale de algo medido: el informe del montaje, las pruebas, el inspector de la partida y los archivos.

## Lo que no se ha podido comprobar

No ha pasado por una consola de verdad. Las canciones están comprobadas como datos y como sonido que sale del chip, pero no las ha oído nadie.

## Pruebas

`tests/test_ng_1420.c`: se monta sin avisos, los cinco niveles sin perder cuadros, las cinco partidas grabadas acaban los cinco niveles, y la lista.

Si cambia el motor y las partidas dejan de valer, se hacen otra vez con el explorador («A fondo», en Pruebas) y se copian de `pruebas/` a
`src/apps/neo_motor/aventura/pruebas/`.
