# Parche 1443: el editor del marcador

<!-- SOMA_1443_NEOGEO_MARCADOR -->

Va encima del 1442. Los puntos, las vidas y la energía salían siempre en el mismo sitio y con los mismos colores: para moverlos había que cambiar el código del motor.

## Qué hay

- En «El juego», la pestaña **Marcador**: la pantalla de la consola con cada cosa en su sitio, para arrastrarla, quitarla y cambiarle el color, las cifras y el dibujo.
- La energía y la vida del jefe, en dibujos, en barra o en cifras.
- Dos números tuyos, `marcas[0]` y `marcas[1]`.
- Avisa si dos cosas se pisan.

Se guarda en `proyecto.txt` (`marcador vidas: 9 1 rojo icono 3`) y lo que está como siempre no se escribe. Un juego que no diga nada sale igual que antes. Está explicado en
`docs/NEOGEO_ESTUDIO.md` y en `motor/LEEME.txt`.

## Los fundidos

Oscurecer y aclarar la pantalla al empezar un nivel se hacía justo en el tiempo de un cuadro: con los dos colores nuevos ya no cabía. Ahora lo hace una rutina en
ensamblador y sobra tiempo: en la prueba del motor se pierden 3 cuadros en vez de 6, los de cargar los niveles.

La cuenta de cuadros empieza ahora en cero en cada nivel: una partida grabada ya no depende de lo que tarde en cargar. Las cinco que lleva el juego de muestra se han
vuelto a hacer con el explorador. **Las que tengas grabadas de antes puede que ya no acaben igual**: en «Pruebas» se ve cuáles, y se hacen otra vez.

## Lo que no hace

No vale para los juegos de lucha, que tienen su propio marcador en `motor/lucha.ns`.

## Pruebas

`tests/test_ng_1443.c`: lee la capa de letras de la consola emulada y mira que cada cosa está donde se ha puesto, con su color y su forma, con uno y dos jugadores y con el
jefe; los fallos; y el editor entero, con el ratón y con las flechas.
