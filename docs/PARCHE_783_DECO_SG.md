# Parche 783: el Deconstructor completo (10): SG-1000

Marca: `SOMA_783_DECO_SG`. Décimo de la serie «el Deconstructor completo»: la SG-1000 de Sega (y la SG-1000 II y los cartuchos de la
SC-3000) entra en el Deconstructor con todo lo de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las
tablas de saltos, los gráficos que no se vieron y `cobertura.txt`). Por dentro se parece mucho a la Master System (el mismo Z80, el
mismo SN76489 y, en los cartuchos de más de 48 KB, el mismo mapeador), así que `deco_sg.c` sale de `deco_sms.c`. Lo distinto es el
vídeo: un TMS9918A, el abuelo del VDP de la Master System, que también llevan la ColecoVision y el MSX.

## Lo que sale

```
juego.txt        tamaño, CRC, SHA-256, si usa el mapeador de bancos y el modo de vídeo que se vio (gráfico I o II, texto)
mapa.txt         consola: sg; cpu: z80
codigo/banco_XX.asm   el programa, un archivo por banco de 16 KB, con la dirección en que se ejecuta
tiles/           rom_XXXXXX.png: los patrones que están en la ROM (formato 1bpp de incpng); parece_XXXXXX.png; no_en_rom.png
sprites/ fondos/ vistas.txt   con sus colores; un cambio en el PNG va a su patrón de la ROM
musica/          escenas en VGM (lo que se mandó al SN76489) y WAV
cobertura.txt    banco a banco
```

## Los patrones del TMS9918

Los dibujos del TMS9918 son patrones de 8x8 y un bit (8 bytes, un byte por fila, el bit 7 a la izquierda): el mismo formato `1bpp`
que la Atari 2600 (parche 782). Los colores van aparte: en el modo gráfico I, dos (el del 1 y el del 0) por cada 8 patrones; en el
gráfico II, dos por cada fila de cada patrón. Por eso en `tiles/` los patrones salen en blanco y negro (blanco el 0, negro el 1) y los
colores siguen en el código, como datos.

Cada 6 cuadros se mira el VDP: los patrones del fondo (256 en el modo I; 768, en tres tercios, en el II) y los de los sprites (8x8 o
16x16: en los grandes, cuatro patrones seguidos: arriba a la izquierda, abajo a la izquierda, arriba a la derecha y abajo a la
derecha). Se buscan en la ROM: hacen falta 4 patrones seguidos (32 bytes) para dar por buena una región, porque un patrón suelto de 8
bytes se parece a cualquier cosa.

En `sprites/` cada grupo de sprites que se tocan sale con su color (el rosa es transparente). En `fondos/`, el mapa de 32x24
(256x192) con sus colores. En las vistas, cada casilla lleva sus dos colores (`vistas.txt`: el del 0 y el del 1), y un píxel cambiado
va al bit de su patrón. En el fondo solo se pueden editar las casillas que tienen dos colores distintos y, en el modo gráfico II, los
mismos en sus 8 filas.

Los patrones que no se vieron (`parece_`) se buscan con una regla para dibujos de un bit: pocos píxeles sueltos, muchos vecinos
iguales, y al menos 16 patrones seguidos.

## Jugar, explorar y seguir el código

`sg.c` avisa de cada instrucción (`deco_traza`) y de lo que se manda al SN76489 (`deco_oye`); los dos, fuera de la partida guardada.
`sg_rom_dir` dice qué byte de la ROM está en cada dirección: sin mapeador, la ROM entera desde `$0000` (y en los cartuchos de 32 KB o
menos, `$8000-$BFFF` es la RAM del cartucho); con él, como la Master System. Se exploran las ramas también con el botón de pausa,
que va a la NMI (`$0066`). El código se sigue como en la Master System: los vectores (rst y `$0066`), las tablas de `jp`, las tablas
de punteros con `jp (hl)` y las que van detrás de un despachador.

## Pruebas

- `tests/test_deco_783.c` (en `make test`): un cartucho de 32 KB hecho con el ensamblador del Deconstructor, en el modo gráfico I
  con un fondo de ladrillos y bolas y un sprite de 16x16, con lo que solo hace la pausa (lo encuentra la exploración), un caso
  imposible en una tabla de `jp`, un estado al que no se llega en una tabla de punteros, otro detrás de un despachador en `rst $10`,
  la rutina de `rst $08` que nadie llama, 32 patrones que nunca se cargan (salen en `parece_`) y un texto y un mapa que no deben
  salir. Da la misma ROM; un cambio en el código llega a la ROM; un píxel del fondo y otro del sprite llegan, cada uno, a un bit.
- `tests/prueba_consolas_577.py` (con `SOLO=sg`): en QEMU, en el proceso de ring 3, con el cartucho de `tests/sg_rom_703.py`.
- A mano: el cartucho de la prueba como 48 KB y con 32 KB al azar detrás (64 KB, con el mapeador), con la cabecera de una
  copiadora, el de `tests/sg_rom_703.py` y cartuchos al azar: todos idénticos a la primera.

## Lo siguiente

Las demás consolas, una por parche (la ColecoVision y el MSX, con el mismo TMS9918; Neo Geo...).
