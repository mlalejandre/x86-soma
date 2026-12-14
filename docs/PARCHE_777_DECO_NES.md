# Parche 777: el Deconstructor completo (4): NES

Marca: `SOMA_777_DECO_NES`. Cuarto de la serie «el Deconstructor completo»: la NES entra en el Deconstructor, y entra ya con todo
lo que la Game Boy y la Mega Drive ganaron en los parches 774 a 776 (explorar por ramas, seguir el código sin ejecutarlo, las
tablas de saltos, los gráficos que no se vieron y `cobertura.txt`).

## Lo que sale

```
juego.txt        la cabecera iNES (mapeador, PRG, CHR, espejo, batería, trainer), sumas y la ficha de la Juegoteca
mapa.txt         consola: nes; los archivos de código, en orden; los trozos de gráficos
codigo/cabecera.asm   los 16 bytes iNES (y el trainer)
codigo/prg_XX.asm     el programa del 6502, un archivo por trozo de 8 KB, con la dirección en que se ejecuta (org)
codigo/chr.asm        el CHR: incpng "tiles/chr_XX.png", nes, 512 por banco de 8 KB (y lo que sobre al final del archivo)
tiles/           chr_XX.png (todo el CHR), rom_XXXXXX.png (tiles vistos que están en el PRG: cartuchos con CHR en RAM),
                 parece_XXXXXX.png (los que no se vieron pero lo parecen), no_en_rom.png
sprites/ fondos/ vistas.txt   como en las otras consolas: un cambio en el PNG va a su tile (del CHR o del PRG)
paletas/         paletas.png y vistas.txt (los 32 números de color de la PPU)
musica/          escenas en VGM (órdenes a la APU de la NES, $B4) y WAV
cobertura.txt    trozo a trozo de 8 KB
```

Sin tocar nada, la carpeta vuelve a dar la ROM idéntica (el Deconstructor lo comprueba antes de darla por buena, como siempre).

## El 6502 (`deco_6502.c`)

Desensamblador y ensamblador de las 151 instrucciones oficiales (las no oficiales van como datos). El tamaño va en las cifras,
para que salgan los mismos bytes: `lda $10` es página cero y `lda $0010` absoluto (hay juegos que usan el absoluto para la página
cero). Con una etiqueta es absoluto. `#<x` y `#>x` (y `db <x`, `db >x`, que entiende el ensamblador común de `deco.c`) son el
byte bajo y el alto. Los tiles de la NES (dos planos de 8 bytes) son el formato `nes` de `incpng` y de `vistas.txt`.

## Jugar y explorar

Como en las otras: 30 segundos con pulsaciones a ratos y luego por ramas con partidas guardadas (`nes_estado_guarda`), guardando
en el cuadro en que aparece código nuevo. Se apunta cada instrucción del PRG con su ventana ($8000, $A000, $C000 o $E000),
porque el mapeador cambia los bancos: cada trozo de 8 KB se escribe en la ventana en que más se ejecutó (o en la que suele ir en
su mapeador, o en la que se vio puesto). Un trozo que siempre estuvo en la misma ventana es fijo: los saltos a esa ventana desde
otro trozo llevan a él. Los `jsr`/`jmp` que al jugar fueron a otro banco se apuntan, y así también llevan etiqueta.

`nes.c` gana `nes_color` (la paleta de la 2C02) y un aviso de lo que se escribe en la APU (`deco_oye`, fuera de la partida
guardada y a cero tras `nes_carga`).

## Seguir el código sin ejecutarlo

Desde lo ejecutado (en orden), los vectores ($FFFA: NMI, arranque e IRQ) de cada trozo que va en $E000, y lo que va saliendo. Las
tablas de saltos de la NES:

| patrón | tabla |
|---|---|
| `lda alto,x / pha / lda bajo,x / pha / rts` (el truco de rts) | partida (`db >L_…-1` y `db <L_…-1`) o de palabras si van juntas (`dw L_…-1`) |
| `lda t,x / sta $10 / lda t+1,x / sta $11 / jmp ($0010)` | de palabras (`dw L_…`) o partida, según de dónde salió cada mitad |
| `jsr Despacha` / `dw ...`, si `Despacha` saca la vuelta de la pila (`pla`, `pla`) y acaba en `jmp (zp)` | la tabla detrás de cada `jsr` |

Una entrada vale si lleva a algo que se puede escribir como instrucción; la tabla se acaba en la primera que no vale, donde
empieza el código al que salta o a las 256. `jmp ($xxxx)` no es un salto a `$xxxx` (lo de dentro es la dirección).

## Los gráficos que no se vieron

Como en el 775 y el 776, entre lo que no es código, tabla, otra región ni se ejecutó, zonas con forma de tiles de la NES. Se
ajustó con el CHR de las ROM de prueba libres de nes-test-roms (que son tiles) frente a su PRG: casi ningún píxel solo, los de
color con otro igual encima o debajo, los de al lado muy parecidos (`he + ve` de 72 o más de 112), ni texto, ni números
seguidos, ni rayas verticales; casi vacío no cuenta; y la zona, con filas repetidas (lo comprimido no repite nada) y tan parecida
en vertical como en horizontal.

## Dónde se usa

En la ficha de un juego de NES, «Deconstruir» (la Juegoteca ya lo enseña: `dc_vale`); en la Terminal, `megadrive deconstruye
<juego>.nes`. En x86_64 en el proceso aislado `decosvc` (que ahora lleva también `nes.c` y `cpu6502.c`), en AArch64 en el núcleo.

## Pruebas

- `tests/test_deco_777.c` (en `make test`): el 6502 de ida y vuelta (151 × 40 al azar), el tamaño por las cifras, `#>x`, un salto
  que no llega; un cartucho NROM de 40 KB hecho con el propio ensamblador, con lo que los 30 segundos no ven: una rutina a la que
  solo se llega con SELECT (la encuentra la exploración), un estado al que no se llega en una tabla del truco de rts, un caso
  imposible en una tabla de `jmp ($0010)`, otro detrás de un despachador, la rutina del vector IRQ, 16 tiles en el programa que
  nunca se cargan (`parece_001010.png`) y un texto y un mapa de tiles que no salen. La carpeta da la misma ROM, un valor cambiado
  en el código llega a la ROM y un píxel cambiado en el fondo llega a su tile del CHR.
- `tests/prueba_consolas_577.py` (con `SOLO=nes`): deconstruir y reconstruir en QEMU, en el proceso de ring 3.
- A mano, con las ROM libres de nes-test-roms (nestest, nes15, Blade Buster, High Hopes, official_only con MMC1, las de MMC3...):
  todas salen idénticas a la primera (con etiquetas).

## Lo siguiente

Master System y Game Gear, Super Nintendo... una consola por parche.
