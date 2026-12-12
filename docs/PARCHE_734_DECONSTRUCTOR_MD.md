# Parche 734 — El Deconstructor de Mega Drive, y `.bin`, `.md` y `.gen` en el emulador

Marcador: `SOMA_734_DECONSTRUCTOR_MD`

## Qué cambia

- **El Deconstructor ya desmonta juegos de Mega Drive.** Hasta ahora solo hacía Game Boy y Game Boy Color (parche 731). En la
  ficha de un juego tuyo de Mega Drive, el botón **Deconstruir** deja su carpeta en `/usuario/deconstruidos/<juego>`, y
  **Reconstruir la ROM** la vuelve a montar como `reconstruida.md`:
  - idéntica, byte a byte, si no se toca nada (se comprueba antes de guardar la carpeta);
  - con tus cambios si tocas un `.asm`, un PNG de tiles, un sprite, un fondo o una paleta. La suma de la cabecera (en `$18E`) se
    rehace sola.
- **El emulador de Mega Drive abre `.bin`, `.md` y `.gen`** aunque la cabecera no diga «SEGA MEGA DRIVE» al principio. Antes, un
  homebrew sin cabecera completa, o con «SEGA» en otra posición, se rechazaba. Ahora vale:
  - «SEGA» en cualquier sitio entre `$100` y `$10F`, en mayúsculas o minúsculas;
  - y, sin cabecera, una ROM con los vectores del 68000 sensatos: la pila en la RAM (`$FFxxxx`, o 0), y el arranque en una
    dirección par, a partir de `$200` y dentro de la ROM.
  - En Archivos, un `.gen` abre siempre la Mega Drive (como ya hacía `.md`).

Todo el trabajo del Deconstructor va en el proceso `decosvc`, en ring 3, igual que con la Game Boy.

## Cómo se usa

Igual que con la Game Boy:

| Dónde | Qué |
|---|---|
| Ficha del juego | **Deconstruir**, y luego **Reconstruir la ROM**, **Jugar la reconstruida**, **Abrir la carpeta**, **Deconstruir otra vez**. |
| Terminal | `megadrive deconstruye <juego>` (un juego tuyo, o la ruta a un `.md`, `.bin` o `.gen`), `megadrive reconstruye [juego]`, `megadrive deconstructor`. |

Una ROM intercalada (`.smd`, con su cabecera de 512 bytes) se dice: «Esta ROM está entrelazada (.smd): conviértela antes a .md o
.bin». El emulador sí la juega, pero el Deconstructor necesita los bytes tal como los ve el 68000 para que la ida y vuelta sea
exacta.

## La carpeta

```
/usuario/deconstruidos/<juego>/
  LEEME.txt                 cómo se edita cada cosa
  juego.txt                 título, consola, tamaño, CRC32, SHA-256, la cabecera de Sega, cifras y la ficha de la Juegoteca
  mapa.txt                  lo que lee el Deconstructor para montar la ROM (no se toca)
  vista_previa.png
  codigo/rom_00.asm ...     el código del 68000, un archivo por cada 64 KB de la ROM
  tiles/rom_XXXXXX.png      cada región de gráficos de la ROM (tiles de 8x8 y 16 colores) en 16 grises, editables
  tiles/no_en_rom.png       los tiles que se vieron pero no están tal cual en la ROM (comprimidos o generados)
  sprites/, fondos/         como se vieron, con sus colores, editables; vistas.txt dice de qué tile sale cada trozo
  paletas/paletas.png       las paletas que se vieron
  paletas/pal_XXXXXX.txt    las de la ROM, editables (16 colores $0BGR)
  musica/escena_NN.vgm/.wav la música, partida en escenas por los silencios
```

## Cómo funciona

**Jugar para verlo todo.** El núcleo de Mega Drive de SOMA (`md_core.c`) juega 30 segundos (1.800 cuadros) con pulsaciones de
mando a ratos. El núcleo gana dos ganchos, que solo usa el Deconstructor:

- `deco_traza(ctx, pc)`: cada instrucción del 68000 que se ejecuta, para saber qué bytes de la ROM son código;
- `deco_oye(ctx, chip, puerto, v, mclk)`: cada escritura al YM2612 y al SN76489, con su instante, para el VGM.

Cada 6 cuadros se mira la VRAM (los tiles de 4 bits), la CRAM (las 4 paletas), la tabla de sprites y el plano A.

**Los gráficos.** Cada tile visto (32 bytes) se busca en la ROM. Las tiradas de tiles seguidos son regiones de gráficos, y van
como `incpng "tiles/rom_XXXXXX.png" 4bpp`. Un sprite o un trozo del fondo solo se apunta en `vistas.txt` si su dibujo vuelve
a dar el tile exacto con su paleta (si dos colores de la paleta son iguales, no se puede saber qué índice era, y ese trozo no se
edita desde el sprite).

**El código.** Nuevo `deco_68k.c`: desensamblador y ensamblador del Motorola 68000 con ida y vuelta exacta.

- Los tamaños van siempre escritos (`move.w`, `bra.s`/`bra.w`, `($1234).w`, `($00FF0000).l`), porque el 68000 tiene varias
  codificaciones para lo mismo.
- Las formas rápidas son otra palabra: `addq`/`addi`/`add #`, `moveq`/`move`, `movea`, `adda`, `cmpm`...
- Lo relativo al PC se escribe con su destino: `L_000200(pc)`.
- Las direcciones dan la vuelta en 24 bits, como en la consola.

Cada instrucción se comprueba antes de escribirla (los bytes, al texto, y el texto, otra vez a los bytes). Si no sale igual, va
como `dc.b`. Las etiquetas `L_XXXXXX` son los destinos de los saltos. Si con etiquetas la ROM no saliera igual, se reintenta con
números y, al final, todo como datos. Las directivas `dc.b`, `dc.w` y `dc.l` se suman a `db`, `dw` y `dl`.

**El sonido.** VGM 1.61 con el YM2612 (reloj 7.670.453 Hz) y el SN76489 de Sega (3.579.545 Hz), y el WAV de lo que sonó. Las
muestras del DAC van como escrituras al registro `$2A`.

## Arreglos de paso

- `deco_lr.c`: el evaluador de expresiones desbordaba con números de 32 bits (`$FFFF0000`). Ahora la cuenta es sin signo.
- `prueba_consolas_577.py`: `SOLO=md,gb` para probar solo unas consolas.

## Pruebas

- `tests/test_deco_734.c` (en `make test`):
  - el 68000 de ida y vuelta: las 65.536 palabras de instrucción, con extensiones al azar (unas 78.000 instrucciones, todas
    vuelven; las palabras que no son instrucción se dicen);
  - un cartucho de prueba montado con el propio ensamblador, con paleta, tiles, plano A, un sprite y un tono del PSG. Se
    deconstruye y la carpeta vuelve a dar la misma ROM;
  - un cambio en el código llega a ese byte y rehace la suma;
  - un error dice su archivo y su línea;
  - un píxel cambiado en un PNG de tiles cambia ese byte y nada más;
  - una ROM con la suma mal se deja como estaba;
  - una `.smd` se dice.
- `tests/test_mdapp_372.c`:
  - la cabecera con «SEGA» en otro sitio y las ROM sin cabecera (vectores sensatos sí, impares o fuera de la ROM no);
  - `.bin`, `.md` y `.gen` abren la Mega Drive;
  - la ROM de prueba, deconstruida desde la Juegoteca y reconstruida idéntica, y con una instrucción cambiada.
- `tests/prueba_consolas_577.py`, Mega Drive: en QEMU, deconstruida en el proceso `decosvc` (ring 3) y reconstruida idéntica.
