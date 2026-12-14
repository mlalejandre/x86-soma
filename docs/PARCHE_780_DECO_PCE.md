# Parche 780: el Deconstructor completo (7): PC Engine

Marca: `SOMA_780_DECO_PCE`. Séptimo de la serie «el Deconstructor completo»: la PC Engine (y la TurboGrafx-16) entra en el
Deconstructor con todo lo de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos, los
gráficos que no se vieron y `cobertura.txt`). Los sprites, que en esta consola son de 16x16, también se editan.

## Lo que sale

```
juego.txt        tamaño y bancos, la cabecera de copiadora si la hay, si es un volcado de la TurboGrafx (los bits al revés) y
                 si lleva el mapeador de Street Fighter II
mapa.txt         consola: pce; cpu: huc6280; "bits: al reves" en los volcados de la TurboGrafx
codigo/banco_XX.asm   el programa del HuC6280, un archivo por banco de 8 KB, con la dirección en que se ejecuta ($E000 el 0)
tiles/           rom_XXXXXX.png (tiles de 8x8 del fondo: formato snes de incpng, que es el mismo), spr_XXXXXX.png
                 (patrones de 16x16: formato pcespr), parece_XXXXXX.png, no_en_rom.png y no_en_rom_spr.png
sprites/ fondos/ vistas.txt   un cambio en el PNG va a su tile (o a su patrón de 16x16) de la ROM
paletas/         paletas.png (las 512 entradas del VCE que se vieron) y rom_XXXXXX.txt: las que están tal cual en la ROM
musica/          escenas en VGM (el sonido del HuC6280, orden $B9) y WAV
cobertura.txt    banco a banco
```

## El HuC6280 (`deco_huc.c`)

Una tabla de los 234 códigos que existen: el 65C02 (con `bra`, `stz`, `phx`, `(zp)`, `jmp (tabla,x)`...), los de Rockwell
(`rmb0`-`rmb7`, `smb0`-`smb7`, `bbr0 $20, L00_E012`, `bbs7`) y los de Hudson: `tam #$04`/`tma #$02` (la MMU), `st0`/`st1`/`st2`
(el video), las transferencias de bloque (`tii $E000, $2200, $0010`: origen, destino, cuántos; y `tdd`, `tin`, `tia`, `tai`),
`tst #$12, $34`, `sax`/`say`/`sxy`, `cla`/`clx`/`cly`, `bsr`, `csl`/`csh` y `set`. Como en el 6502, el tamaño va en las cifras:
`lda $12` es de la página cero (que en la PC Engine está en `$2012`) y `lda $2012` absoluto. Ida y vuelta comprobada con todos.

## Jugar y explorar

`pce.c` avisa de cada instrucción (`deco_traza`) y de lo que va al sonido (`deco_oye`, con el tiempo en ciclos), y da
`pce_rom_dir`: dónde está en la tarjeta lo que el HuC6280 ve en una dirección, por la MMU (con las tarjetas de 3 Mbit y el
mapeador de Street Fighter II). Los avisos van detrás de `rom`: fuera de la partida guardada; `pce_carga` los pone a cero. 30
segundos con pulsaciones a ratos (Run, I, II, la cruceta) y luego por ramas, con Select también.

## Dónde va cada banco

Como en la NES: cada banco de 8 KB se escribe en la ventana en que más se ejecutó (el 0, en `$E000`); los saltos a otra ventana se
resuelven por la que siempre tuvo el mismo banco o, para `jsr`/`jmp`, por adónde fueron al jugar. Las etiquetas: `L03_E012`
(banco 3, dirección `$E012`), solo donde valen lo mismo que el número.

## Seguir el código sin ejecutarlo

Desde lo ejecutado (marcado antes que nada), los vectores del final del banco 0 (`$FFF6` IRQ2, `$FFF8` el video, `$FFFA` el
temporizador, `$FFFC` NMI, `$FFFE` el arranque) y lo que va saliendo. Tablas:

| patrón | tabla |
|---|---|
| `jmp (tabla,x)` | de direcciones (`dw L00_…`) |
| `lda tabla,x` / `sta puntero` / `lda tabla+1,x` / `sta puntero+1` … `jmp (puntero)` | de direcciones, o partida (`db <L`, `db >L`) |
| `lda alto,x` / `pha` / `lda bajo,x` / `pha` / `rts` | el truco de rts: `dw L-1`, o partida `db <L-1` / `db >L-1` |

## Los gráficos

Los tiles del fondo de la PC Engine son como los de 4 bits de la Super Nintendo (los planos 0 y 1 por filas, luego el 2 y el 3),
así que van con el formato `snes` de `incpng`. Los patrones de los sprites son de 16x16 (cuatro planos de 16 palabras): formato
nuevo `pcespr`, con su lado de 16 en `deco.c` (`teja_lado`: `hoja_hace`, `incpng` y las vistas trabajan con tiles de 8 o de 16).
Las paletas del VCE (9 bits: `$0GRB`) que están en la ROM salen en texto. Un color de sprite igual al rosa de la transparencia
hace que ese sprite no se pueda editar (se ve, pero sus cambios no se sabrían devolver).

Los nombres de los archivos son cortos a propósito: un SOMA sin disco guarda las carpetas en `/tmp/deconstruidos`, donde la ruta
entera no puede pasar de 47 letras (por eso, también en la Super Nintendo, `no_en_rom_2bpp.png` pasa a ser `no_en_rom2.png`).

## Los volcados de la TurboGrafx

Muchas copias de juegos americanos tienen los bits de cada byte al revés (la consola los leía así). La PC Engine de SOMA ya los
reconocía al jugar; el Deconstructor los desmonta derechos (el código se lee) y `mapa.txt` lo apunta: al montar, `deco_pce_al_reves`
los vuelve a dejar como estaban, y sale la ROM idéntica a la original.

## Pruebas

- `tests/test_deco_780.c` (en `make test`): el HuC6280 de ida y vuelta (234 × 24 al azar) y casos sueltos; una tarjeta de 16 KB
  hecha con el propio ensamblador (VDC, VCE, `tia`, un sprite de 16x16), con lo que los 30 segundos no ven: lo que hace Select (lo
  encuentra la exploración), un caso imposible en una tabla de `jmp (tabla,x)`, otro en una tabla partida del truco de rts, otro
  en una de punteros, la rutina del temporizador que nadie llama, 16 tiles que nunca se cargan (`parece_002000.png`) y un texto y
  un mapa de tiles que no salen. Da la misma ROM; un cambio en el código llega a la ROM; un píxel del fondo llega a su tile y uno
  del sprite a su patrón de 16x16; y la misma tarjeta con los bits al revés se desmonta derecha y se monta como estaba.
- `tests/prueba_consolas_577.py` (con `SOLO=pce`): en QEMU, en el proceso de ring 3.
- A mano: la HuCard de prueba del 706 (`tests/pce_rom_706.py`): idéntica, con etiquetas y sus vectores.

No había HuCards libres compiladas a mano para probar más: el compilador libre de la PC Engine (HuC) no se ha podido construir en
la máquina de trabajo, porque la comprobación de seguridad no dejó compilar código descargado.

## Lo siguiente

Las demás consolas, una por parche (Atari 2600, Game Boy Advance, las de Z80 con el TMS9918...).
