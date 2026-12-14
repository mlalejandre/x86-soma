# Parche 784: el Deconstructor completo (11): MSX

Marca: `SOMA_784_DECO_MSX`. Undécimo de la serie «el Deconstructor completo»: los cartuchos del MSX entran en el Deconstructor con
todo lo de los parches anteriores. El vídeo es el TMS9918A de la SG-1000 (parche 783): los patrones de un bit, los sprites, el fondo
y sus vistas editables salen igual. `deco_msx.c` sale de `deco_sg.c`; lo propio del MSX es la BIOS, los slots, los mapeadores de
los MegaROM, la cabecera `AB` y el sonido (un AY-3-8910, y el SCC de Konami en algunos).

## Lo que sale

```
juego.txt        tamaño, CRC, SHA-256, el mapeador (sin él, Konami, Konami con SCC, ASCII 8 KB, ASCII 16 KB), la cabecera AB
                 (INIT, STATEMENT, DEVICE, TEXT) y el modo de vídeo que se vio
mapa.txt         consola: msx; cpu: z80
codigo/banco_XX.asm   un archivo por banco, con la dirección en que se ejecuta
tiles/ sprites/ fondos/ vistas.txt   como en la SG-1000
musica/          escenas en VGM (lo que se mandó al AY-3-8910) y WAV (todo lo que sonó, también el SCC)
cobertura.txt    banco a banco
```

## La BIOS

Un MSX no arranca un cartucho sin su BIOS. El Deconstructor juega con C-BIOS, la BIOS libre que trae SOMA desde el parche 741
(`third_party/cbios`), aunque tengas otra en `roms/bios`: así la carpeta sale igual en cualquier SOMA. Cada sitio donde corre el
Deconstructor le dice de dónde sacarla con `deco_pide_bios` (deco.h): el proceso `decosvc` y la versión de AArch64, de las BIOS
incrustadas en SOMA (`emu_bios_libre`); las pruebas del anfitrión, del disco. Sin BIOS, el error nuevo `DECO_E_BIOS`.

Lo que se ejecuta de la BIOS y de la RAM no es del juego: solo cuentan las instrucciones del cartucho (`msx_rom_dir` dice si una
dirección es del cartucho, mirando el slot de su página en el PPI y el banco del mapeador). Las llamadas a la BIOS (por debajo de
`$4000`) se quedan en el código como números. Los patrones que se vieron y no están en la ROM (el logotipo y la letra de C-BIOS, o
los que el juego descomprime) salen en `tiles/no_en_rom.png`.

## Los bancos

- Sin mapeador (8 a 64 KB): la ROM en su sitio (`$4000`, `$8000` o desde `$0000`, como la coloca `msx_carga`), en trozos de 16 KB.
- Konami, Konami con SCC y ASCII 8 KB: bancos de 8 KB, cada uno en la ventana de `$4000-$BFFF` en que más se ejecutó (o donde se
  vio). El mapeador se adivina como en el emulador (`msx_adivina`).
- ASCII 16 KB: bancos de 16 KB.

Una llamada (o un salto) a otro banco que se ve en una ventana que comparten varios bancos se resuelve con lo que pasó al jugar: se
apunta adónde fue de verdad (`dmap`), y lleva su etiqueta (`call L03_A000`).

## Jugar y seguir el código

`msx.c` avisa de cada instrucción (`deco_traza`) y de lo que se manda al AY (`deco_oye`); los dos, fuera de la partida guardada. Se
juega con la palanca 1 y con lo mismo en el teclado (espacio y cursores; M para el segundo botón), porque muchos juegos solo miran el
teclado; el segundo botón, solo explorando. El código se sigue desde lo ejecutado, desde las entradas de la cabecera `AB` (INIT, y
STATEMENT, DEVICE y TEXT, que solo usaría el BASIC) y por las tablas de saltos y los despachadores, como en la Master System.

## Pruebas

- `tests/test_deco_784.c` (en `make test`): un MegaROM de Konami de 128 KB hecho con el ensamblador del Deconstructor: el banco 0
  fijo en `$4000` con la cabecera, los patrones en el banco 2 (en `$8000`) y una rutina en el banco 3 (en `$A000`), la interrupción
  por el gancho H.TIMI de la BIOS y el teclado leído a mano. Con lo que solo hace la tecla M (lo encuentra la exploración), un caso
  imposible en una tabla de `jp`, un estado al que no se llega, otro detrás de un despachador, la entrada STATEMENT, 32 patrones que
  nunca se cargan (banco 5) y un texto y un mapa que no deben salir. Da la misma ROM; un cambio en el código llega a la ROM; un píxel
  del fondo y otro del sprite llegan, cada uno, a un bit.
- `tests/prueba_consolas_577.py` (con `SOLO=msxcb`): en QEMU, en el proceso de ring 3, con C-BIOS.

## Lo siguiente

Las demás consolas, una por parche (la ColecoVision, que necesita la BIOS del jugador; Neo Geo...).
