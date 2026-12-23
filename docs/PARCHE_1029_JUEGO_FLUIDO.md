# Parche 1029: se puede jugar mientras el navegador trabaja detrás

<!-- SOMA_1029_JUEGO_FLUIDO -->

El autor: «cuando estoy usando esta herramienta no puedo jugar con los emuladores, y un ThinkPad debería tener potencia de sobra». Tenía razón:
no faltaban núcleos.

## La causa

El juego se emula en su núcleo y el navegador trabaja en el suyo (871), pero las dos ventanas las pinta el escritorio en el núcleo 0. Cada
decenas de milisegundos, el escritorio mira si ha cambiado algo y, si es así, recompone la pantalla. De casi todas las ventanas guarda una
copia; del navegador no, porque ocuparía mucho. Con una página que se mueve, o con SOMA moviendo su puntero, el navegador cambiaba siempre: el
escritorio lo dibujaba entero una y otra vez, y mientras no podía enseñar los cuadros del juego.

## El arreglo

- `hz_lq_ver` (`gui_latido.c`) decide con qué versión cuenta cada ventana. La que está tapada del todo por otra opaca no cuenta: lo que cambie
  dentro no se ve. El navegador que asoma por detrás cuenta como mucho 10 veces por segundo, y 2 si delante se está jugando.
- Jugando, el borde del navegador de detrás ya no lleva el destello de «cargando», que obligaba a volcar la pantalla 30 veces por segundo.

## Medidas

QEMU con 4 núcleos, un juego de Mega Drive y una página con 120 recuadros que cambian de color 30 veces por segundo, sin nada más en marcha:

| | Antes | Después |
|---|---:|---:|
| Cuadros del juego en pantalla, por segundo | 28 | 41 |
| Veces que se dibuja el navegador en unos 20 s | 210 | 39 |
| Vueltas del escritorio de más de 50 ms | 30 | 8 |

El mismo juego sin navegador daba entre 40 y 50 según la vez.

## Pruebas

- `tests/test_latido_1029.py` (en `make test`): cuándo cuenta cada ventana.
- `tests/prueba_juego_fondo_1029.py`: la medida de arriba. Tarda unos minutos y se lanza a mano.

## Qué falta

Probarlo en el ThinkPad con SOMA navegando de verdad: aquí se ha medido con una página animada, que es la misma carga para el escritorio. Si aún va
a tirones, `escritorio medir` y `megadrive medir` antes y después de jugar un rato dicen quién se lleva el tiempo.

Hace falta compilar (`make`). `docs/INDICE.md` no va en este parche: se rehace con `python3 tools/indice_docs.py`.
