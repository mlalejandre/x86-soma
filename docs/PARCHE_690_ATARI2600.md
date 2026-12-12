# Parche 690 — Atari 2600 en Consolas

<!-- SOMA_690_ATARI2600 -->

Primer parche del plan de la «Juegoteca» (690-701): la sexta consola, el **Atari 2600** (VCS), escrita desde cero como las
demás y emulada en su **proceso de ring 3** (`emusvc`), uno por partida, con el cuadro en un núcleo secundario.

## Qué se emula (`src/apps/a26.[ch]`)

- **CPU**: el 6507 es el 6502 de `cpu6502.c` con el modo decimal encendido y 13 líneas de dirección.
- **TIA, dibujada por relojes de color**: el núcleo adelanta la TIA hasta el ciclo de cada acceso, así que los cambios de
  registros a mitad de línea (colores, campo de juego, posiciones) caen donde deben. Campo de juego con reflejo, modo marcador y
  prioridad; dos jugadores con sus 8 modos de copias y tamaños, reflejo y retardo vertical (VDEL); dos misiles con su bloqueo al
  jugador (RESMP); la bola; RESPx en el borrado horizontal; HMOVE con su barra negra de 8 píxeles; las 15 colisiones; WSYNC;
  VBLANK con el enclavamiento de los botones (bit 6) y la descarga de los paddles (bit 7).
- **Sonido de la TIA**: dos canales con sus 16 formas (polinomios de 4, 5 y 9 bits, divisores entre 2, 6, 31 y 93) a dos
  pulsos por línea, pasados a 48 kHz sin componente continua.
- **RIOT 6532**: 128 bytes de RAM (con su espejo en la pila), el temporizador (TIM1T/8T/64T/1024T, el paso por cero, la cuenta
  de un ciclo después y la vuelta al intervalo al leerlo) y los puertos: palancas (SWCHA) e interruptores (SWCHB: Reset,
  Select, color/blanco y negro y las dos dificultades).
- **Cartuchos**: 1K, 2K, 4K, F8, F6, F4 (con o sin SuperChip, que se reconoce por sus 256 primeros bytes), FA (CBS RAM Plus),
  E0 (Parker Brothers), E7 (M-Network, con su RAM de 1K y 256 bytes) y 3F (Tigervision). El tipo se adivina por el tamaño y
  por las instrucciones que tocan los puntos calientes, como hacen los emuladores de referencia.
- **NTSC, PAL y SECAM**: tres paletas de 128 colores generadas en el ordenador (`tools/a26_paletas.py` → `a26_paleta.h`;
  el núcleo no usa coma flotante). La norma se deduce de las líneas por cuadro (262 o 312) y del nombre del archivo, o se fija
  con el botón de región (Europa = PAL). La imagen se centra sola en lo que el juego no borra; si el juego no usa VBLANK, en
  donde empiezan las 192 (o 228) líneas habituales.
- **Partidas guardadas** en 10 ranuras, saneadas al cargarlas (nada de lo leído puede llevar fuera de los arrays).

## En Consolas

- Extensión `.a26` y los `.bin` con tamaño de cartucho del 2600 sin la cabecera de la Mega Drive.
- Teclado: flechas = palanca, S (o A, D) = botón, **Intro = Reset de la consola**, **Mayús derecha = Select**, **Q / W =
  dificultad de cada jugador**, **E = color / blanco y negro**. Con mando USB: los botones de la cara, Start y Select; los
  gatillos L/R alternan dificultad y color. El botón *Controles* lo enseña.
- Los píxeles del 2600 son el doble de anchos que altos: en pantalla, 160 → 320 y proporción 4:3.

## De paso

- `cpu6502.c`: el `SBC` en modo decimal desplazaba a la izquierda un número negativo (comportamiento indefinido en C). La NES
  no usa el modo decimal; el fuzzer lo encontró con el 2600.

## Comprobado

- `tests/test_a26_690.c` (77 comprobaciones): los nueve tipos de cartucho y sus bancos, HMOVE, VDEL, RAM y espejo, el
  temporizador, los interruptores, los paddles, y la ROM de prueba propia (`tests/a26_rom_690.py`: F8 de 8 KB con trampolín al
  banco 0, cuadro NTSC medido con el temporizador, campo de juego, jugador, bola, colisión, botón, palancas, tono): 262
  líneas, cada píxel en su sitio y con su color, el tono a unos 1,4 kHz, el estado guardado que repite lo mismo y la carga de
  estados rotos. Y su sitio en Consolas (reconocer, mandos, interruptores que se alternan, imagen 160×210 → 320).
- Fuzzer (`make fuzz-archivos`, consola `a26`): 24 000 iteraciones limpias con ASan y UBSan.
- `make consolas-check` en QEMU: el 2600 se juega en su proceso de ring 3, en el núcleo 1, guarda y carga partida y se para;
  43 de 43 con las otras cinco consolas.
- Juegos caseros libres (que no van en el repositorio): Toledo Atomchess (1K), 2048 (2K) y Snake (2K) se ven y se juegan.
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372`, `test_nes_379` y `test_snes_380` sin cambios.

## Archivos

`src/apps/a26.[ch]`, `src/apps/a26_paleta.h`, `tools/a26_paletas.py`, `src/apps/emu_sis.[ch]`, `src/apps/md_app.c`,
`src/apps/cpu6502.c`, `tests/test_a26_690.c`, `tests/a26_rom_690.py`, `tests/fuzz_consolas_571.c`,
`tests/prueba_consolas_577.py`, `Makefile`. Necesita `make` (cambian el núcleo y el programa `emusvc`).
