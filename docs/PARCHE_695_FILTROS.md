# Parche 695 — Modos de imagen: CRT, líneas de barrido, LCD, suavizado y píxel art

<!-- SOMA_695_FILTROS -->

El botón **Imagen** de la barra de Consolas (y `megadrive imagen <modo>`) cambia cómo se ve el juego. Se guarda en
`/etc/consolas.conf` y vale para todas las consolas.

| Modo | Qué hace |
|---|---|
| **Nítida** | los píxeles tal cual (como siempre) |
| **Suave** | interpolación bilineal: suaviza bordes y texturas |
| **Líneas** | las líneas de barrido de un televisor: cada línea del juego con su hueco oscuro debajo |
| **CRT** | un televisor de tubo: líneas de barrido con su perfil, máscara de apertura RGB (un subpíxel de cada tres), un poco de curvatura del cristal, viñeta en las esquinas y el brillo compensado |
| **LCD** | una pantalla de portátil (Game Gear): rejilla entre los píxeles y un poco de estela del cuadro anterior |
| **Píxel art** | Scale2x / Scale3x (AdvMAME): agranda sin emborronar y redondea las diagonales; luego al tamaño de la ventana |

## Dónde se calcula: en ring 3, y al tamaño justo

- `src/apps/emu_filtro.[ch]`: solo enteros (el proceso se compila con `-mgeneral-regs-only`), con las tablas de cada modo
  (coordenadas de origen, curvatura y viñeta por fila y columna) calculadas una vez por tamaño.
- **El proceso de la partida** (`emusvc`, ring 3) aplica el filtro justo después de emular el cuadro, **en el mismo núcleo
  secundario**, y lo deja en una zona nueva de la región compartida (`EMU_FIL_OFF`, hasta 1280×960). La ventana le dice en cada
  cuadro el modo y el tamaño exacto con el que va a pintar (`a[4]` de `EMU_C_CUADRO`, `EMU_F_PON`), así que la imagen sale ya a
  su tamaño y el núcleo solo la copia y la pinta 1:1 (más grande que 1280×960, se pinta a escala). Con *Nítida* no se filtra
  nada y todo va como antes. En AArch64 (sin ring 3) se filtra en el hilo de la consola.
- El estado del filtro (unos 6 MB con las tablas y la estela del LCD) se reserva en el montón del proceso al arrancar (el hilo del
  núcleo secundario no puede pedir páginas). La región compartida crece 4,9 MB por partida.
- Coste en el anfitrión a 960×630: nítida 0,9 ms, líneas 0,9, LCD 1,4, píxel art 2,5, suave 4,5 y CRT 5,7 ms por cuadro (el
  presupuesto es 16,7 ms y va en el núcleo de la consola, no en el del escritorio).

## Comprobado

- `tests/test_filtro_695.c` (14): nítida al doble es cada píxel 2×2; suave da grises entre blanco y negro y deja igual un color
  liso; líneas oscurece la última fila de cada línea; CRT tiene las esquinas fuera del cristal, la máscara RGB, la viñeta y el
  perfil oscuro entre líneas; LCD pone la rejilla y la estela; píxel art quita los escalones de una diagonal; límites y modos
  que no existen.
- Los seis modos mirados a ojo con un juego real (2048 del Atari 2600) y en SOMA en QEMU (la ROM de prueba de la Mega Drive en
  CRT, filtrada en el proceso: curvatura, líneas y máscara).
- `make consolas-check`: 62 de 62 (nuevo: `megadrive imagen crt` deja la imagen filtrada en el proceso de la consola).
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372` sin cambios.

## Archivos

`src/apps/emu_filtro.[ch]`, `src/core/emu_abi.h` (versión 3), `src/user/emusvc.c`, `src/apps/md_app.c`,
`tests/test_filtro_695.c`, `tests/prueba_consolas_577.py`, `Makefile`. Necesita `make`.
