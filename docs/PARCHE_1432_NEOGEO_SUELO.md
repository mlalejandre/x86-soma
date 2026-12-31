# Parche 1432: el suelo en perspectiva

<!-- SOMA_1432_NEOGEO_SUELO -->

Va encima del 1431. El suelo de los juegos de lucha: cada línea se mueve a su velocidad, más deprisa cuanto más cerca.

## En el estudio

En un nivel, **Suelo en perspectiva** elige el dibujo; debajo salen la línea de la pantalla en la que empieza y lo que se mueve arriba y abajo. Se ve en el
mapa, y la cuenta de tiras por línea lo tiene en cuenta. En el archivo del nivel:

    suelo: graficos/tablas.png
    suelo_linea: 180                 de 64 a 216
    suelo_velocidad: 0.7 1.36        arriba y abajo, de 0 a 4

El dibujo se repite: 16, 32, 64 o 128 puntos de ancho y de 16 a 160 de alto. El suelo solo se ve: para pisarlo hacen falta casillas sólidas, que pueden ser
transparentes. En un nivel con suelo el mapa mide 14 casillas de alto.

En código: `pon_suelo`, `cambia_suelo`, `mueve_suelo` y `quita_suelo` (`motor/lineas.ns`).

El duelo en el muelle ya lo usa: las tablas se abren al andar.

## Lo que gasta

- **Tiras por línea**: de 21 a 28, solo en las líneas del suelo. Con fondo (21) y casillas (21) quedan de 26 a 33 para los personajes.
- **Procesador**, medido con el suelo desde la línea 160: 26 % el juego entero; con cielo, 36 %; con cielo, fondo y ondas, 44 %. Sin perder cuadros.
- **Paletas**: van detrás de las del fondo; entre los dos, 16 como mucho.

Las tiras del suelo van unidas y con un aviso del vídeo en cada línea se mueve la primera: una escritura mueve las demás.

## Pruebas

`tests/test_ng_1432.c` compara cada línea de la pantalla con dónde tiene que estar el dibujo, a varias posiciones y a la vez que el cielo y las ondas; los
errores en los datos; y en el estudio, elegirlo, verlo en el mapa y jugar.

## Sin verificar

En una consola real. Allí cada línea se prepara mientras se ve la anterior, así que el suelo podría salir corrido una línea.
