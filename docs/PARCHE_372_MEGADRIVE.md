# Parche 372: emulador de Mega Drive

## La aplicación

Icono **MEGA DRIVE** (un mando). Al estilo de Gens:

- **Juegos**: abre una ROM escribiendo su ruta, desde **Recientes** o desde **En tus carpetas** (busca `.md .bin .gen .smd` en
  `/usuario/roms`, `/usuario/megadrive`, `/usuario/juegos`, `/usuario/Descargas`, `/usuario`, `/usb` y `/tmp`). Un `.md` solo cuenta si
  tiene la cabecera de Mega Drive (también es la extensión de Markdown). El **gestor de archivos** abre las ROM en la consola.
- **Jugar**: la imagen se ajusta a 4:3 o a **píxel exacto** (escala entera); el modo de 256 puntos se estira como en una tele.
  Arriba: título y cuadros por segundo. Un clic en el juego o **Esc** pausa.
- **Partidas guardadas**: 10 ranuras (**F5** guardar, **F8** cargar, **F6/F7** ranura), en `/md/<juego>.e0`…`e9`.
- **La memoria del cartucho** (las partidas del propio juego: Phantasy Star, Sonic 3, Zelda-likes…) se carga al abrir y se guarda sola
  en `/md/<juego>.srm`.
- **Mando de 3 o 6 botones**, **región** automática (por la cabecera) o forzada (Japón, América, Europa a 50 Hz), sonido sí/no.
- **Controles** (como en Gens): flechas, **Intro** = Start, **A S D** = A B C, **Q W E** = X Y Z, **Mayús derecha** = Modo,
  **Tab** = reiniciar, **Esc** = pausa. El teclado se lee como mando de verdad (teclas mantenidas, no pulsaciones): para eso el
  controlador de teclado ahora sabe qué teclas están abajo (`teclado_pulsada`).
- La consola corre en su **propio hilo**; el sonido marca el ritmo (48 kHz, ~60 ms en cola) y, sin sonido, el reloj. Si el equipo no
  llega, se salta el dibujo de algún cuadro (no el juego). Si la ventana deja de estar delante, el juego se para solo.

## La consola (src/apps/md_*.c, sin coma flotante)

- **68000** (`md_m68k.c`): todas las instrucciones y modos, excepciones, interrupciones con autovector, error de dirección y los
  **ciclos** de cada instrucción (la división con el algoritmo exacto de Jorge Cwik).
- **Z80** (`md_z80.c`): todas las instrucciones con prefijos CB/ED/DD/FD/DDCB/FDCB (también las no documentadas), indicadores X/Y,
  MEMPTR, Q, IM 0/1/2, NMI y ciclos.
- **VDP** (`md_vdp.c`): puertos, registros, VRAM/CRAM/VSRAM, DMA de 68000 / relleno / copia, contador HV, interrupciones H y V, planos
  A y B con desplazamiento completo/por celdas/por líneas y vertical por columnas de 2 celdas (con la columna partida de la
  izquierda como en una MD2), ventana (con su fallo de la columna siguiente), sprites (lista enlazada, límites por línea y de puntos,
  máscara con x=0, colisión), prioridades, **sombra y brillo**, modo de colores oscuros (registro 0 bit 2), H32/H40, V28/V30,
  planos de 32/64/128 celdas y entrelazado 2.
- **Sonido** (`md_son.c`): **YM2612** (fase de 20 bits, seno log2 + 2^x como la ROM del chip, envolventes con sus tablas, desafinado,
  escala de teclado, 8 algoritmos, realimentación, LFO de amplitud y vibrato, canal 3 especial y CSM, DAC del canal 6, temporizadores
  A y B, reset con el del Z80) y **SN76489** (3 tonos y ruido); remuestreo a la frecuencia de salida.
- **El resto** (`md_core.c`): mapa de memoria de la 68000 y del Z80, cesión del bus y reset del Z80 (sin ceder el bus en reset, como
  Genesis Plus GX), banco del Z80, mandos de 3 y 6 botones, SRAM del cartucho, ROM de más de 4 MB (mapeador de Super Street Fighter
  II), ROM SMD entrelazadas y con los bytes cambiados, cuadros de 262/313 líneas con el reparto de ciclos, y **estados**
  (guardar/cargar) que se sanean al cargar (un archivo roto no puede sacar índices de sus tablas ni dejar relojes imposibles).
- Las ROM son datos de fuera: todo acceso a memoria va enmascarado y la consola se ha probado con ROM y estados al azar bajo ASan.

## Orden `megadrive`

`megadrive` (lo que se juega y los juegos encontrados) · `megadrive <rom o nombre>` · `megadrive ventana` · `megadrive pausa` ·
`megadrive guarda [n]` · `megadrive carga [n]` · `megadrive para` · `megadrive qemu` (pruebas: la ROM de `-fw_cfg name=opt/soma/rom`).

## Pruebas

- `tests/test_cpu_372.py` (en `make test`): **68000** y **Z80** contra SingleStepTests (una instrucción con el estado entero antes y
  después y sus ciclos). Muestra incluida: 820 + 2192, todas exactas. Con `SST_DIR`, las colecciones enteras: **821 970 de 821 973** del
  68000 (las 3 restantes traen datos imposibles en la propia colección) y **1 096 000 de 1 096 000** del Z80, **ciclos incluidos**.
- `tests/test_md_372.c` (en `make test`, 39): con las ROM de prueba de `tests/md_roms` (hechas con m68k-linux-gnu-gcc y sdasz80,
  incrustadas en `tests/md_rom_prueba.h`): la imagen del VDP con todo a la vez es **igual píxel a píxel a la de Genesis Plus GX**;
  suenan FM, la sierra del DAC que mueve el Z80 con el temporizador A y el PSG, en el mismo orden que en Genesis Plus GX; los
  mandos leen lo mismo; protocolo de 6 botones; guardar-seguir-cargar-seguir da lo mismo; estados rotos y ROM al azar sin salirse de
  la memoria; SMD y bytes cambiados.
- Durante el desarrollo se compararon con Genesis Plus GX (libretro) 20 variantes de la ROM del VDP (cada función por separado y
  combinadas): todas idénticas; y el espectro del sonido (mismas frecuencias, niveles relativos a menos de 0,5 dB salvo el PSG).
- `tests/test_mdapp_372.c` (en `make test`, 32): la aplicación pintada de verdad con la consola de verdad.
- `tests/prueba_megadrive_372.py` (QEMU): SOMA arranca, `megadrive qemu` juega la ROM, la ventana enseña el juego, guardar partida y
  el sistema sigue respondiendo (5 de 5; ~45 cuadros por segundo con QEMU sin aceleración).

## Límites

Sin Mega-CD, 32X ni Master System. Sin EEPROM I²C de cartucho (algunos deportivos de EA y de Acclaim no guardan). El YM2612 no
emula SSG-EG ni el desfase del DAC de 9 bits. Sin mandos USB (solo teclado) y un solo jugador.
