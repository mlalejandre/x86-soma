# Parche 1252: las barras de desplazamiento, y un repaso de las ventanas

<!-- SOMA_1252_BARRAS -->

Va encima del 1251. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué arregla

Lo avisó el autor: las barras de desplazamiento no funcionaban al ver las fichas. Eran dos fallos distintos.

- **En SOMA PC y SOMA MAC la barra de la ficha solo estaba pintada.** No se podía coger ni pulsar. Lo mismo la de la lista de juegos de SOMA PC. Además, caía sobre los últimos puntos de la ventana, que sirven para cambiarle el tamaño.
- **Con la ventana maximizada, al llevar el ratón al borde de la pantalla se cogía el marco.** La ventana dejaba de estar maximizada y no se movía nada. Le pasaba a todas las ventanas de SOMA, también a la de Consolas. Una ventana maximizada ya no tiene bordes de los que tirar.

## Cómo quedan

- La barra se arrastra, y pulsando fuera del tirador avanza una página. Está apartada del marco y es más ancha. Se ilumina al pasar el ratón.
- La llevan las fichas de los treinta ordenadores, la lista de juegos de SOMA PC y la galería de SOMA MAC, que solo tenía dos flechas.
- En la ventana de Consolas (la ficha de cada consola y la de cada juego) ya se podían arrastrar, pero casi no se veían. Ahora se ven.
- **Teclado**: arriba y abajo, RePág, AvPág, Inicio y Fin mueven la hoja. En las fichas de los ordenadores, izquierda y derecha pasan al anterior y al siguiente. En las galerías de SOMA PC y SOMA MAC, las flechas eligen el ordenador e Intro lo enciende.

## Lo demás del repaso

- El aviso de abajo tapaba ocho segundos los botones de la carpeta de las ROM, y si era largo salía cortado. Ahora se pinta encima de los ordenadores, en las líneas que haga falta, y se quita pulsándolo.
- La línea del tiempo de las fichas: con treinta ordenadores, unos nombres no salían y otros se pisaban. Los de los Mac van en dos filas y ninguno se pinta encima de otro.
- En SOMA MAC, el botón que tenía el ratón encima se veía igual que el elegido. Ahora es gris.
- El Lisa apagado invitaba a dejar archivos en «Compartida», que no entiende. Ya no.
- Los nombres de disco y de juego que no caben acaban en puntos suspensivos, no a media letra.

## Cómo está hecho

- `src/apps/maq_barra.h`: la barra, el aviso y el recorte de los nombres, comunes a las dos ventanas.
- `her_win_hit_target` (`src/ui/gui_ventanas.c`): la ventana maximizada solo tiene título, botones y contenido.

## Comprobado

Las pruebas hacen lo que hace una persona: coger el tirador, arrastrarlo saliéndose de la barra, soltarlo, pulsar en la pista y usar las teclas.

- `test_fichas_1227`: las cuatro hojas de los treinta ordenadores, en las dos ventanas y a tres tamaños.
- `test_pc_app_1203`: la lista con cuarenta juegos. `test_mac_app_1224`: la galería, las flechas y el aviso.
- `test_mdapp_372`: la ficha de cada consola, la de un juego y la lista de consolas, a cuatro tamaños de ventana.
- Los bordes de la ventana maximizada, con una prueba suelta de esa función. Sin probar con un ratón de verdad.

## Archivos protegidos

No toca ninguno.
