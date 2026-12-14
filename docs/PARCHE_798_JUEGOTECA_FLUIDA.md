# Parche 798: la Juegoteca, sin repintar de más

Marcador: `SOMA_798_JUEGOTECA_FLUIDA`. Cuarto de la tanda de Consolas (795-798): el autor notaba que el equipo entero se
ralentizaba con la interfaz de los juegos abierta.

## Qué pasaba

La ventana de Consolas se pinta en el hilo del escritorio, que en el núcleo 0 es cooperativo: mientras pinta, nada más avanza en
ese núcleo. Midiendo la Juegoteca en el anfitrión con el catálogo entero (18.409 juegos), pintarla entera costaba unos 9 ms a
1100×760 y unos 20 ms a 1920×1080. Se pintaba entera con cada cosa: cuando el ratón pasa a otra tarjeta, en cada uno de los unos 15
pasos del desplazamiento suave de cada muesca de la rueda (hasta 270 ms de trabajo por muesca a 1920×1080)...

- **Las cajas de los juegos sin carátula** (728) son un dibujo vectorial con decenas de líneas y círculos suavizados, el título con
  sombra, el género y el año: más de la mitad del coste. Se redibujaban todas cada vez.
- **Las líneas suavizadas** (`fb_line_aa`, en fb.c) calculaban una raíz cuadrada (32 vueltas) en cada punto del rectángulo que
  rodea la línea, también en los que quedan lejos y no se pintan. En una diagonal, casi todos.
- **Mientras bajaban carátulas o una ROM**, la ventana se repintaba entera en cada latido del escritorio (cada 8 ms) durante medio
  segundo de cada segundo: unas 60 veces por segundo, solo para una barra de progreso.

## Lo que cambia

- **Las cajas, guardadas** (`pinta_caja_guardada` en `md_juegoteca.inc`). Cada caja se dibuja una vez en una imagen aparte
  (`fb_target_begin`) y después solo se copia. La caja es opaca y su dibujo no depende de dónde esté, así que sale igual punto a
  punto. Se guardan las 64 últimas usadas, cada una con su tamaño y su tema (claro u oscuro). Si no hay memoria, se dibuja como antes.
- **Las líneas suavizadas, sin raíces de más.** La raíz es entera, así que se sabe sin calcularla si un punto queda fuera de la línea
  o del todo dentro. Solo se calcula en el borde, y lo que queda lejos ni siquiera divide. Sale exactamente lo mismo (comprobado con
  20.000 líneas al azar: 3,8 millones de puntos pintados, ninguno distinto) y es unas **9 veces más rápido**. Esto vale para todo
  el escritorio: los iconos de las barras, los de Inicio, las gráficas...
- **El progreso de las descargas** repinta cuando avanza y cada medio segundo, no en cada latido.

Medido en el anfitrión (Xeon a 2,1 GHz, ocupado en las pruebas; las primitivas de prueba no son las del núcleo, así que solo
cuenta la proporción):

| | antes | ahora |
|---|---:|---:|
| Pintar la Juegoteca entera a 1920×1080 | 19,4 ms | 11,3 ms |
| Pintar la Juegoteca entera a 1100×760 | 9,1 ms | 5,1 ms |
| 3.000 líneas suavizadas (núcleo, `fb_line_aa`) | 170 ms | 19 ms |

## Pruebas

- `test_mdapp_372` (+6):
  - la segunda vez que se pinta, las cajas se copian (no se dibujan);
  - salen igual punto a punto que dibujándolas cada vez, a 1100×760 y a 1920×1080, con el desplazamiento a medias (tarjetas cortadas
    por arriba) y con tema claro;
  - con una ROM bajando, un segundo de latidos pide 2 repintados (antes, 62).
  La prueba enlaza ahora `tests/layhost/fbtarget.c` (dibujar en una imagen aparte).
- `fb_line_aa`: comparada con la de antes en 20.000 líneas al azar (grosor de 1 a 120/16 px, con puntos repetidos y fuera de la
  pantalla), punto a punto.
