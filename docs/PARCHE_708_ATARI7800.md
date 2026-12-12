# Parche 708 — Atari 7800 en Consolas

<!-- SOMA_708_ATARI7800 -->

El **Atari 7800 ProSystem** (1986), en su proceso de ring 3 como las demás consolas. Sin BIOS: el juego empieza en su vector de
arranque (la de verdad solo comprueba la firma del cartucho).

## Lo que se emula

- **El procesador:** el 6502 de la NES (`cpu6502.c`) con el modo decimal, a 1,79 MHz. Se para mientras MARIA lee la memoria (el
  DMA de cada línea, que se calcula por cabeceras y bytes leídos) y con WSYNC.
- **MARIA** (`src/apps/a78.[ch]`):
  - la lista de zonas (DLL): el alto de cada zona, la interrupción de lista (DLI, por NMI al acabar la zona) y el DMA con huecos de
    8 y 16 líneas;
  - las listas de objetos (DL), con cabeceras de 4 y de 5 bytes, la paleta y el ancho de cada objeto y su posición;
  - los seis modos: **160A**, **160B**, **320A**, **320B**, **320C** y **320D**;
  - el modo de caracteres (indirecto, de 1 o 2 bytes por carácter, sobre CHARBASE);
  - el modo canguro, el color del fondo, las 8 paletas de 3 colores, el borde y VBLANK en MSTAT.
- **La TIA**, solo para el sonido (sus dos canales, con el mismo código que el Atari 2600, que ahora lo comparte) y los botones: los
  dos del joystick del 7800 y el del 2600.
- **El RIOT:** los dos joysticks, los interruptores de la consola (Reset, Select y Pausa) y el temporizador.
- **Cartuchos:** con la cabecera de 128 bytes (`.a78`), que dice el tipo y si es PAL; hasta 48 KB tal cual, y **SuperGame** de 128
  a 512 KB, con la RAM de 16 KB en 4000 si la pide.
- NTSC (263 líneas) y PAL (313), y partidas guardadas.
- **Mando:** S (o A), el botón izquierdo; D, el derecho; Intro, Reset; Mayúsculas derecha, Select; W, Pausa de la consola.

## La Juegoteca

Ficha de la consola (fabricante Atari, 1986) y 16 juegos (`src/apps/juegoteca/a78.txt`): Pole Position II (el de la caja),
Asteroids, Centipede, Food Fight, Robotron: 2084, Ms. Pac-Man, Galaga, Joust, Dig Dug, Xevious, Desert Falcon, Karateka,
Ballblazer, Commando, Ninja Golf y Midnight Mutants. Las fechas y los estudios son los de la lista de juegos de la consola.

## Pruebas

- **`test_a78_708` (44):**
  - MARIA línea a línea: 160A (y su paleta), el offset de la zona, 320A, 320B, 160B con cabecera de 5 bytes y la paleta en el
    byte, el modo de caracteres, el DMA con huecos y el canguro;
  - el RIOT: los joysticks, los botones, Reset y Pausa, el temporizador, la página cero en 2040 y WSYNC;
  - un SuperGame de 128 KB con RAM y PAL por su cabecera;
  - el cartucho de prueba (`tests/asm/a78_708.s`, con ca65): la DLL de 32 zonas, el objeto en sus colores, una DLI y un cuadro por
    cuadro, el joystick y los botones, el tono y las partidas guardadas.
- **`test_mdapp_372` (144):** un `.a78` se juega en la ventana; S, las flechas e Intro llegan a su sitio.
- **Fuzzer** (`fuzz_consolas_571 a78`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Lo que no está: el chip POKEY de algunos cartuchos (Ballblazer, Commando: su música no suena), la BIOS y su firma, los cartuchos
  de 144 KB con el banco extra en 4000, y los juegos del 2600 dentro del 7800 (para esos está la consola Atari 2600).
