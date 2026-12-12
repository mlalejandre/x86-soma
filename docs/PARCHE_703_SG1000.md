# Parche 703 — SG-1000 en Consolas (y la Juegoteca por fabricantes)

<!-- SOMA_703_SG1000 -->

Primera de las consolas nuevas: la **Sega SG-1000** (1983), con la SG-1000 II y los cartuchos del ordenador SC-3000. Como el
resto, cada partida se emula en su propio proceso de ring 3 (`emusvc`), y en AArch64 dentro del núcleo.

## Lo que se emula

- **`src/apps/tms9918.[ch]`**, el TMS9918A de Texas Instruments, en un módulo aparte porque también lo usan la ColecoVision y el
  MSX:
  - los cuatro modos: gráfico I, gráfico II (con sus tres tercios y las máscaras de los registros 3 y 4), texto de 40 columnas
    y multicolor;
  - 32 sprites de 8 × 8 o 16 × 16, ampliados o no, con 4 por línea como máximo: el quinto se apunta en el estado;
  - la colisión, el bit EC, que mueve un sprite 32 píxeles a la izquierda, y los sprites transparentes que no tapan;
  - el bufer de lectura anticipada, el estado y la interrupción de cuadro;
  - la paleta fija de 15 colores.
- **`src/apps/sn76489.[ch]`**, el SN76489AN de TI: tres tonos y ruido. Su registro de ruido es de 15 bits con las tomas 0 y 1;
  el de la Master System es la versión de Sega, de 16. Lleva su propio remuestreo.
- **`src/apps/sg.[ch]`**, la consola:
  - el Z80 de la Mega Drive;
  - la ROM de hasta 48 KB a la vista, y el mapeador de Sega para las más grandes;
  - los 8 KB de RAM de algunos cartuchos, como el de *The Castle*;
  - los puertos, los dos mandos y la pausa, que llega como NMI;
  - NTSC o PAL, y las partidas guardadas.
- Archivos `.sg` y `.sc`. Las partidas van a `/sg1000`.

## La Juegoteca

- Ficha de la consola y 15 juegos (`src/apps/juegoteca/sg.txt`): Flicky, Girl's Garden (el primer juego de Yuji Naka),
  Champion Boxing (el primero de Yu Suzuki), Congo Bongo, Sega-Galaga, Zaxxon, Wonder Boy, The Castle, Elevator Action...
- **La barra lateral, por fabricantes.** Con las consolas que vienen ya no cabían en una lista, así que se agrupan por
  fabricante (Atari, Nintendo, Sega, SNK...), cada grupo ordenado por año, con filas más bajas. Si la lista no cabe, se desplaza
  con la rueda y lleva su barra.
- Las consolas nuevas se añaden al final de `ORDEN` (`tools/juegoteca_gen.py`) y de `JT_*`, así que las claves de tu
  colección no cambian.

## Para los parches que vienen

- `emu_sis` tiene un campo nuevo, `mando_txt`: lo que significa cada botón en la consola, para la pantalla de Mandos. Las
  consolas nuevas lo traen y `md_app.c` ya no necesita una tabla por consola.
- `megadrive qemu <extensión>` acepta cualquier extensión.
- El `Makefile` tiene dos listas, `EMU_NUEVOS` (los emuladores nuevos: van al proceso de ring 3, a AArch64, a las pruebas y al
  fuzzer) y `EMU_TODOS`.
- Las ROM de prueba se escriben en ensamblador (`tests/asm/`) y se guardan como bytes en un generador de Python
  (`tools/rom_prueba_py.py`, `tools/ihx_a_bin.py`), así que las pruebas no necesitan el ensamblador.

## Pruebas

- **`test_sg_703` (47):**
  - el VDP: los cuatro modos, las máscaras del gráfico II, sprites (5 por línea, colisión, prioridad, transparencia, EC,
    ampliados, 16 × 16), lectura anticipada, estado e interrupción;
  - el sonido: un la de 440 Hz y ruido;
  - la consola con su ROM de prueba: imagen, una interrupción por cuadro, la NMI de la pausa, mandos, RAM del cartucho, tono,
    partidas guardadas y el mapeador.
- **`test_mdapp_372` (125):** una `.sg` se juega en la ventana, y la pausa sale con Intro.
- **Fuzzer** (`fuzz_consolas_571 sg`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`, 76 de 76): la SG-1000 en su proceso de ring 3.
- Además, sin incluirlo en el repositorio, un programa en C compilado con SDCC y la SGlib de devkitSMS (con su crt0): arranca,
  cuenta 120 cuadros en 120 y mueve un sprite con el mando.
