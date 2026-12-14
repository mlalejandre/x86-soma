# Parche 779: el Deconstructor completo (6): Super Nintendo

Marca: `SOMA_779_DECO_SNES`. Sexto de la serie «el Deconstructor completo»: la Super Nintendo entra en el Deconstructor con todo lo
de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos, los gráficos que no se vieron
y `cobertura.txt`), y la música sale en SPC, el formato de los reproductores de música de Super Nintendo.

## Lo que sale

```
juego.txt        la cabecera (dónde está, LoROM/HiROM/ExHiROM, FastROM o no, título interno, tamaño, región, versión y la suma)
mapa.txt         consola: snes; cpu: 65816; "sumas: si" si la de la cabecera cuadraba (entonces se rehace al montar)
codigo/banco_XX.asm   el programa del 65C816, un archivo por trozo de 32 KB, con la dirección de 24 bits en que se ejecuta
codigo/copiadora.asm  los 512 bytes que algunas copias llevan delante (si los hay)
tiles/           rom_XXXXXX.png (de 4 bits, formato snes de incpng), rom2_XXXXXX.png (de 2 bits), parece_XXXXXX.png,
                 no_en_rom.png y no_en_rom_2bpp.png
sprites/ fondos/ vistas.txt   como en las otras: un cambio en el PNG va a su tile de la ROM (cada vista con su formato)
paletas/         paletas.png (las 256 de la CGRAM que se vieron) y rom_XXXXXX.txt: las que están tal cual en la ROM, editables
musica/          escenas en SPC y WAV
cobertura.txt    trozo a trozo
```

## El 65C816 (`deco_65816.c`)

Una tabla de los 256 códigos con su modo de direccionamiento. El 65C816 tiene un problema que no tienen los otros: lo que mide una
instrucción depende de dos banderas (M para los inmediatos de A, X para los de X e Y). El desensamblador recibe cómo están y el
texto lo dice con las cifras, para que la vuelta dé los mismos bytes sin saber nada de banderas:

| texto | bytes |
|---|---|
| `lda #$12` / `lda #$1234` | inmediato de 8 / de 16 bits |
| `lda $12` / `lda $1234` / `lda $7E1234` | página directa / absoluto / largo |
| `jsr L00_8A2F`, `jmp L00_8A2F`, `bra`, `brl` | del mismo banco (16 bits) |
| `jsl L03_9000`, `jml L03_9000` | largos (24 bits) |
| `mvn $7E,$7F` | origen, destino (en los bytes van al revés) |
| `lda #<L`, `lda #>L`, `lda #^L` | el byte bajo, el alto y el banco |

Ida y vuelta comprobada con las 256 instrucciones, operandos y banderas al azar. En deco.c, `dl` es de 3 bytes con el 65C816.

## Jugar y explorar

`snes.c` avisa de cada instrucción con su dirección de 24 bits y sus banderas (`deco_traza`, detrás de `buf`: fuera de la partida
guardada; `snes_carga` lo pone a cero) y da `snes_rom_dir`. Se juega **sin pintar** (`destino = 0`): todo lo que se mira está en la
VRAM, la OAM y la CGRAM, y así va diez veces más rápido. 30 segundos con pulsaciones a ratos (Start, B, A, Y, la cruceta) y luego
por ramas, con L, R y X también. Cada segundo de los 30 se guarda la memoria del SPC700 para los `.spc`.

Cada 6 cuadros: los sprites de la OAM (con sus tamaños y los dos bancos de tiles), el primer fondo de tiles de 8x8 que se ve (de 2 o
4 bits según el modo, 32x28 celdas desde su desplazamiento) y la CGRAM.

## Dónde va cada trozo

El mapa del cartucho de la Super Nintendo es fijo, así que se sabe adónde va cada salto sin haberlo visto: el Deconstructor usa el
propio mapa de la consola (`snes_rom_dir` sobre la ROM cargada). Cada trozo de 32 KB se escribe con la dirección en que más se
ejecutó (`$808000` en un juego FastROM, `$C00000` en la mitad baja de un HiROM, `$008000` si la de arriba se usó desde el banco 0);
si no se ejecutó, la que le toca por el mapa. Las etiquetas (`L03_8A2F`: trozo 3, dirección `$8A2F` de su banco) valen la dirección
entera; en `dw` van sus 16 bits de abajo.

## Seguir el código sin ejecutarlo

Primero se marca todo lo ejecutado, con las banderas que tenía (`mx[]`, por byte): lo que se siga después no lo pisa. Luego se sigue
desde ahí, los vectores (`$FFE4`-`$FFEE` nativos y `$FFF4`-`$FFFE` de emulación: los del arranque con M y X a 8 bits; los demás sin
saberlas) y lo que va saliendo, llevando M y X: `rep` y `sep` las cambian, `php`/`plp` las guardan y las recuperan, `xce` las pone a
8 bits. Si una instrucción necesita una bandera que no se sabe (un inmediato de `lda` tras un `plp` sin su `php`), se para ahí.
`brk`, `cop`, `wdm` y `stp` se toman por datos si no se ejecutaron. Tablas:

| patrón | tabla |
|---|---|
| `jmp (tabla,x)` y `jsr (tabla,x)` | de direcciones del banco del programa (`dw L00_…`) |
| `lda tabla,x` (de 16 bits) … `pha` … `rts` | el truco de rts: `dw L00_…-1` |
| `lda tabla,x` … `sta puntero` … `jmp (puntero)` | de direcciones |

## Los gráficos y las paletas

Los tiles vistos se buscan en la ROM primero de 4 bits y luego de 2. Las paletas de 16 colores que se vieron en la CGRAM y están
tal cual en la ROM salen en texto (`$0BGR` y al lado `#RRGGBB`) y se incluyen con `incpal`: se pueden editar. Los gráficos que no
se vieron, como en la Master System, con tiles de 4 bits (formato snes).

## La música en SPC

Un `.spc` es la memoria entera del chip de sonido (el programa del SPC700, la canción y las muestras) con sus registros y los del
DSP: los reproductores de música de Super Nintendo lo tocan. Por cada escena de música (como en las otras consolas, por los
silencios del WAV) se guarda la foto de la memoria del primer segundo en que ya sonaba, con el título del juego en la etiqueta
ID666. Comprobado con un reproductor que no es de SOMA (libgme): suena.

## La suma de la cabecera

`deco_snes_sumas` la calcula como la consola: todos los bytes (lo que no llega a una potencia de 2 se repite), con la suma y su
complemento contados como `$0000` y `$FFFF`. Si la ROM original la traía bien, al montar se rehacen las dos.

## Pruebas

- `tests/test_deco_779.c` (en `make test`): el 65C816 de ida y vuelta (256 × 24 al azar, con M y X al azar) y casos sueltos; un
  cartucho LoROM de 64 KB hecho con el propio ensamblador, con lo que los 30 segundos no ven: lo que hace el botón L (lo encuentra
  la exploración), un caso imposible en una tabla de `jmp (tabla,x)`, otro en una del truco de rts, otro en una de punteros, la
  rutina del vector COP que nadie llama (con `rep #$30` / `sep #$30`: sus inmediatos de 16 y de 8 bits salen bien), 16 tiles que
  nunca se cargan (`parece_008000.png`), la paleta en texto y un texto y un mapa de tiles que no salen. Da la misma ROM, un cambio
  en el código llega con la suma rehecha y un píxel cambiado en el fondo llega a su tile.
- `tests/prueba_consolas_577.py` (con `SOLO=snes`): en QEMU, en el proceso de ring 3.
- A mano: las ROM de prueba de PeterLemon/SNES (CPU, PPU, DMA, HiROM, FastROM, SPC700, modo 7, el juego MonsterFarmJump): las
  106 que no llevan Super FX, idénticas a la primera y con etiquetas; las 58 del Super FX dicen que el cartucho lleva un chip que
  la consola de SOMA no tiene (como al jugarlas). Unos 3 segundos cada una en el anfitrión.

## La región antigua de las fuentes

La copia de las fuentes en la región antigua del disco (la de los discos viejos, parche 618) estaba llena y con el Deconstructor de
la Super Nintendo ya no cabía todo. En `ejecutar.py`, `apps/deco` pasa a `SRCFS_LOW_PRIORITY`: ahí cede antes que el resto del
código (el módulo de arranque, parche 607, lleva siempre todas las fuentes).

## Lo siguiente

Las demás consolas, una por parche (PC Engine, Atari 2600, Game Boy Advance...).
