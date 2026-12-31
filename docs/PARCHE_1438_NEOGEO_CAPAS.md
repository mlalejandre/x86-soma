# Parche 1438: rampas y una capa por delante

<!-- SOMA_1438_NEOGEO_CAPAS -->

Va encima del 1437. Los niveles de Neo Geo tenían un fondo y un suelo hecho de escalones. Ahora hay cuestas, y casillas que tapan a los personajes.

## Rampas

Seis tipos de casilla más: dos de 45 grados (`sube` y `baja`) y las suaves, que van de dos en dos (`sube1` `sube2`, `baja1` `baja2`). En el editor de niveles son los
triángulos naranjas de debajo de Pincho. Con las dos mitades elegidas en la hoja se ponen de una vez.

- El centro del cuerpo va pegado a la cuesta, sin dar saltitos al bajar y sin engancharse en el escalón del final. Parado no resbala, y se puede saltar desde ella.
- Los enemigos que patrullan las cruzan y siguen dando la vuelta en los huecos y en las paredes. Vale para personajes de cualquier tamaño.
- Las balas se paran en la tierra de la rampa.
- Desde abajo se atraviesa, así que por debajo va suelo sólido.

Un nivel sin rampas no gasta nada en esto.

## La capa de delante

Con **Delante** (o la tecla D), el pincel, la goma, el relleno y el rectángulo trabajan en otra capa de casillas, que se pinta por encima de los personajes y no se
choca con ellos. Mientras se pinta, lo demás se ve apagado. En el archivo del nivel es `delante: 112x14`, detrás del mapa.

La consola pinta como mucho 96 tiras en cada línea. La capa usa 21, pero solo en las filas que tienen algo, y si una línea se llena es lo primero que falta.
El editor lo cuenta en la raya de debajo del mapa. Funciona también en los juegos de lucha.

## En código

`pon_plano(DELANTE, mapa, ancho, alto, casillas, paleta)`, `mueve_plano(DELANTE, x, y)` y `quita_delante()`. El plano se queda con las tiras de la 360 a la 380, y las
del resto de sprites van de la 1 a la 359. `en_rampa(x, y)` dice si un punto está dentro de la tierra de una rampa.

## En la plantilla

El campo tiene una loma antes de la meta y hierba y matas por delante. La cueva, enredaderas. Las casillas nuevas están en `graficos/suelo.png`.

## Lo que se ha arreglado de paso

- **El suelo en perspectiva (1432) temblaba.** Si llegaba hasta el final de la pantalla, en un cuadro de cada dos salía corrido siete líneas. La última línea
  dejaba dicho cuándo empezar el cuadro siguiente, y a veces el fin de cuadro llegaba antes. Ahora se deja dicho una línea antes. La prueba de entonces miraba un solo
  cuadro; ahora mira seis seguidos. Pasaba también en la plantilla de lucha.
- La posición de la cámara se calcula aparte y se pone de una vez.

## Pruebas

`tests/test_ng_1438.c` recorre en la consola emulada una loma con las seis rampas, de ida y de vuelta, y mide en cada cuadro lo que se separan los pies de la cuesta (un
punto como mucho). También saltos, un muro al final, dos enemigos (uno de 64x64) y las balas. De la capa mira la imagen punto a punto: que tapa, que va con el suelo, que
aguanta con 36 personajes grandes, en un nivel alto, y que no deja rastro en el siguiente. Y el editor.

## Sin verificar

En una consola real no se ha probado.
