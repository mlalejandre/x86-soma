# Parche 379: la NES (Nintendo Entertainment System / Famicom)

Segunda consola nueva de la aplicación **Consolas**, después de la Master System: juega ROMs de **NES** (`.nes`, cabecera iNES
o NES 2.0). Va, como las demás, en una pieza propia (`struct emu_sis`), sin coma flotante y en su propio hilo.

## La CPU (`src/apps/cpu6502.[ch]`)

El 2A03 es un 6502 sin modo decimal. Intérprete por tablas con las 256 instrucciones, también las no documentadas (LAX, SAX,
DCP, ISC, SLO, RLA, SRE, RRA, ANC, ALR, ARR, AXS, los NOP de varios tamaños...), sus ciclos exactos (con el ciclo de más al
cruzar de página y en los saltos), las interrupciones NMI e IRQ y el retraso de una instrucción de la NMI.

## La consola (`src/apps/nes.[ch]`)

- **PPU punto a punto**: los 341 puntos de cada una de las 262 líneas (312 en PAL), con los registros internos v, t, x y w
  (desplazamientos a mitad de pantalla como los de verdad), la lectura de patrones en su orden (con las lecturas de relleno),
  la evaluación de sprites en el punto 257, 8 por línea, 8×8 y 8×16, el impacto del sprite 0, las columnas izquierdas ocultas,
  el punto que se salta en los cuadros impares, el VBlank y la NMI con sus carreras (leer $2002 justo cuando se enciende), el
  búfer de lectura de $2007, la paleta con sus espejos y los modos de color (gris y énfasis).
- **CPU y PPU sincronizadas**: la PPU se pone al día antes de cada acceso a sus registros, así que los efectos de mitad de línea
  salen en su sitio sin ejecutar ciclo a ciclo todo el tiempo.
- **Sonido (APU)**: los dos pulsos (con su barrido y envolvente), el triángulo, el ruido y el DMC (muestras delta con su DMA y su
  IRQ); el secuenciador de 4 y 5 pasos con su IRQ y el retraso de $4017; la mezcla no lineal de la consola, el filtro de
  continua y la salida a 48 kHz.
- **Mapeadores** (casi todo el catálogo): 0 NROM, 1 MMC1 (también SUROM de 512 KB), 2 UxROM, 3 CNROM, 4 MMC3 (con su contador
  de líneas por la línea A12 del bus de la PPU), 7 AxROM, 11 Color Dreams, 66 GxROM y 71 Camerica. Los demás avisan de que esa
  ROM no se puede jugar.
- La RAM del cartucho con pila se guarda sola en `/nes`, como en las otras consolas; partidas guardadas con F5/F8.
- NTSC y PAL (por la cabecera o forzado con el botón de región: Europa = PAL).
- La imagen de 256×240 se muestra sin las 8 líneas de arriba y de abajo (256×224), que los televisores no enseñaban.

Controles: flechas, **S** (o A) = B, **D** = A, **Intro** = Start, **Mayús derecha** = Select.

## Probado

- `test_nes_379` (64 comprobaciones) con una ROM de NES escrita en ensamblador 6502 por `tests/nes_rom_379.py` (su propio
  ensamblador mínimo): las NMI, la imagen (fondo, sprite, paleta, gris y énfasis), el impacto del sprite 0, el mando, un La de 440 Hz en el
  primer pulso, la RAM del cartucho, los ciclos por cuadro en NTSC y PAL, las partidas guardadas (y que tras cargar salen los
  mismos cuadros), cada mapeador (bancos, espejos y la IRQ del MMC3 en la línea que toca) y su sitio en Consolas.
- Con `make test NES_PRUEBAS=<carpeta de nes-test-roms>` pasa además las pruebas públicas de la comunidad (99 en total,
  todas bien): **nestest** entero (también comparado línea a línea con su registro), **instr_test-v5** (oficiales y todas),
  **instr_timing**, **ppu_vbl_nmi** 1-6, 8 y 9, **apu_test** 1, 2, 3, 7 y 8, **mmc3_test_2** 1, 2 y 5, los 11 de **sprite_hit**
  y los de PPU de 2005. Quedan sin pasar algunas sutilezas que casi ningún juego usa (la NMI apagada justo en el VBlank, el
  ruido del DMC al leer, la revisión A del MMC3).
- `test_mdapp_372` juega la ROM de prueba en la ventana: imagen, teclas, partida en `/nes/prueba.e1` y la memoria del cartucho.
- Demos y juegos caseros (Blade Buster, Deadline, Sayoonara!, CMC 80s, High Hopes...): se ven bien; dentro de SOMA en QEMU,
  Blade Buster se juega en la ventana (`megadrive qemu nes`).
- El orbe entiende «abre la nes», «quiero jugar a la nintendo» y «abre la famicom».

## Siguiente

La Super Nintendo (65816, PPU con los modos 0 a 7, el SPC700 con su DSP, DMA y HDMA) y después las recreativas.
