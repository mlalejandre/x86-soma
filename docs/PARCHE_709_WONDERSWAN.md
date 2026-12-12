# Parche 709 — WonderSwan y WonderSwan Color en Consolas

<!-- SOMA_709_WONDERSWAN -->

La **WonderSwan** (1999) y la **WonderSwan Color** (2000) de Bandai, con un emulador para las dos y una consola para cada una en
la lista (los `.ws` en grises, los `.wsc` en color). En su proceso de ring 3 como las demás. No hace falta la ROM de arranque: el
juego empieza en FFFF:0000 como lo deja ella.

## Lo que se emula

- **`src/apps/v30mz.[ch]`**, el NEC V30MZ, compatible con el 80186: todo el juego de instrucciones del 8086 (aritmética con sus
  banderas, BCD, multiplicaciones y divisiones con su interrupción, cadenas con REP, REPE y REPNE, saltos cerca y lejos, INT,
  IRET, IN y OUT) y lo del 186 (PUSHA, POPA, BOUND, PUSH inmediato, IMUL de tres operandos, desplazamientos por inmediato,
  ENTER, LEAVE, INS y OUTS); los prefijos de segmento, HLT y la interrupción externa con su vector. Una cadena muy larga se parte
  para que entren las interrupciones.
- **`src/apps/ws.[ch]`**, la consola:
  - la memoria: 16 KB de RAM (64 KB en la Color), la SRAM del cartucho con su banco, los dos bancos de 64 KB y el lineal;
  - la imagen de 224 × 144: dos planos de casillas de 8×8 con su desplazamiento, el plano 2 con su ventana (por dentro o por fuera),
    128 sprites con su ventana, su prioridad y sus volteos, 32 por línea; los 8 grises con sus 16 paletas (las 4-7 y 12-15, con el 0
    transparente); en la Color, las 16 + 16 paletas de 16 colores de 12 bits, las casillas de 2 o 4 bits (planas o empaquetadas),
    el segundo banco de casillas y la DMA;
  - las 159 líneas de 256 ciclos (75,47 cuadros por segundo: en cada llamada a 60 Hz se emulan 51.200 ciclos, el tiempo real), las
    interrupciones de línea, del retrazado, de tecla y de los dos temporizadores (por líneas y por cuadros), con su vector;
  - el sonido: 4 canales de onda de 32 muestras, la voz del canal 2, el barrido del 3 y el ruido del 4, en estéreo;
  - las dos cruces (X e Y), A, B y Start;
  - la EEPROM del cartucho (de 1, 8 y 16 Kbit) y la interna;
  - los juegos en vertical (la cabecera lo dice): la imagen se gira y las flechas pasan a la cruz Y.
- **Partidas:** la SRAM o la EEPROM del cartucho se guardan como las de las demás consolas, y las partidas guardadas (F5 / F8).
- **Mando:** las flechas son la cruz X; Q, W, E y Mayúsculas derecha, la Y; S (o A) es B, D es A e Intro, Start.

## La Juegoteca

Dos fichas y sus juegos (`src/apps/juegoteca/ws.txt` y `wsc.txt`):

- **WonderSwan (9):** Gunpey, Klonoa: Moonlight Museum, Digimon Adventure: Anode Tamer, Makaimura, Beatmania, Chocobo no Fushigi
  na Dungeon, Final Lap 2000, Densha de Go! y Rhyme Rider Kerorican.
- **WonderSwan Color (9):** Final Fantasy, Final Fantasy II, Final Fantasy IV, Romancing SaGa, Wild Card, Riviera: The Promised
  Land, Gunpey EX, Mr. Driller y Judgement Silversword.

## Pruebas

- **`test_ws_709` (79):**
  - el V30MZ con un programa en ensamblador (`tests/asm/ws_cpu_709.asm`, con nasm): las banderas de ADD e INC, MUL, DIV, IMUL de
    tres operandos, AAM, DAA, REP MOVSB, REPNE SCASB, PUSHA, ENTER, LEAVE, SHL, SAR, RCL, INT, CALL, XLAT y LOOP; y la división por
    cero;
  - la memoria y sus bancos, la SRAM, los 16 KB de la WonderSwan y los 64 de la Color, la cabecera (Color, vertical, EEPROM), la
    EEPROM y el mando;
  - la imagen píxel a píxel: el plano 1, SCR1_X, el 0 transparente, la ventana del plano 2 por dentro y por fuera, un sprite; en la
    Color, 4 bits planos y empaquetados con su paleta; el giro de los verticales;
  - las interrupciones, los temporizadores, los 75 cuadros por segundo y el ruido;
  - el cartucho de prueba (`tests/asm/ws_709.asm`) en los dos modos: el plano, el sprite, los retrazados, el temporizador de línea,
    el la de 440 Hz, las cruces y las partidas guardadas.
- **`test_mdapp_372` (149):** el mismo cartucho como `.ws` y como `.wsc`, con el mando.
- **Fuzzer** (`fuzz_consolas_571 ws`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Lo que no está: el reloj de algunos cartuchos, el puerto serie entre dos consolas, la DMA de las voces y la ROM de arranque.
