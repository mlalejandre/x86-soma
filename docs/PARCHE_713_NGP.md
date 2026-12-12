# Parche 713 — Neo Geo Pocket y Neo Geo Pocket Color en Consolas

<!-- SOMA_713_NGP -->

Las dos portátiles de SNK (1998 y 1999), cada juego en su proceso de ring 3 como los demás. Funcionan **sin la BIOS de SNK**:
SOMA trae una propia, con la tabla de llamadas en las direcciones de la de verdad, y las llamadas se atienden en el emulador.

## Lo que se emula

- **`src/apps/tlcs900.[ch]`**, el Toshiba TLCS-900/H:
  - los cuatro bancos de registros, los modos de direccionamiento con su segundo byte, y las instrucciones de byte, palabra y
    palabra larga con sus límites (lo que no existe en un tamaño no hace nada);
  - las de bits, las de bloque (LDIR, CPIR...), MUL y DIV con y sin signo, MULA, MINC y MDEC, DAA, los saltos y SWI;
  - las interrupciones con su nivel y la micro-DMA, que las convierte en copias de uno, dos o cuatro bytes.
  - Durante el desarrollo se comparó instrucción a instrucción con un intérprete de referencia, con millones de instrucciones al
    azar. Solo quedan diferencias en instrucciones que no existen y en tres fallos conocidos de la referencia. La referencia no
    está en el repositorio.
- **`src/apps/ngp.c`**, el sistema:
  - el K2GE: dos planos de casillas y 64 sprites encadenados, la ventana, el negativo, y la paleta de 8 grises (Pocket) o de
    4096 colores (Color);
  - los temporizadores encadenados y la línea de 515 ciclos con su interrupción;
  - el Z80 de sonido con su memoria compartida, el T6W28 en estéreo (tono, ruido y los dos DAC) y el reloj;
  - la Flash del cartucho (escribir y borrar bloques), que es donde los juegos guardan.
- **La BIOS propia**, con:
  - la tabla de 0xFE00;
  - el reloj, las interrupciones, el modo de color y la Flash;
  - la letra del sistema, sacada de `font_classic` de SOMA.
- **Lo que no hay:**
  - el cable de unir dos consolas;
  - la pantalla de arranque con el logo de SNK.
- **Archivos:**
  - `.ngp` (Pocket) y `.ngc` o `.npc` (Color);
  - se reconocen por la cabecera de SNK;
  - las partidas van a `/ngp` y `/ngpc`.
- **Mando:** S (o A) es A; D, B; Intro, Option.

## La Juegoteca

- **Neo Geo Pocket** (SNK, 1998): ficha y 5 juegos en `src/apps/juegoteca/ngp.txt`.
- **Neo Geo Pocket Color** (1999): ficha y 16 juegos en `ngpc.txt`, entre ellos Sonic Pocket Adventure, SNK vs. Capcom (lucha y
  cartas), Metal Slug 1st y 2nd Mission, The Last Blade, Biomotor Unitron, Faselei!, Puzzle Bobble Mini y Pac-Man.

## Pruebas

- **`test_ngp_713` (37):**
  - instrucciones del TLCS-900/H: ADD, SUB, LD, MUL y DIV, direccionamientos, LDIR, LDF y los bancos, DAA, BS1F, MIRR, MINC,
    DJNZ, CALL y RET, la interrupción y RETI;
  - el cartucho de prueba propio, generado con `tests/ngp_rom_713.py`: el retrazado a 60 Hz, el reloj y la letra de la BIOS, el
    plano, el fondo y el sprite, el Z80 con su tono de 440 Hz y el mando;
  - el estado, la partida (el final del cartucho) y un estado roto que no se carga.
- **`fuzz_consolas_571 ngp`:** cartuchos al azar sin fallos.
- **`test_mdapp_372`:** el cartucho, por la ventana de Consolas.
- **`prueba_consolas_577`:** el cartucho en QEMU.
