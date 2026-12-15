# Parche 808: con ventanas translúcidas, la ventana activa que se pinta sola no obliga a recomponer

Marcador: `SOMA_808_MEZCLA_JUSTA`. Cierra lo que dejó abierto el 803: con transparencia, cada vez que la ventana de arriba se pintaba
sola (al mover el ratón, la rueda, un cuadro de un juego), el latido siguiente recomponía el escritorio entero.

## Por qué el 803 lo necesitaba

La ventana activa translúcida se mezcla con lo de debajo en el propio búfer al volcar (`fb_tr`), y había dos fallos:

1. **Las esquinas:** se redondeaban sobre lo ya mezclado. El 807 lo arregló.
2. **Lo que se mezclaba:** de lo sucio, solo los puntos cuyo valor había cambiado desde la última mezcla, porque lo que no se repintó
   ya está mezclado. Un punto recién pintado que coincidiera por casualidad con lo ya mezclado se quedaba sin mezclar: diferencias de
   1 o 2 tonos, y con colores oscuros no es tan raro.

## Lo que cambia

- **Lista de lo recién pintado** (`fb_tr_fuerza`, en `fb.c`). Al volcar, esos puntos se mezclan siempre, y después lo sucio como
  antes. La lista no tiene solapes (al añadir un rectángulo se le restan los que ya están), así que cada punto se mezcla una vez. La
  zona del 807 usa la misma lista. Si no cabe (24 rectángulos), se dice y el latido siguiente es completo.
- **Quién apunta:**
  - la ventana de arriba al pintarse entera (`her_pinta_directa`): toda aplicación pinta su cuerpo entero, si no, ya se vería mal al
    recomponer;
  - Consolas: los trozos del 802 y el cuadro del juego, más su barra si se repintó (`md_app_pintado`).
- **El latido:** la regla del 803 («translúcida y se pintó sola, entonces latido completo») solo queda si la lista no cupo.
- **Un detalle de Consolas por trozos.** Con transparencia, el trozo de la rejilla y el del tirador de su barra se juntaban en uno.
  Ese trozo llegaba a la esquina de abajo, y por la regla del 804 la ventana se pintaba entera: 432 de 469 veces. Ahora no se juntan
  dos trozos si la unión tocaría una esquina que ninguno tocaba.

## Lo medido

QEMU, `make banco-escritorio`, ventanas al 85 % de opacidad, 20 s de ratón y rueda sobre Consolas (Archivos, Terminal y Calculadora
detrás), con la imagen del 807 y con este parche:

| | 807 | 808 |
|---|---:|---:|
| Núcleo 0 ocupado por el escritorio | 98,4 % | 85,0 % |
| Vueltas por segundo | 9 | 21 |
| Trabajo medio de cada vuelta | 101,9 ms | 40,4 ms |
| Recomposiciones enteras | 190 | 12 |
| Latidos solo de la barra | 0 | 161 |

Con transparencia y el ratón sin parar sobre la Juegoteca, el escritorio sigue ocupado: la rejilla no se puede mover sin repintarla
(lo que hay en el búfer ya está mezclado con lo de debajo), y mezclar cuesta al volcar. Pero ya no recompone todo detrás de cada
movimiento.

## Pruebas

- La misma medida con `--compara`: la pantalla es idéntica a la de un latido completo fuera de la barra.
- `escritorio zona comprueba` con transparencia: 16 zonas, 0 distintas.
- `tests/test_mezcla_808.py` y `tests/test_mdapp_372.c` (los trozos de Consolas: 0 distintos).
- `make pixeles-check` con las 33 aplicaciones.
