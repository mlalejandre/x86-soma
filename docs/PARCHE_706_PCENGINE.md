# Parche 706 — PC Engine / TurboGrafx-16 en Consolas

<!-- SOMA_706_PCENGINE -->

La **PC Engine** de NEC y Hudson Soft (1987; **TurboGrafx-16** en América) con sus juegos en **HuCard**. Como las demás, va en su
proceso de ring 3 en x86_64 y en el núcleo en AArch64. No necesita BIOS.

## Lo que se emula

- **`src/apps/huc6280.[ch]`**, el procesador HuC6280: un 65C02 con lo suyo.
  - **MMU:** 8 registros MPR que ponen bancos de 8 KB en una memoria de 2 MB; TAM y TMA.
  - **La página cero en 2000 y la pila en 2100.**
  - **Lo propio:** SET (la siguiente operación de A va sobre la memoria de la página cero que señala X), ST0/ST1/ST2 (al vídeo sin
    mirar los MPR), SAX, SAY, SXY, CLA, CLX, CLY, BSR, CSL/CSH (1,79 o 7,16 MHz), TST, y las cinco transferencias de bloque (TII,
    TDD, TIN, TIA, TAI) con su coste de 17 + 6 ciclos por byte.
  - Del 65C02: BBR, BBS, RMB, SMB, TSB, TRB, STZ, BRA, PHX/PHY, (zp) y el modo decimal.
  - **Las tres interrupciones** (temporizador, vídeo y la externa) con su prioridad y su máscara.
  - Los ciclos se cuentan en unidades de 7,16 MHz: a velocidad baja, cada uno vale 4.
- **`src/apps/pce.[ch]`**, la consola:
  - **HuC6270 (VDC):**
    - 64 KB de VRAM, con el incremento de 1, 32, 64 o 128 y la lectura adelantada;
    - el fondo de casillas de 8×8 a 4 bits, con mapas de 32 a 128 × 32 o 64 y desplazamiento por línea (BXR y BYR, con la regla
      del «+1» al cambiar BYR a mitad de cuadro);
    - 64 sprites de 16 o 32 de ancho y 16, 32 o 64 de alto, volteados, delante o detrás del fondo, 16 por línea con el aviso de
      desbordamiento y la colisión con el sprite 0;
    - la interrupción de línea (RCR) y la de cuadro;
    - las dos DMA: VRAM a VRAM y la de la tabla de sprites, que llega en el retrazado (y se repite si se pide).
  - **HuC6260 (VCE):** 512 colores de 9 bits (GRB 3-3-3) y el reloj de los puntos: 256, 336 o 512 de ancho, que caben en el mismo
    ancho de la tele.
  - **El sonido del HuC6280:** 6 canales de onda de 32 muestras de 5 bits, el modo DDA para muestras, el ruido de los canales 5 y
    6, y el volumen en pasos de 1,5 dB (el del canal, su balance izquierda y derecha, y el general). Sale en estéreo.
  - **El temporizador** de 7 bits (cada 1024 ciclos) y el controlador de interrupciones (1402 y 1403).
  - **El mando** de dos botones, Select y Run, con el **multitap**: los juegos de hasta cinco leen al jugador 2 donde toca.
  - **La región:** el bit del puerto del mando dice si es una PC Engine o una TurboGrafx. Los volcados de América que tienen los
    bits de cada byte al revés se reconocen y se enderezan, y entonces es una TurboGrafx.
  - **HuCards:** de 8 KB a 1 MB, la de 3 Mbit con su reparto de bancos, y la de **Street Fighter II' Champion Edition** (2,5 MB)
    con su mapeador. La cabecera de copiadora de 512 bytes se quita.
  - Partidas guardadas.
- **Archivos:** `.pce`. Las partidas van a `/pce`.
- **Mando:** S (o A) es el botón II, el de la izquierda; D, el I; Intro, Run; Mayúsculas derecha, Select.

## La Juegoteca

Ficha de la consola (fabricante: «NEC / Hudson Soft», 1987) y 16 juegos de HuCard (`src/apps/juegoteca/pce.txt`): Bonk's
Adventure, Blazing Lazers, R-Type, Bomberman '93, Splatterhouse, Soldier Blade, Neutopia, Ninja Spirit, Devil's Crush, Street
Fighter II' Champion Edition, Dungeon Explorer, Military Madness, Parasol Stars, Galaga '88, The Legendary Axe y New Adventure
Island. Los nombres japoneses (PC Genjin, Gunhed, Nectaris...) también se reconocen.

La lista de consolas de la Juegoteca ya no cabe entera en una ventana normal: se desplaza con la rueda, y ahora también sola
hasta la consola elegida cuando cambia.

## Pruebas

- **`test_pce_706` (111):**
  - el procesador, con un programa en una memoria plana: el reinicio, SAX/SAY/SXY, CLA/CLX, TAM/TMA, la página cero y la pila,
    SET con ORA y ADC, el decimal, las cinco transferencias de bloque y su coste, ST0-ST2, BBS, BBR, RMB, SMB, TST, TSB, TRB, BSR,
    CSH/CSL y las interrupciones (prioridad y máscara);
  - el VDC: VRAM con incremento, lectura, colores, el fondo píxel a píxel, BXR, sprites (ancho, volteo, prioridad, colisión,
    desbordamiento) y las dos DMA;
  - el mando con el multitap, la región, el temporizador y la máscara;
  - el sonido: el la de 440 Hz, el balance, la DDA y el ruido;
  - las HuCards: el volcado al revés, la cabecera, el reparto de 3 Mbit, las pequeñas y el mapeador de Street Fighter II;
  - la HuCard de prueba (`tests/asm/pce_706.s`, ensamblada con ca65 de cc65), que pinta fondo y sprite, cuenta cuadros y vueltas
    del temporizador, lee el mando, suena y prueba TII, SET, TMA y el decimal; y las partidas guardadas.
- **`test_mdapp_372` (136):** una `.pce` se juega en la ventana, y S y la flecha abajo llegan como el botón II y abajo.
- **Fuzzer** (`fuzz_consolas_571 pce`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Además, sin incluirlo en el repositorio, un programa en C hecho con cc65 para PC Engine (su biblioteca de consola y de mando)
  arranca, escribe y lee el mando.
- Lo que no está: el CD-ROM² (y la Neo Geo CD, en su parche), la SuperGrafx y la memoria de partidas del Tennokoe.
