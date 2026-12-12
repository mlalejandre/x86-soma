# Parche 692 — Neo Geo (1): la consola, en su proceso de ring 3

<!-- SOMA_692_NEOGEO -->

Séptima consola de Consolas: la **Neo Geo** (AES y MVS). Como las demás, se emula en el proceso aislado `emusvc` (ring 3), uno
por partida, con el cuadro en un núcleo secundario. Este parche trae la máquina y la imagen; el sonido llega en el 693 y los
`.zip` de MAME en el 694.

## Qué se emula (`src/apps/ng.[ch]`, `src/apps/ng_son.[ch]`)

- **CPUs**: el 68000 (12 MHz) y el Z80 (4 MHz) de la Mega Drive, tal cual (`md_m68k.c`, `md_z80.c`).
- **Mapa de memoria del 68000**: ROM P con su banco de 1 MB (`$2FFFF0`), RAM de 64 KB, BIOS en `$C00000`, memoria de
  partidas del MVS en `$D00000` (con su bloqueo) y tarjeta de memoria del AES en `$800000`; los vectores de la BIOS o del
  cartucho, la capa fija de la placa o del cartucho y el banco de paletas (`$3A00xx`).
- **LSPC**: la VRAM con su dirección y su módulo; los 381 sprites de 16 píxeles de ancho y hasta 32 letras de alto, con
  encadenado (posición a la derecha del anterior según lo que ocupó), contracción horizontal (la tabla de 16 patrones) y vertical,
  volteos, autoanimación de 4 u 8 cuadros y el límite de 96 por línea; la **capa fija** de 40×32 letras de 8×8; 2 bancos de 256
  paletas de 16 colores con el bit oscuro y el fondo en el último color; el contador de línea, el **temporizador de línea**
  (IRQ2, contado en píxeles: cae a mitad de la línea donde toca, con recarga al escribir, en la VBL o al llegar a cero) y la
  **VBL** (IRQ1). Las paletas se guardan ya convertidas a XRGB: pintar un píxel no hace cuentas.
- **Z80**: sus cuatro bancos (puertos `$08-$0B` con el banco en la parte alta de la dirección), la orden del 68000 con NMI
  (activable con los puertos `$08`/`$18`) y la respuesta por `$0C`; el **YM2610** de momento solo con sus registros, su estado
  y los temporizadores A y B que dan la INT del Z80 (los programas de sonido van con ellos); el sonido, en el 693.
- **Mandos**: dos jugadores con A, B, C, D, Start y Select; en el MVS, Select mete una moneda. Teclado: flechas, A S D = A B C,
  W (o Q, E) = D, Intro = Start, Mayús derecha = Select.
- **Partidas guardadas** (unos 290 KB, caben en la región compartida) y la memoria de partidas del MVS o la tarjeta del AES,
  que se guardan solas como la memoria de los cartuchos de las demás consolas.

## Las ROM y la BIOS

- **Formato `.neo`** (el de NeoSD/MiSTer: cabecera de 4 KB con el nombre, la desarrolladora, el año y los tamaños, y detrás
  P, S, M, V1, V2 y C). Hasta 96 MiB. Las ROM P y la BIOS con los bytes de cada palabra cambiados (como las da MAME) se
  reconocen solas.
- **La BIOS la pone el usuario**: SOMA no trae ninguna. Consolas la busca junto al juego y en `roms/neogeo`, `roms/bios` y
  `roms` (de `/modelos` y de `/usuario`) con sus nombres habituales (`neo-epo.bin`, `neo-po.bin`, `uni-bios_*.rom`,
  `sp-s2.sp1`, `asia-s3.rom`...). Las de recreativa (`sp-*`, `asia-*`, `vs-bios`, `japan-*`) arrancan la máquina como MVS; las
  demás, como AES (consola, sin monedas). También busca `sfix.sfix`, `sm1.sm1` y `000-lo.lo`, que se usan si están.
- **Por trozos**: un `.neo` puede pesar 90 MB, más de lo que admite la entrada de un proceso (48 MB) y más de lo razonable para el
  núcleo. Con `EMU_R_TROZOS` el proceso reserva la ROM en su montón y recibe el archivo y las piezas de la BIOS por la región
  compartida de 512 KB en 512 KB (`EMU_C_PIEZA`), leídos del disco a trozos; con `EMU_C_ARRANCA` carga y responde como siempre.
  El núcleo nunca tiene la ROM entera en memoria. Todo lo que llega se comprueba en el proceso (tamaños, desplazamientos, que la
  ROM haya llegado entera, piezas a medias que se descartan).

## Lo que todavía no

- El sonido (693) y los conjuntos `.zip` de MAME y los cartuchos cifrados (694).
- La tabla de contracción vertical de la placa (`000-lo.lo`) se busca pero aún no se usa: se calcula (igual con la contracción
  completa; muy parecida con las demás).
- Los cambios de banco de la capa fija de los juegos más grandes, el modo «sombra» y el reloj del MVS más allá del pulso.
- **No se ha podido probar con juegos comerciales**: no hay BIOS ni ROM libres de la Neo Geo. Todo lo comprobado es con la ROM y la
  BIOS de prueba propias (abajo) y contra la documentación de la máquina. Con tu BIOS y tus juegos es lo primero que hay que mirar.

## Comprobado

- `tests/test_ng_692.c` (53 comprobaciones) con `tests/ng_rom_692.py`, que escribe en código máquina un `.neo` y una **BIOS de
  prueba propia**: la BIOS arranca, monta paletas, una letra de la capa fija y un sprite, manda una orden al Z80, programa el
  temporizador de línea y salta al cartucho; el Z80 responde con NMI y cuenta las INT del temporizador A del YM2610. Se
  comprueban 60 IRQ1, 60 IRQ2, la respuesta del Z80, las INT del YM, el mando, cada píxel de la letra y del sprite (con sus dos
  mitades), el volteo, la contracción horizontal a 8 píxeles y vertical a la mitad, el encadenado, la VRAM con módulo, la SRAM
  bloqueada, la BIOS y la ROM P con los bytes cambiados, las partidas guardadas (repetir da lo mismo; las rotas no rompen nada),
  monedas del MVS y su sitio en Consolas.
- Fuzzer `ng` (`make fuzz-archivos`): 1800 iteraciones limpias con ASan y UBSan (ROM y partidas estropeadas).
- `make consolas-check` en QEMU: la Neo Geo se juega en su proceso de ring 3 en el núcleo 1, con la ROM y la BIOS llegadas a
  trozos, guarda y carga partida y se para; 53 de 53 con las otras seis consolas.
- 0,6 ms por cuadro con la ROM de prueba en el anfitrión (el presupuesto es 16,7 ms).
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372` (con el `vfs_read_at` de prueba nuevo), `test_nes_379`,
  `test_snes_380` y `test_a26_690` sin cambios.

## Archivos

`src/apps/ng.[ch]`, `src/apps/ng_son.[ch]`, `src/apps/emu_sis.[ch]`, `src/apps/md_app.c`, `src/core/emu_abi.h`,
`src/user/emusvc.c`, `tests/test_ng_692.c`, `tests/ng_rom_692.py`, `tests/test_mdapp_372.c`, `tests/fuzz_consolas_571.c`,
`tests/prueba_consolas_577.py`, `Makefile`. Necesita `make`.
