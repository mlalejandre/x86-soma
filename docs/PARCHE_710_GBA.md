# Parche 710 — Game Boy Advance en Consolas

<!-- SOMA_710_GBA -->

La **Game Boy Advance** (2001) de Nintendo, en su proceso de ring 3 como las demás. Funciona **sin la BIOS de Nintendo**: SOMA
trae una suya, escrita para el proyecto; si el usuario pone la de verdad (`gba_bios.bin`) en `roms/bios`, se usa esa.

## Lo que se emula

- **`src/apps/arm7.[ch]`**, el ARM7TDMI: las instrucciones ARM (proceso de datos con el desplazador entero, MRS y MSR, MUL, MLA y
  las largas, SWP, las cargas y almacenamientos de palabra, byte y media palabra con signo, LDM y STM con los registros de usuario,
  B, BL, BX, SWI) y los 19 formatos Thumb; los siete modos con sus registros propios; la IRQ; las lecturas desalineadas que giran.
- **`src/apps/gba.c`**: la memoria (BIOS, EWRAM, IWRAM, E/S, paleta, VRAM, OAM, ROM y la memoria del cartucho) con lo que cuesta
  cada zona y la precarga; las cuatro DMA (inmediata, en el retrazado, en el horizontal y la del sonido, con sus modos de
  dirección y la repetición); los cuatro temporizadores con el encadenado; las interrupciones (IME, IE, IF, HALT); las teclas.
- **`src/apps/gba_ppu.c`**, la imagen línea a línea: los modos 0 a 5 (los planos de casillas de 4 y 8 bits, los afines con su
  giro y su zoom, y los tres de mapa de bits con sus dos marcos), 128 sprites normales y afines con el tamaño doble y el mapeado de
  1 o 2 dimensiones, las ventanas 0 y 1, la de sprites y la de fuera, la mezcla alfa, el aclarado y el oscurecido, los sprites
  semitransparentes y el mosaico de los planos.
- **El sonido:** los cuatro canales de la Game Boy, que ahora están en **`src/apps/dmg_son.[ch]`** y comparten la Game Boy y la
  Advance (con los dos bancos de onda de esta), y los dos canales de muestras (Direct Sound) con sus colas de 32 bytes que llena la
  DMA al ritmo de los temporizadores.
- **Las partidas del cartucho**, adivinadas por la cadena que deja la biblioteca de Nintendo en la ROM: SRAM de 32 KB, Flash de 64
  y 128 KB (con sus órdenes, el identificador, los bancos y el borrado) y EEPROM de 512 bytes y 8 KB (bit a bit por la DMA; el
  tamaño, por el largo de la primera orden).
- **`src/apps/gba_bios.c`**, la BIOS propia: los vectores y dos rutinas en código ARM (la interrupción, que llama a la del juego, y
  la espera de interrupciones, que se para con HALT hasta que el juego marca la suya), puestas donde están en la de verdad para que
  lo que se lee de ella sea lo mismo; y en C, sin pasar por el procesador, el resto de llamadas: reinicios, división, raíz,
  arcotangentes, copias y rellenos, giros y zooms de planos y de sprites, desempaquetado de bits y la descompresión LZ77, Huffman y
  RLE, y los desfiltros. La fuente del código ARM está en `tests/asm/gba_bios_710.s`.
- El bufer del proceso de las consolas pasa de 512 KB a 1 MiB (el estado de la Advance no cabía) y el ABI, a la versión 5.
- **Archivos:** `.gba` (y `.agb`). Las partidas van a `/gba`.
- **Mando:** S (o A) es B; D, A; Q y E, L y R; Intro, Start; Mayúsculas derecha, Select.

## La Juegoteca

Ficha de la consola (Nintendo, 2001) y 16 juegos (`src/apps/juegoteca/gba.txt`): Super Mario Advance, Mario Kart: Super Circuit,
The Minish Cap, Metroid Fusion, Metroid: Zero Mission, Pokémon Ruby (y Sapphire), Emerald, FireRed (y LeafGreen), Advance Wars,
Fire Emblem, Golden Sun, Castlevania: Aria of Sorrow (cuyo protagonista se llama Soma), WarioWare, Mario & Luigi: Superstar Saga,
Final Fantasy Tactics Advance y Mother 3.

## Pruebas

- **`test_gba_710` (80):**
  - el procesador con un programa en C (`tests/gba_cpu_710_prog.c`: divisiones, módulos, productos de 64 bits, desplazamientos,
    comparaciones con signo, estructuras, bucles) compilado con arm-none-eabi-gcc en ARM y en Thumb y ejecutado aquí: los 48
    resultados y la suma final son los mismos que da el anfitrión con el mismo C;
  - la memoria y sus espejos, la DMA (inmediata y en el retrazado), los temporizadores encadenados, IME, IE e IF, VCOUNT y las
    teclas;
  - la imagen píxel a píxel: BG0, su desplazamiento, el aclarado, la ventana 0, un sprite, uno semitransparente, uno afín de tamaño
    doble, el modo 3, el modo 4 con su segundo marco y un plano afín con zoom;
  - la Flash de 128 KB (el identificador, escribir, el banco, borrar un sector) y la EEPROM de 8 KB (escribir y leer bit a bit
    por la DMA);
  - la BIOS propia: Div, Sqrt, ArcTan, ArcTan2, CpuSet, RLUnComp, LZ77 a la VRAM y ObjAffineSet;
  - el cartucho de prueba (`tests/asm/gba_710.c`, hecho con arm-none-eabi-gcc), que usa la BIOS (VBlankIntrWait, Div, Sqrt, LZ77),
    la DMA, la SRAM, el sonido de la Game Boy y Direct Sound, el retrazado y un temporizador: la imagen, el tono de 440 Hz, las
    teclas y las partidas guardadas.
  - Con `GBA_PRUEBAS=` (la carpeta de gba-tests de jsmolka, que no va en el repositorio): **arm**, **thumb**, **memory**, **bios**,
    **sram**, **flash64** y **flash128** pasan enteras, con la BIOS de SOMA; y las de imagen (hello, shades, stripes) se ven bien.
- **`test_mdapp_372` (152):** un `.gba` se juega en la ventana con la BIOS de SOMA, con las teclas.
- **Fuzzer** (`fuzz_consolas_571 gba`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Lo que no está: el reloj de algunos cartuchos (Pokémon Ruby, Sapphire, Emerald), los sensores (el de giro, el de luz), el cable
  entre consolas, el controlador de sonido de la BIOS (casi todos los juegos llevan el suyo) y los juegos de la Game Boy en la
  Advance (para esos está la consola Game Boy).
