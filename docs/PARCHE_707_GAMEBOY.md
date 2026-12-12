# Parche 707 — Game Boy y Game Boy Color en Consolas

<!-- SOMA_707_GAMEBOY -->

La **Game Boy** (1989) y la **Game Boy Color** (1998) de Nintendo, con un solo emulador (`src/apps/gb.[ch]`) y dos consolas en la
lista: los `.gb` van a la Game Boy, en sus cuatro verdes, y los `.gbc` a la Color. Un `.gb` que solo funciona en la Color (su
cabecera lo dice) va a la Color. Como las demás, en su proceso de ring 3 en x86_64. No necesita BIOS: los registros empiezan como
los deja la ROM de arranque.

## Lo que se emula

- **El Sharp SM83:** todas las instrucciones, también las del prefijo CB, con sus ciclos. Cada acceso a la memoria gasta su ciclo
  de máquina en el momento en que se hace, así que el temporizador y la imagen ven las lecturas y escrituras a su tiempo. Tiene el
  fallo del HALT, EI con su retraso de una instrucción y STOP, que en la Color cambia a la doble velocidad.
- **La imagen:**
  - las 154 líneas de 456 ciclos, con los modos 2, 3, 0 y 1 del STAT, sus interrupciones y la de LY = LYC;
  - el fondo, la ventana (con su contador de líneas propio) y 40 sprites de 8×8 u 8×16, 10 por línea, con la prioridad de la Game
    Boy (la X más pequeña) o la de la Color (el orden de la tabla), volteados y detrás del fondo;
  - la DMA de los sprites.
- **La Color:**
  - los dos bancos de VRAM y los ocho de WRAM;
  - los atributos del fondo (paleta, banco, volteo, prioridad);
  - las 8 + 8 paletas de 15 bits con su autoincremento;
  - la HDMA, la general y la de cada línea;
  - la doble velocidad (KEY1 y STOP), con la imagen y el sonido a su ritmo de siempre.
- **El sonido:** dos canales cuadrados (el 1 con barrido), el de onda, el de ruido, la longitud, la envolvente y el barrido con la
  secuencia de 512 Hz que sale de DIV, NR50, NR51 y NR52, en estéreo y sin la continua.
- **El temporizador** (DIV y TIMA por flanco, también al poner DIV a 0), el **mando** (con su interrupción), el **puerto serie** sin
  cable (cada byte enviado vuelve como FF).
- **Cartuchos:** sin mapeador, **MBC1**, **MBC2** (con su RAM de 4 bits), **MBC3** (con el reloj, que avanza con el juego) y
  **MBC5**, hasta 8 MB, con su RAM; si el cartucho lleva pilas, la RAM se guarda como las partidas de los demás.
- Partidas guardadas.
- **Archivos:** `.gb` y `.gbc` (y `.cgb`). Las partidas van a `/gb` y `/gbc`.
- **Mando:** como el de la NES: S (o A) es el B, D es el A, Intro es Start y Mayúsculas derecha, Select.

## La Juegoteca

Dos fichas, una para cada consola, y sus juegos (`src/apps/juegoteca/gb.txt` y `gbc.txt`):

- **Game Boy (16):** Tetris, Super Mario Land, Super Mario Land 2, Wario Land, Link's Awakening, Pokémon Red (y Blue), Kirby's
  Dream Land, Metroid II, Dr. Mario, Castlevania: The Adventure, Gargoyle's Quest, The Final Fantasy Legend, Mega Man: Dr. Wily's
  Revenge, Donkey Kong Land, Contra: Operation C y Final Fantasy Adventure.
- **Game Boy Color (13):** Pokémon Gold (y Silver), Pokémon Crystal, Link's Awakening DX, Oracle of Seasons (y Ages), Wario Land 3,
  Super Mario Bros. Deluxe, Metal Gear Solid, Shantae, Mario Golf, Mario Tennis, Tetris DX, Kirby Tilt 'n' Tumble y Pokémon
  Trading Card Game.

## Pruebas

- **`test_gb_707` (103):**
  - el procesador: DAA, ADD SP, LD (HL+), POP AF, SWAP, BIT, el fallo del HALT y el retraso de EI;
  - los mapeadores: los bancos 0x20 del MBC1 y su modo 1, la RAM apagada, el MBC2, el reloj del MBC3 (de 59 a 0 segundos y el
    minuto), los 9 bits del MBC5 y sus 16 bancos de RAM;
  - el temporizador, DIV, las líneas de 456 ciclos, el retrazado, LY = LYC, el mando, la DMA y el puerto serie;
  - la imagen: el fondo, SCX, la ventana, los 10 sprites por línea, detrás del fondo, 8×16; en la Color, las paletas, los
    atributos y los bancos de VRAM y WRAM, las dos HDMA y la doble velocidad;
  - el sonido: el la de 440 Hz, NR51, la longitud y el ruido;
  - el cartucho de prueba (`tests/asm/gb_707.s`, con sdasgb) en los dos modos: el fondo, el sprite, las interrupciones, el
    temporizador, el mando, el tono y las partidas guardadas.
  - Con `GB_PRUEBAS=` (la carpeta de gb-test-roms de Blargg, que no va en el repositorio): **cpu_instrs** (las 11), **mem_timing** y
    **halt_bug** pasan.
- **`test_mdapp_372` (141):** el mismo cartucho como `.gb` en verde y como `.gbc` en color, con el mando.
- **Fuzzer** (`fuzz_consolas_571 gb`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Además, sin incluirlo en el repositorio, las pruebas de sonido de Blargg: pasan la 1 a la 6 de dmg_sound.
- Lo que no está: el Super Game Boy y sus marcos, el cable entre dos consolas, los infrarrojos, el sensor de movimiento de Kirby
  Tilt 'n' Tumble, la cámara y la impresora; instr_timing de Blargg aún falla en el temporizador.
