# Parche 712 — Atari Lynx en Consolas

<!-- SOMA_712_LYNX -->

El **Atari Lynx** (1989), la primera portátil en color, en su proceso de ring 3 como las demás. Funciona **sin la ROM de arranque
de Atari**: los cartuchos del Lynx llevan su primer cargador cifrado con RSA, y la ROM de SOMA lo descifra con la clave pública
(la del Lynx: está en su ROM, es pública desde hace años y la usan otros emuladores, como Handy) y lo pone en 0x200, como la de verdad.

## Lo que se emula

- **`src/apps/w65c02.[ch]`**, el 65SC02: todas las instrucciones del 65C02 menos las de bits de Rockwell (que en este procesador
  no hacen nada), el modo decimal del CMOS (con N, V y Z del resultado y un ciclo más), JMP (abs) sin el fallo de página, y los
  ciclos con las páginas cruzadas y los saltos tomados. Pasa la prueba funcional del 6502 de Klaus Dormann.
- **`src/apps/lynx.c`**, el sistema y Mikey:
  - el mapa (Suzy, Mikey, la ROM y los vectores se tapan con MAPCTL);
  - los ocho temporizadores con su encadenado (0→2→4 y 1→3→5→7→sonido), que avanzan por eventos y no en cada instrucción;
  - las interrupciones, el dormir de la CPU (mientras Suzy pinta, o hasta la siguiente interrupción);
  - la imagen de 160 × 102 con 16 colores de 4096, leída de la RAM línea a línea en cada desbordamiento del temporizador 0, con el
    giro de 180 grados (para zurdos);
  - los cuatro canales de sonido de registro de desplazamiento de 12 bits con su realimentación, el integrador, el volumen y el
    panorama;
  - el cartucho: bloques elegidos por un registro de desplazamiento y un contador que avanza con cada lectura, en los dos bancos.
- **`src/apps/lynx_suzy.c`**, Suzy:
  - el motor de sprites: la lista de SCB, las ocho clases (fondo, borde, normal, sombra, xor...), los datos literales y empaquetados
    de 1 a 4 bits por punto con su tabla de colores, los cuatro cuadrantes con el recorte, el giro horizontal y vertical, el
    tamaño, el estirado y la inclinación, y el búfer y el depósito de colisiones;
  - la unidad de calcular: multiplicar de 16 × 16 (con signo y acumulando) y dividir de 32 / 16, con su aviso.
- **Las pantallas giradas:** el byte de giro de la cabecera `.lnx` gira la imagen y la cruceta a la vez.
- **Archivos:** `.lnx` (y `.lyx`, el volcado sin cabecera). Las partidas van a `/lynx`.
- **Mando:** S (o A) es B, el botón de dentro; D, A, el de fuera; Q y E, Option 1 y Option 2; Intro, Pause.

## La Juegoteca

Ficha de la consola (Atari, 1989) y 16 juegos (`src/apps/juegoteca/lynx.txt`): California Games, Blue Lightning, Chip's Challenge,
The Gates of Zendocon, Electrocop, Klax, Rampage, RoadBlasters, Todd's Adventures in Slime World, Xenophobe, Ninja Gaiden,
Shanghai, Zarlor Mercenary, S.T.U.N. Runner, Warbirds y Ms. Pac-Man.

## Pruebas

- **`test_lynx_712` (31):** instrucciones del 65SC02 (decimal, TSB, TRB, STZ, BRA, PHX/PLY, (zp), BIT inmediato); el descifrado
  (el cargador de cc65 sale bien); Suzy por separado (sprite literal, girado, empaquetado y ancho doble, colisiones y su depósito,
  multiplicar con signo y acumular, dividir por cero); y el cartucho de prueba (`tests/asm/lynx_712.s`, con el cargador cifrado
  de cc65): arranca con la ROM propia, multiplica y divide, cuenta 60 retrazados por segundo, pinta su fondo y su sprite, suena a
  440 Hz, lee el mando, guarda y carga partida, y se ve girado si la cabecera lo pide. Con `LYNX_PRUEBAS=` (el
  `6502_functional_test.bin` de Klaus Dormann, que no va en el repositorio) también la prueba funcional.
- **`test_mdapp_372` (158):** un `.lnx` se juega en la ventana y la tecla D llega como A.
- **Fuzzer** (`fuzz_consolas_571 lynx`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Lo que no está: el cable ComLynx (el puerto serie responde que está listo y vacío) y la EEPROM de algunos cartuchos modernos.
