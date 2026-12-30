# Parche 1426: paso a paso, vigilar una variable y el vídeo por dentro

<!-- SOMA_1426_NEOGEO_PASOS -->

Va encima del 1425. Hasta ahora el estudio sabía pararse en una línea y enseñar las variables. Faltaba lo que hace falta para encontrar un fallo de
verdad.

## Paso a paso

Parado en una línea, se puede seguir despacio: **Línea** (F7), **Entrar** (Mayús+F7), **Salir**, **Instrucción** (Ctrl+F7) y **Seguir** (F6), que ahora
para en la siguiente parada aunque esté en el mismo cuadro. En «Por dentro» salen los registros y la instrucción.

El juego no se para a mitad de un cuadro. Al empezar cada cuadro se guarda cómo está todo; un paso es repetir ese cuadro desde el principio, que sale
idéntico, y hacer la foto un poco más adelante. Así lo que se ve es exacto, el sonido no se descoloca y volver atrás en el tiempo sigue valiendo. Si el
paso acaba en otro cuadro, se juegan los que hagan falta (hasta tres segundos).

## Vigilar una variable

El ojo de cada variable: el juego se para cuando cambia. Dice lo que valía, lo que vale y qué línea lo ha hecho. Se mira después de cada instrucción.

## El vídeo por dentro

«Vídeo», en «Por dentro»: las tiras de sprites que hay puestas (una a una, y pintadas sin lo demás), las 256 paletas, la capa fija y las casillas del
cartucho con la paleta que se elija. Sale de la memoria de vídeo de la consola y de los gráficos de `salida/juego.neo`.

## Dos fallos del compilador que esto ha sacado

Al ir línea a línea se veía que las líneas no cuadraban:

- El ensamblador contaba un renglón por instrucción detrás de cada directiva `linea`, así que la segunda instrucción de una línea de NeoScript quedaba
  apuntada en la línea siguiente. «Pararse aquí» paraba una instrucción antes, y lo que cuesta cada línea salía repartido con la de al lado. Ahora
  `linea` vale para todo lo que sigue, y `lineas` (nueva) es la que cuenta renglones, para los bloques de ensamblador copiados tal cual.
- La comparación de un `if` quedaba apuntada en la última línea de su bloque.

El código que se genera es el mismo. Cambia `salida/lineas.txt`.

## Por dentro

- `ng.h`: `deco_cuadro`, un aviso al empezar cada cuadro. No va en las partidas guardadas.
- `ng_depura.h`: `ngd_repite()`, `ngd_vigila()`, `ngd_cuadro()` y la foto con por qué paró, la instrucción anterior y lo que hay en el contador.
- `EMU_C_DEPURA`: 4, un paso; 5, vigilar; 6, dejar de ir paso a paso.
- `neo_juego.h`: `nj_paso()`, `nj_vigila()`, `nj_video()`.
- `neo_est_vid.inc`: el visor.
- El ensamblador escribe `salida/listado.txt`: cada instrucción del 68000 tal como se escribió, con su dirección. De ahí sale la que se enseña al parar.

## Pruebas

`tests/test_ng_1426.c`: una línea sin entrar, cinco seguidas, seguir dentro del mismo cuadro, entrar y salir de una función, doce instrucciones de una en
una (cada una sale de la anterior), que repetir el cuadro deja la memoria igual, un paso desde la pausa, la variable vigilada (con el cartucho montado
otra vez también), las líneas del `if` y de la llamada, y el visor: lo que pinta coincide con lo que pinta la consola en más del 90 % de los puntos.

## Sin verificar

No está probado en el equipo real con el emulador en su proceso aparte: las pruebas usan el mismo código de pasos, pero sin el proceso por medio.
