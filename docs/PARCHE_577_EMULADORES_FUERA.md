# Parche 577 — Los emuladores de consolas, fuera del núcleo

<!-- SOMA_577_EMULADORES_FUERA -->

Hallazgo del informe: los cinco emuladores de la aplicación Consolas (Mega Drive, Master System, Game Gear, NES y Super Nintendo:
68000, Z80, 6502, 65C816, SPC700, sus vídeos y sus sonidos, ~150 KB de código) corrían en ring 0. Una ROM es un archivo que llega
de fuera, y un fallo de memoria en un emulador con una ROM hecha a propósito habría sido un fallo del núcleo.

## El cambio

- **Un proceso por partida.** `src/user/emusvc.c` (ring 3, PIE con direcciones al azar desde el 576) enlaza los mismos emuladores
  que antes iban en el núcleo. Al abrir una ROM, la aplicación lanza el proceso con la ROM de entrada; él la carga, dice el título,
  la región y si la acepta, y espera órdenes. Al parar el juego o abrir otra ROM, el proceso se va con toda su memoria.
- **Lo que le queda al núcleo**: reconocer la ROM (la ficha de cada consola, `emu_sis.c` compilado con `EMU_FICHA`), leer y
  escribir los archivos (ROM, partidas, memoria del cartucho), la ventana, el teclado, los mandos y el sonido. En x86_64 ya no se
  enlaza ningún emulador en el núcleo (15,59 → 15,44 MB de código; 346 KB menos de `bss`). En AArch64, sin ring 3, siguen dentro.
- **El contrato** (`src/core/emu_abi.h`): una región compartida con una página de órdenes y resultados, el último cuadro (hasta
  512×480), el sonido del cuadro y un búfer de 512 KB para partidas guardadas y la memoria del cartucho. El núcleo pone la orden,
  sube `seq` y avisa; el proceso responde con `hecho = seq`. Todo lo que devuelve se comprueba antes de usarlo (tamaños de imagen,
  de sonido, de partida, de SRAM, los textos), cada valor se lee una sola vez y el proceso nunca ve memoria del núcleo.
- **Capacidades del proceso**: dormir, esperar un aviso del núcleo y lanzar un cálculo en un núcleo secundario. Nada más: ni
  archivos, ni red, ni pantalla, ni sonido.
- **El cuadro en otro núcleo, como en el 449.** El proceso lanza cada cuadro en un núcleo secundario con los hilos de cálculo de
  ring 3 (los de la voz y la IA). Los emuladores se compilan solo con registros enteros, así que para ellos no hace falta AVX2
  (`may_thr = 2`). El hilo hace el cuadro entero (mandos, emulación, imagen y sonido) y responde él mismo: el núcleo 0 lo ve sin
  esperar a que el proceso se entere. Si un hilo falla, desde ese momento se emula en el núcleo 0. `megadrive nucleo off` sigue
  funcionando igual.
- **Esperar sin sondear**: nueva llamada `SYS_SOMA_ESPERA` (34, solo para procesos lanzados con `SBX_L_AVISO`) que duerme hasta
  que el núcleo avisa (`usermode_avisa`) sin perder un aviso que llegue antes de dormirse. Con el juego en pausa, el proceso no
  despierta (como mucho una vez cada 10 s y cuando se guarda la memoria del cartucho).
- **Si el emulador se rompe** (el proceso muere o no responde en 5 s): «La consola se ha detenido: esa ROM ha roto el emulador (el
  resto del sistema sigue bien)», el juego se para y se puede abrir otro. Antes, un bucle infinito de un emulador colgaba el hilo
  de la consola para siempre.
- `sbx_lanza_ex` (sandbox.c): como `sbx_lanza`, con nombre del proceso y opciones (`SBX_L_HILOS`, `SBX_L_AVISO`).
- De paso: `megadrive guarda` y `megadrive carga` esperaban a que la orden empezara, no a que acabara, y a veces contestaban con el
  aviso anterior.

## Comprobado

- `make consolas-check` (nueva, `tests/prueba_consolas_577.py`): SOMA en QEMU con dos núcleos juega la ROM de prueba de la Mega
  Drive, la Master System, la NES y la Super Nintendo; en las cuatro, «emulando en el núcleo 1», guardar y cargar partida, parar
  (el proceso se va), la imagen en la ventana y el sistema respondiendo. Con la Mega Drive, además, se para el proceso a mitad de
  partida (`megadrive mata`, solo para pruebas): aviso, juego parado y se vuelve a jugar. 35 de 35.
- `tests/prueba_megadrive_372.py` con un núcleo (se emula en el núcleo 0 dentro del proceso): 5 de 5.
- Cuadros por segundo en QEMU (TCG, 4 núcleos, la ROM de prueba): antes 56-59, ahora 59-62.
- `test_mdapp_372`, `test_nes_379` (la aplicación y los emuladores en el anfitrión, sin cambios), `make sbx-check`, AArch64 compila.
- Necesita `make` (cambian el núcleo y hay un programa nuevo).
