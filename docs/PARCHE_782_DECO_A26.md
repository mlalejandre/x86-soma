# Parche 782: el Deconstructor completo (9): Atari 2600

Marca: `SOMA_782_DECO_A26`. Noveno de la serie «el Deconstructor completo»: la Atari 2600 entra en el Deconstructor con todo lo de
los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos y `cobertura.txt`). Su procesador
es un 6507 (un 6502 con 13 líneas de dirección), así que el desensamblador y el ensamblador son los de la NES (`deco_6502.c`). Lo
nuevo es la consola: no tiene memoria de vídeo, y los dibujos se buscan de otra manera.

## Lo que sale

```
juego.txt        tamaño, CRC, SHA-256 y el tipo de cartucho (2K, 4K, F8, F6, F4, FA, E0, E7, 3F; con RAM SuperChip o no)
mapa.txt         consola: a26; cpu: 6502
codigo/banco_XX.asm   el programa, un archivo por banco, con la dirección en que lo ve el 6507 ($F000, $F800...)
tiles/           jugador_XXXXX.png: los dibujos de los jugadores, en una columna de 8 píxeles (formato 1bpp de incpng)
fotos/           cuatro fotos de la pantalla mientras se jugaba (solo para ver)
musica/          escenas en WAV
cobertura.txt    banco a banco
```

## Los bancos

Cada tipo de cartucho tiene su tamaño de banco: 4 KB los F8, F6, F4 y FA (se ven enteros en `$F000`); 1 KB los E0 (Parker
Brothers, cuatro ventanas); 2 KB los E7 (M-Network) y los 3F (Tigervision). `a26_rom_dir` (en a26.c) dice qué byte de la ROM está en
cada dirección con los bancos de ese momento, y la dirección en que se ejecutó cada banco al jugar es su `org`. Los bancos que no se
ejecutaron van en la dirección más probable (la ventana fija si la hay, o `$F000`). La RAM de los SuperChip (`$F000-$F0FF`) y la del
E7 tapan los primeros bytes del banco: esos bytes nunca se leen y van como datos.

## Jugar y explorar

`a26.c` avisa de cada instrucción (`deco_traza`), de cada byte que se lee del cartucho (`deco_lee`) y de cada escritura en el TIA
(`deco_tia`); los tres, fuera de la partida guardada (`a26_carga` los pone a cero). 30 segundos con la palanca, el botón y el
interruptor Reset a ratos, y luego por ramas, también con Select (muchos juegos eligen ahí el modo de juego).

## Los dibujos de los jugadores

La 2600 no tiene memoria de vídeo: el programa escribe cada fila del jugador en `GRP0` o `GRP1` mientras se dibuja la línea, casi
siempre con `lda (puntero),y` o `lda tabla,y` y un `sta GRP0` justo detrás. Así que se mira cada escritura en `GRP0`/`GRP1`: si el valor
es el del último byte que se leyó del cartucho (hace 3 instrucciones o menos), ese byte es una fila de un dibujo. Las filas seguidas
(con huecos de hasta 4) forman un dibujo, que sale en un PNG de 8 píxeles de ancho y una fila por byte (`incpng "...", 1bpp, n`:
el formato nuevo `1bpp` de deco.c, 8 bytes por tile, el bit 7 a la izquierda). Muchos juegos guardan los dibujos cabeza abajo,
porque cuentan las líneas hacia atrás.

El campo de juego (`PF0`, `PF1`, `PF2`) tiene un orden de bits distinto en cada registro y la mitad derecha de la pantalla puede ser
otra: se deja como datos.

## Seguir el código sin ejecutarlo

Se marca primero lo ejecutado y se sigue desde ahí (los saltos, `jsr`, las ramas). Además:

| patrón | qué se saca |
|---|---|
| `lda tabla,x` / `sta zp` dos veces y `jmp (zp)` | una tabla de saltos partida (bytes bajos y altos): `db <L…` y `db >L…` |
| `lda tabla,x` / `pha` dos veces y `rts` | el truco de `rts`: la dirección menos uno, `db <L…-1` |
| `$xFFC` y `$xFFE` de cada banco que se ve al final de la memoria | el arranque y la rutina de `BRK`, como `dw L…` |

## Pruebas

- `tests/test_deco_782.c` (en `make test`): un cartucho de 4 KB hecho con el ensamblador del Deconstructor, con un cuadro de verdad
  (VSYNC, VBLANK, 192 líneas con WSYNC) en el que el jugador 0 se dibuja con `lda ($80),y` / `sta GRP0`; lo que solo hace el
  interruptor Select (lo encuentra la exploración); una tabla partida de `jmp ($0084)` con un caso al que no se llega; y la rutina de
  `BRK`, que nadie llama. Da la misma ROM; el jugador sale en un PNG de 8x16; un píxel cambiado va a su byte; y un cambio en el
  código llega a la ROM.
- `tests/prueba_consolas_577.py` (con `SOLO=a26`): en QEMU, en el proceso de ring 3, con el cartucho F8 de `tests/a26_rom_690.py`.
- A mano: el mismo cartucho repetido como 2K, F8, F6 y F4, y cartuchos al azar de los nueve tipos: todos idénticos a la primera.

## Lo siguiente

Las demás consolas, una por parche (las de Z80 con el TMS9918: SG-1000, ColecoVision y MSX; Neo Geo...).
