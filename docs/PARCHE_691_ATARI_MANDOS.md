# Parche 691 — Atari 2600: interruptores, paddles y SECAM en la ventana

<!-- SOMA_691_ATARI_MANDOS -->

Segundo parche del Atari 2600. Lo que en la máquina de verdad está en la caja (Reset, Select, las dos dificultades y el
interruptor de color) ahora se ve y se toca en la ventana, los juegos de paddles se juegan con el ratón y se puede elegir SECAM.

## Qué cambia

- **Tira «Consola:» encima del juego** (solo con consolas que tienen interruptores): *Reset* y *Select* (se mantienen pulsados
  unos cuadros, como al bajar la palanca), *Dificultad 1: A/B*, *Dificultad 2: A/B*, *Color / Blanco y negro* y
  *Palanca / Paddles*. Lo que enseña lo dice el propio emulador tras cada cuadro, así que también cambia con Q, W y E.
- **Paddles con el ratón**: con *Paddles*, la posición del ratón sobre la imagen es el giro del mando (izquierda a derecha) y el
  clic, su botón (va por SWCHA, como en el aparato). Con paddles un clic en el juego ya no lo pausa (Esc sigue pausando).
- **Norma**: con el 2600, el botón de región dice *Norma auto / NTSC / PAL / SECAM*. SECAM usa su paleta de 8 colores.
- **Orden**: `megadrive consola reset|select|dif1|dif2|color|paddles`, y `megadrive` dice cómo están los interruptores.

## Cómo va por el proceso de ring 3

- `emu_abi.h` (versión 2): `EMU_C_CUADRO` lleva un argumento más (`a[5]`, «extra») y devuelve los interruptores en `r[7]`
  (que antes solo se usaba al cargar).
- `emu_sis.h`: dos funciones opcionales nuevas, `extra` (antes de cada cuadro) e `interruptores` (después, bits `EI_*`).
  Las demás consolas no las tienen (quedan a 0). `emusvc` las llama en el mismo hilo del cuadro, en el núcleo secundario.
- Los botones de la tira no son nada nuevo para el emulador: la ventana «pulsa» Start/Modo unos cuadros (Reset/Select) o
  X/Y/Z un cuadro (lo que se alterna), como si fuera el teclado.

## Comprobado

- `test_a26_690`: 84 comprobaciones (los interruptores vuelven a la ventana, los paddles llegan por `extra` con la resistencia
  al revés del giro, el botón del paddle en SWCHA, SECAM con la región 3, las demás consolas sin `extra`).
- `make consolas-check` en QEMU: 45 de 45 (nuevo: `megadrive consola dif1` y `color` cambian lo que dice `megadrive`, y Reset).
- `test_mdapp_372` sin cambios; núcleo x86_64 y AArch64 con `-Werror`.

## Archivos

`src/core/emu_abi.h`, `src/apps/emu_sis.[ch]`, `src/user/emusvc.c`, `src/apps/md_app.c`, `tests/test_a26_690.c`,
`tests/prueba_consolas_577.py`. Necesita `make`.
