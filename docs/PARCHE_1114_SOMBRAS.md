# SOMA_1114_SOMBRAS - sombras y velos mas baratos, con los mismos puntos

Lo que queda de pintar en idealo.es tras el 1113 son dos cosas que tienen casi todas las webs: sombras difuminadas y rellenos medio transparentes.

## Que cambia

- **Esquinas de las sombras** (`web_fondo.inc`): cada punto de una esquina difuminada sale de 16 rebanadas, y se calculaba otra vez en cada pintada y en cada tarjeta igual. Se guardan las ultimas 24
  siluetas (3 MB como mucho entre todas).
- **Lo que tapa la propia caja** ya no se calcula: la sombra de fuera solo se ve alrededor.
- **Mezclar dos colores** (`fb_blend_color`, tambien en el escritorio): rojo y azul en la misma cuenta. Y en un velo, si un punto es como el anterior, no se repite.

## Medido

Dos pantallas de idealo.es, sin SSE: de 49-58 ms a 25-34. Con este y el 1113, pintar idealo.es durante los primeros 7,6 s pasa de 3,5-4,7 s a 0,8-1,1. No cambia ningun punto: las 90 paginas de `tests/web` y 350 cajas al azar salen identicas a las del 1113.

## Pruebas

- `tests/test_mezcla_1114.c`: los 16,7 millones de casos de alfa, frente y fondo, contra la cuenta de antes; y un velo sobre filas con puntos repetidos.
- `tests/web/sombras_1114.html` (en `tests/test_motor_web_959.py`): cajas al azar con las esquinas guardadas y sin guardar (`BANCO_SOMBRA=0`).
