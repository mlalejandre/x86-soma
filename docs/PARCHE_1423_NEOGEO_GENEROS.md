# Parche 1423: lucha y puzle

<!-- SOMA_1423_NEOGEO_GENEROS -->

Va encima del 1422. Dos plantillas más, que son dos juegos enteros escritos en NeoScript sobre el motor, sin personajes ni niveles de plataformas.

## Duelo en el muelle

Uno contra uno, contra la máquina o contra otro jugador, que entra con su Start en mitad del combate. Puñetazo, patada, patada baja, golpe en el aire y una ola que
se paga con la barra de fuerza. Se gana a dos asaltos, y la máquina se cubre y acierta más cada vez que se la gana.

Para hacer el tuyo: los dibujos son dos hojas de 21 posturas de 96x96 (`graficos/marina.png` y `roque.png`), los golpes son la tabla `GOLPES` de
`codigo/principal.ns`, y lo que decide la máquina, la función `piensa()`. El fondo es el del nivel `muelle`.

## Marea

Se cambian dos piezas vecinas; tres iguales en línea se van y caen otras. El tiempo se acaba, y juntar piezas lo devuelve.

## El compilador

El motor ya no ve los nombres del código del autor. Antes, una variable tuya que se llamara `marca` o `fila` cambiaba lo que hacía el motor con las suyas, o daba un
error en un archivo que no habías tocado.

Un proyecto puede llevar niveles sin personajes, para usar su fondo y su mapa desde el código.

## Lo que no se ha podido comprobar

El equilibrio de la lucha. Las pruebas dicen que se puede ganar y perder; si es divertida, hay que jugarla.

## Pruebas

`tests/test_ng_1423.c` juega a los dos: catorce jugadas seguidas del puzle hasta que se acaba el tiempo, un asalto perdido contra la máquina, la entrada del segundo
jugador, cubrirse, la ola y un combate ganado.
