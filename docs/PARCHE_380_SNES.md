# Parche 380: la Super Nintendo (Super Famicom)

Tercera consola nueva de **Consolas**: juega ROMs de **Super Nintendo** (`.sfc`, `.smc`, `.swc`, `.fig`; con o sin los 512
bytes de las copiadoras). Como las demás, es una pieza propia (`struct emu_sis`), sin coma flotante, en su propio hilo.

## Las dos CPU

- **65C816** (`src/apps/cpu65816.[ch]`): modos nativo y de emulación, acumulador e índices de 8 y 16 bits, modo decimal en
  8 y 16 bits, las 256 instrucciones con sus accesos al bus en orden y sus ciclos internos (la pila de la página 1 en
  emulación solo para las instrucciones del 6502, MVN/MVP, WAI/STP, NMI e IRQ).
- **SPC700** (`src/apps/spc700.[ch]`): la CPU de sonido, con la secuencia exacta de accesos al bus de cada instrucción
  (también las lecturas de relleno de los registros de E/S), MUL/DIV con sus rarezas, DAA/DAS y los bits de memoria.
- Las dos pasan **todas** las pruebas de **SingleStepTests**: 5.080.400 del 65816 (estado, memoria y número de ciclos) y
  256.000 del SPC700 (estado, memoria y la secuencia de accesos ciclo a ciclo).

## La consola (`src/apps/snes.[ch]`)

- Bus con la velocidad de cada zona (6, 8 o 12 ciclos de reloj maestro; FastROM con `$420D`), el refresco de memoria de cada
  línea, WRAM de 128 KB con su puerto `$2180`, bus abierto.
- Cartuchos **LoROM**, **HiROM** y **ExHiROM**, detectados por la cabecera (comprobación, vector de reinicio, primera
  instrucción); ROM de tamaño que no es potencia de dos repetida como en la consola; memoria del cartucho que se guarda sola
  en `/snes`; región por la cabecera o forzada (Europa = PAL, 312 líneas).
- **DMA** de 8 canales con sus 8 patrones y **HDMA** directa e indirecta con sus contadores y repetición.
- Registros de la CPU: NMI, IRQ por línea y por punto, multiplicador y divisor, mandos con la **lectura automática** y por
  `$4016/$4017`, contadores H/V.

## La PPU (`src/apps/snes_ppu.c`), por líneas

- Modos **0 a 7** con 2, 4 y 8 bits por punto, patrones de 8×8 y 16×16, mapas de 32 y 64, volteos, prioridades de cada modo
  (y la del BG3 del modo 1), **desplazamiento por columna** (modos 2, 4 y 6), **mosaico**, color directo.
- **Modo 7** con su matriz, centro, volteo, lo que hay fuera del mapa y EXTBG.
- **Sprites**: los 128, sus tamaños, la rotación de prioridad, 32 por línea y 34 trozos (con las banderas de rango y tiempo).
- **Ventanas** (dos, con su lógica) para cada capa y para el color, pantalla principal y secundaria, **suma y resta de colores**
  (con mitad, color fijo o pantalla secundaria, recorte a negro), brillo.
- **Alta resolución** (modos 5 y 6 y la pseudo alta resolución) y **entrelazado** (448 líneas): la imagen sale a 512 de ancho.
- VRAM con su incremento y la traducción de direcciones, y sin escribir mientras se pinta.

## El sonido (`src/apps/snes_apu.c`)

- El SPC700 a 1,024 MHz con sus 64 KB, los cuatro puertos, los tres temporizadores (8 y 64 kHz) y una **ROM de arranque
  escrita para SOMA**: hace lo mismo que la de la consola (el mismo protocolo de carga por los puertos, que es lo que usan los
  juegos) sin copiarla.
- El **DSP** de 8 voces, muestra a muestra a 32 kHz: muestras BRR con sus 4 filtros, interpolación gaussiana de 4 puntos (con
  un núcleo calculado para SOMA), envolventes ADSR y GAIN con sus 5 modos y los contadores de la consola, modulación de tono,
  ruido, **eco** con su filtro FIR de 8 coeficientes y realimentación, volúmenes, KON/KOFF/ENDX y FLG.
- Comparado con el DSP de blargg (libgme) sobre las mismas canciones: correlación de 0,96 a 0,999.

Controles: flechas, **S** = B, **D** = A, **A** = Y, **W** = X, **Q** = L, **E** = R, **Intro** = Start, **Mayús derecha** =
Select. Los cartuchos con chips especiales (Super FX, SA-1, DSP-1...) avisan del chip: irán en un parche propio.

## Probado

- `test_snes_380` (41 comprobaciones) con una ROM escrita en ensamblador 65816 por `tests/snes_rom_380.py` (su propio
  ensamblador): DMA, mapa y patrones, sprite sobre el fondo, HDMA al color fijo con la suma de colores, multiplicar y dividir,
  memoria del cartucho, NMI e IRQ por línea, lectura automática del mando, ciclos por cuadro en NTSC y PAL, y un programa de
  SPC700 que sube por el protocolo de la ROM de arranque, cuenta con un temporizador y toca un tono de 500 Hz por el DSP;
  además partidas guardadas, cabeceras (HiROM con copiadora, chips) y su sitio en Consolas.
- Con `make test SNES_PRUEBAS="--sst65 <dir> --sstspc <dir>"` (las pruebas de SingleStepTests convertidas con
  `tools/sst_convierte.py`) pasa las 5.336.400 pruebas de las dos CPU.
- Las demos y pruebas de PeterLemon (BG de 2, 4 y 8 bits, mapas de 32 y 64, HDMA, alta resolución, entrelazado, mosaico,
  ventanas, modo 7, color de 15 bits por HDMA, pruebas de CPU y SPC700): coinciden con sus capturas de referencia.
- `test_mdapp_372` juega la ROM de prueba en la ventana (imagen, teclas, partida en `/snes`, aviso de chip).
- Dentro de SOMA en QEMU: *Monster Farm Jump* (homebrew) se juega en la ventana (`megadrive qemu sfc`).
- El orbe entiende «abre la super nintendo», «quiero jugar a la snes» y «abre la super famicom».

## Siguiente

Las recreativas (placas clásicas con los ROM sets de MAME) y, después, los chips de los cartuchos de Super Nintendo (DSP-1,
Super FX, SA-1).
