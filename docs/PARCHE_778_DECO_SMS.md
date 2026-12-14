# Parche 778: el Deconstructor completo (5): Master System y Game Gear

Marca: `SOMA_778_DECO_SMS`. Quinto de la serie «el Deconstructor completo»: la Master System y la Game Gear entran en el
Deconstructor con todo lo de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos,
los gráficos que no se vieron y `cobertura.txt`).

## Lo que sale

```
juego.txt        la cabecera TMR SEGA (dónde está, producto, versión, región y la suma: bien o no cuadra) y la ficha
mapa.txt         consola: sms o gg; "sumas: si" si la de la cabecera cuadraba (entonces se rehace al montar)
codigo/banco_XX.asm   el programa del Z80, un archivo por banco de 16 KB, con la dirección en que se ejecuta ($0000, $4000, $8000)
codigo/copiadora.asm  los 512 bytes que algunas copias llevan delante (si los hay)
tiles/           rom_XXXXXX.png (los tiles que se vieron, 16 grises), parece_XXXXXX.png, no_en_rom.png (formato sms de incpng)
sprites/ fondos/ vistas.txt   como en las otras: un cambio en el PNG va a su tile de la ROM
paletas/paletas.png   las que se vieron (32 colores; 12 bits en la Game Gear)
musica/          escenas en VGM (SN76489, y el estéreo de la Game Gear) y WAV
cobertura.txt    banco a banco
```

## El Z80 (`deco_z80.c`)

Desensamblador y ensamblador de las instrucciones documentadas, con una sola tabla de plantillas (como `deco_lr.c` para la Game
Boy): sin prefijo, CB, ED, DD/FD (`(ix+d)`, `ix`, `jp (ix)`, `ld h, (ix+d)`...) y DDCB/FDCB. Las no documentadas (`ixh`, `sll`, los
duplicados de ED) van como datos. Sintaxis de Zilog en minúsculas: `ld a, (hl)`, `ld (ix+$05), $12`, `ex af, af'`,
`out ($BE), a`, `in a, (c)`, `sub b`, `rst $38`. Ida y vuelta comprobada con todas ellas (operandos al azar).

## Jugar y explorar

`sms.c` avisa de cada instrucción (`deco_traza`) y de lo que va al sonido (`deco_oye`), y da `sms_rom_dir` (dónde está en la ROM lo
que el Z80 ve en una dirección, con el mapeador de Sega o el de Codemasters) y `sms_color`. Los avisos van detrás de la pantalla:
fuera de la partida guardada, y `sms_carga` los pone a cero. 30 segundos con pulsaciones a ratos (botones 1 y 2, cruceta; Start en
la Game Gear) y luego por ramas: la pausa de la Master System (NMI) se prueba explorando.

## Seguir el código sin ejecutarlo

Desde lo ejecutado, los vectores (`rst $00`-`$38`, la interrupción en `$0038`, la pausa en `$0066`) y lo que va saliendo. Tablas:

| patrón | tabla |
|---|---|
| `ld hl/de/bc, tabla` … `jp (hl)` (o `call` a una rutina que es `jp (hl)`, como `___sdcc_call_hl`) | de direcciones (`dw L00_…`) |
| lo mismo, si la tabla son instrucciones `jp nn` (el `switch` de sdcc) | se siguen como código |
| `call`/`rst` a un despachador (`pop hl` … `jp (hl)`) | la tabla detrás de la llamada |

Una entrada que solo llega por un espejo (en una ROM de 32 KB, `$A006` es `$2006`) se toma por datos: la tabla se acaba ahí.

Y, para la NES y la Master System, una etiqueta solo se pone si vale lo mismo que el número que sustituye (un salto que llega por
un banco fijo a un trozo que se escribe en otra dirección va con su número): antes, ese caso hacía que se tirara de todas las
etiquetas («los saltos van con números»).

## Los gráficos que no se vieron

Como en la NES (777), con tiles de 4 planos (32 bytes) y hasta 12 colores por tile.

## La suma de la cabecera

`deco_sms_sumas` la calcula como la BIOS (los bytes hasta el tamaño que dice la cabecera, sin sus 16 bytes). Si la ROM original la
traía bien, al montar se rehace: un cambio en el código no deja un cartucho que la BIOS rechace.

## Pruebas

- `tests/test_deco_778.c` (en `make test`): el Z80 de ida y vuelta (696 instrucciones documentadas × 12 al azar) y casos sueltos;
  un cartucho de 32 KB hecho con el propio ensamblador, con lo que los 30 segundos no ven: lo que hace la pausa (lo encuentra la
  exploración), un caso imposible en una tabla de `jp`, un estado al que no se llega en una tabla de punteros que se llama con
  `call` a un `jp (hl)`, otro detrás de un despachador en `rst $10`, la rutina de `rst $08`, 16 tiles que nunca se cargan
  (`parece_002000.png`) y un texto y un mapa de tiles que no salen. Da la misma ROM, un cambio en el código llega con la suma
  rehecha y un píxel cambiado en el fondo llega a su tile.
- `tests/prueba_consolas_577.py` (con `SOLO=sms`): en QEMU, en el proceso de ring 3.
- A mano: un juego de prueba en C con SMSlib (devkitSMS) y sdcc, con `switch` y una tabla de funciones: idéntica, con etiquetas,
  y las tres tablas encontradas.

## Lo siguiente

Super Nintendo (65816), luego las demás.
