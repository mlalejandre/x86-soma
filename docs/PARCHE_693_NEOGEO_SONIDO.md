# Parche 693 — Neo Geo (2): el sonido

<!-- SOMA_693_NEOGEO_SONIDO -->

La Neo Geo suena: el **YM2610** entero, en el proceso de ring 3 de la consola, mezclado a 55 556 Hz (8 MHz / 144) y pasado a la
frecuencia de salida.

## Qué se emula (`src/apps/ng_son.[ch]`)

- **FM (4 canales)**: los del YM2612 de la Mega Drive (`md_son.c`), los mismos registros y la misma síntesis, llamados muestra a
  muestra (`son_ym_muestra`, `son_ym_reg`: dos funciones públicas nuevas en `md_son.c`; la estructura no cambia, así que las
  partidas guardadas de la Mega Drive siguen valiendo).
- **SSG**: tres tonos (periodo de 12 bits), ruido (LFSR de 17 bits), mezclador, volúmenes y la envolvente con sus 16 formas,
  como un AY-3-8910 a 2 MHz.
- **ADPCM-A**: los 6 canales a 18,5 kHz con el algoritmo de 12 bits de Yamaha, su direccion de inicio y fin en la ROM V,
  tecla y paro, volumen de canal y total en pasos de 0,75 dB, panorámica y los indicadores de «terminado» del puerto de estado.
- **ADPCM-B**: el canal delta-T a la velocidad que diga delta-N, con bucle, nivel y panorámica (de la ROM V2 o, si no hay, de la V1).
- Sin la componente continua (filtro de un polo que redondea hacia cero: con `>>` se quedaba atascado en un valor pequeño;
  de paso se corrige igual en el Atari 2600).
- La ROM V no va en las partidas guardadas: se pasa en cada paso (`struct ng_rom_v`).

## Comprobado

- `tests/test_ngson_693.c` (18 comprobaciones): un segundo son 48 000 pares; el SSG da 1000 Hz con periodo 125, el ruido y la
  envolvente (forma 0: una bajada y a cero); el ADPCM-A suena solo a la derecha, se para al final de su trozo y lo dice en el
  estado (y se borra); el ADPCM-B suena y termina; el FM da 261,5 Hz con `fnum $269` en el bloque 4 (lo que debe a 8 MHz), solo a
  la izquierda, y se calla al soltar la tecla; los temporizadores; un estado roto no rompe nada.
- `test_ng_692` (55): el Z80 de la ROM de prueba pone un tono de 1 kHz en el SSG y sale por toda la cadena (Z80, YM2610,
  remuestreo).
- Fuzzer `ng` con el sonido encendido: 1200 iteraciones limpias. `make consolas-check` en QEMU: 53 de 53.
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372` y `test_nes_379` sin cambios.

## Archivos

`src/apps/ng_son.[ch]`, `src/apps/ng.[ch]`, `src/apps/md_son.[ch]`, `src/apps/emu_sis.c`, `src/apps/a26.c`,
`tests/test_ngson_693.c`, `tests/ng_rom_692.py`, `tests/test_ng_692.c`, `tests/fuzz_consolas_571.c`, `Makefile`. Necesita `make`.
