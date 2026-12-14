# Parche 781: el Deconstructor completo (8): Game Boy Advance

Marca: `SOMA_781_DECO_GBA`. Octavo de la serie «el Deconstructor completo»: la Game Boy Advance entra en el Deconstructor con todo lo
de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos, los gráficos que no se vieron
y `cobertura.txt`). Su procesador, el ARM7TDMI, tiene dos juegos de instrucciones a la vez (ARM y Thumb), y los dos se desmontan y se
vuelven a montar.

## Lo que sale

```
juego.txt        la cabecera: título interno, código del juego, fabricante, versión y el byte de comprobación ($BD: bien o no)
mapa.txt         consola: gba; cpu: arm7tdmi; "sumas: si" si el byte de comprobación cuadraba (entonces se rehace al montar)
codigo/rom_XX.asm     el programa, un archivo por trozo de 64 KB, con su dirección ($08000000...)
tiles/           rom_XXXXXXX.png (tiles de 4 bits: formato gba de incpng), parece_XXXXXXX.png, no_en_rom.png
sprites/ fondos/ vistas.txt   un cambio en el PNG va a su tile de la ROM
paletas/         paletas.png (las 512 entradas que se vieron) y rom_XXXXXXX.txt: las de 16 colores que están en la ROM
musica/          escenas en WAV
cobertura.txt    trozo a trozo
```

## El ARM7TDMI (`deco_arm.c`)

Desensamblador y ensamblador de todo lo que hace un ARMv4T, en sus dos modos. El texto dice todo lo que va en los bits, para que la
vuelta dé los mismos bytes:

| ARM | |
|---|---|
| `addeqs r0, r1, #$3F0` | el inmediato, si es la forma más corta de escribirlo; si no, `#$24, ror #16` (el giro que lleva) |
| `mov r0, r1, lsl #2` / `lsr #32` / `rrx` / `asr r3` | el segundo operando, con su desplazamiento |
| `ldreqb r0, [r1, #-$4]!`, `ldr r0, [r1], -r2, lsl #2`, `ldrbt`, `ldrh`, `ldrsb`, `ldrsh`, `swpb` | las cargas (`#-0` no es `#0`) |
| `ldmia r0!, {r1, r4, lr}^`, `stmdb sp!, {r4-r7, lr}` | las de varios registros |
| `b`, `bl`, `bx`, `swi $000005`, `mul`, `mla`, `umull`... , `mrs r0, cpsr`, `msr cpsr_fc, r0` | |

| Thumb | |
|---|---|
| `lsl r0, r1, #2`, `add r0, r1, #3`, `add r0, #$12`, `and r0, r1`, `add r8, r1`, `mov pc, r3`, `bx lr` | |
| `ldr r0, [pc, #$10]`, `ldrb r0, [r1, r2]`, `ldrsh`, `str r0, [r1, #$4]`, `ldr r0, [sp, #$8]` | |
| `add r0, sp, #$8`, `add sp, #-$10`, `push {r4, lr}`, `pop {r4, pc}`, `stmia r0!, {r1, r2}` | |
| `beq L08000124`, `b`, `bl` (las dos medias palabras juntas), `swi $05` | |

Lo que no es de un ARMv4T (los coprocesadores, lo indefinido, lo que lleva a uno bits que deberían ir a cero, como un `cmp` con
`Rd`) sale como datos. En deco.c, las directivas `arm` y `thumb` cambian de modo (cada archivo empieza en ARM) y `dd` escribe 4
bytes. Comprobado con medio millón de palabras al azar en cada modo y contra el desensamblador de binutils.

## Jugar y explorar

`gba.c` avisa de cada instrucción con su dirección y el CPSR (`deco_traza`, fuera de la partida guardada; `gba_carga` lo pone a
cero). Se juega sin pintar. 30 segundos con pulsaciones a ratos (Start, A, B, la cruceta) y luego por ramas, con L, R y Select.

## Seguir el código sin ejecutarlo

La ROM está siempre en `$08000000`: cada salto se sabe adónde va. Se marca primero lo ejecutado, con el modo en que se ejecutó, y se
sigue desde ahí en ese modo:

| patrón | qué se saca |
|---|---|
| `ldr rX, [pc, #n]` | la palabra que carga es un literal: va como `dd`; si es una dirección impar de la ROM que lleva a código Thumb, como `dd L…+1` y se sigue |
| `ldr rX, [pc, #n]` … `bx rX` (también `add rX, pc, #n`) | el destino, en el modo que dice su bit 0; con `mov lr, pc` delante es una llamada: se sigue detrás |
| Thumb: `ldr` de la dirección de una tabla … `mov pc, rX` | el `switch` de gcc: una tabla de direcciones de código Thumb |
| ARM: `ldrls pc, [pc, r0, lsl #2]` | el `switch` de gcc en ARM: la tabla va justo detrás |
| 4 o más palabras impares seguidas que llevan a código Thumb | una tabla de punteros a funciones |

## Los gráficos

Los tiles de 4 bits de la GBA (el píxel de la izquierda en los 4 bits bajos) son el formato nuevo `gba` de `incpng`. Se miran el
primer plano de casillas que se ve (modos 0 y 1) y los sprites normales de 16 colores (los afines y los de 256 colores se dejan).
Casi todos los juegos guardan los gráficos comprimidos (LZ77 de la BIOS): esos salen en `no_en_rom.png` para verlos, y siguen en el
código como datos.

## Pruebas

- `tests/test_deco_781.c` (en `make test`): el ARM7TDMI de ida y vuelta (200.000 palabras al azar en cada modo) y casos sueltos; un
  cartucho de verdad, hecho con gcc (`tests/gba_rom_781.py` lleva sus bytes; la fuente en `tests/asm/gba_781`): el arranque en ARM
  que salta a Thumb por un literal, el `switch` de gcc en Thumb y en ARM con un caso al que no se llega, una tabla de punteros a
  funciones, lo que solo hace el botón L (lo encuentra la exploración), 16 tiles que nunca se cargan y un texto. Da la misma ROM;
  un cambio en el código llega con el byte de la cabecera rehecho y un píxel del fondo llega a su tile.
- `tests/prueba_consolas_577.py` (con `SOLO=gba`): en QEMU, en el proceso de ring 3.
- A mano: las 13 ROM de prueba de jsmolka/gba-tests (ARM, Thumb, memoria, BIOS, partidas, PPU): todas idénticas a la primera.

## Lo siguiente

Las demás consolas, una por parche (Atari 2600, las de Z80 con el TMS9918, Neo Geo...).
