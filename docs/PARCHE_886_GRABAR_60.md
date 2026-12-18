# Parche 886 — Grabar a 60 fps mientras se juega, sin frenar la partida

<!-- SOMA_886_GRABAR_60 -->

Grabar la pantalla mientras se emulaba una consola tenía tres problemas:

- **El tope era 30 tramas/s.**
- **Cada trama se codificaba en el núcleo 0.** El hilo de la grabadora repartía los cortes con `smp_parallel` (869) y esperaba:
  mientras tanto el núcleo 0 quedaba parado, y con él el escritorio, el volcado de la consola y el sonido. La partida perdía
  cuadros.
- **La grabadora capturaba con su propio reloj**, no al ritmo de los cuadros del juego: unos cuadros se repetían en el vídeo y
  otros se saltaban, y el movimiento no salía fluido.

## El arreglo

- **La codificación, fuera del núcleo 0** (`scrcap.c`). Al empezar a grabar en H.264 se reservan uno o dos núcleos (`smp_kjob`)
  mientras dura la grabación.
  - **El núcleo 0** solo copia la imagen a una de tres ranuras (a trozos repartidos: unos pocos ms) y después escribe en el MP4 lo
    ya codificado.
  - **El codificador** trabaja en el núcleo reservado, y los cortes de cada trama se reparten entre los dos si hay segundo.
  - **Si el codificador no da abasto**, la trama se pierde y se cuenta («perdidas»), sin parar al núcleo 0.
  - **Sin núcleos que reservar**, como antes.
- **Varias reservas de núcleo a la vez** (`smp.c`, x86_64): antes cabía una sola (la de las consolas en AArch64). Siempre queda al
  menos un secundario sin reservar para los repartos y los hilos de usuario.
- **Al ritmo del juego.** Con una partida en marcha (`fb_juego_activo`, la misma señal que usa el 885) se graba a **60 tramas/s**
  y se captura justo después de cada volcado, que es el que trae el cuadro nuevo. Así cada cuadro del juego sale una vez en el
  vídeo, con su tiempo. Sin partida, con el reloj, como antes.
- **Hasta 60 fps también a mano.** `captura fps 1..60`, y el botón de la aplicación Captura tiene 60.
- `captura estado` dice dónde se codifica: «codifica en 2 núcleos reservados» o «en el núcleo 0».

## Medido en QEMU

Mega Drive de prueba, 4 núcleos, grabando 8 s a 1920×1080:

| | la consola mientras se graba | la grabación |
|---|---|---|
| antes (885) | 37 cuadros/s | 28,7 tramas/s (tope 30, en el núcleo 0) |
| con el 886 | **47 cuadros/s** | **43,3 tramas/s**, en un núcleo reservado, 0 perdidas |

En QEMU sin aceleración la consola no llega a 60 ni grabando ni sin grabar. Lo que importa es que la grabación ya sigue a la
consola, y que la consola va más rápida mientras se graba. En el T480s debería dar 60 y 60: hay que comprobarlo allí.
`captura estado` dice el ritmo y las tramas perdidas.

## Pruebas

- `tests/prueba_grabar_60_886.py` (nueva). Con la consola en marcha:
  - graba a 60 tramas/s y codifica en núcleos reservados;
  - el MP4 es H.264 1920×1080, ffmpeg lo decodifica sin errores y los tiempos crecen.

  Dice también las tramas por segundo de la consola y de la grabación.
- `tests/prueba_grabacion_616.py` (la grabación de siempre, con sonido): bien.
- `prueba_nucleos_862.py` y `sbx-check-np` (por el cambio en las reservas de núcleo): bien.
- Compila en aarch64 con WERROR. `make ci-nucleo`, `github_check.py` y `make test-rapido`.
