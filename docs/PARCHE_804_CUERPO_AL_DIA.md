# Parche 804: al recomponer, la ventana de arriba que ya está al día no se vuelve a pintar

Marcador: `SOMA_804_CUERPO_AL_DIA`. Sigue la línea del 801 al 803 y vale para cualquier ventana que tenga versión y copia de
cuerpo (Terminal, Archivos, Consolas, Ajustes, PDF, Notas y el resto), no solo para la Juegoteca.

## Qué pasaba

Cuando algo obliga a recomponer el escritorio entero (otra ventana que cambia detrás, un latido completo, abrir o cerrar algo), se
dibuja todo otra vez: el fondo, las sombras, los marcos y el cuerpo de cada ventana. Las de detrás que no cambiaron ya se ponían
de su copia (`her_bc`, del 519). Pero la de arriba casi nunca tenía la copia al día: se pinta sola entre latido y latido (con el
ratón, sus tics) y la copia solo se guardaba al recomponer. Así que en cada recomposición se volvía a pintar entera, aunque lo que
había en pantalla era justo eso. Con Consolas delante, eran 24 de los 53 ms de cada recomposición en QEMU.

## Lo que hace

- **Vigilar el cuerpo** (`fb_vigila`, en `fb.c`). Cuando la ventana de arriba se pinta entera, sola o en la recomposición, queda
  «al día» con su versión. Desde entonces, `fb_damage` cuenta cada dibujo que cae en su cuerpo, también de otro hilo. No cuentan
  el puntero (va en su capa, solo pide volver a volcar) ni las esquinas redondeadas que pone el volcado.
- **Las esquinas, aparte.** El volcado redondea en el propio búfer las dos esquinas de abajo de la ventana activa (`fb_cguard`).
  Al quedar al día se guardan esos 12×12 puntos tal como los pintó la aplicación.
- **Al recomponer:** si nada dibujó en su cuerpo y su versión, su sitio, su tamaño, el tema y la letra son los mismos, lo que hay
  en pantalla pasa a ser su copia, con las esquinas guardadas, y la recomposición la pone sin pintarla. Si no, se pinta como
  siempre. Nunca con transparencia ni mientras se recoge su texto para la accesibilidad.
- **Consolas por trozos (802)** sigue al día tras cada trozo, porque los trozos ya no tocan las esquinas de abajo: si tocaran
  una, se pinta entera. Del tirador de la barra se repinta solo donde estaba y donde está. Antes era la barra entera, que llegaba
  a la esquina.
- **`escritorio cuerpo [on|off|comprueba|reinicia]`:** cuántas recomposiciones pusieron la ventana de arriba de la pantalla y
  cuántas la pintaron. Con `comprueba`, después de cada una se recompone otra vez pintándola y se comparan las dos punto a punto.
  `make banco-escritorio` lo enseña al acabar.

## Lo medido

`make banco-escritorio` en QEMU, con la Juegoteca delante y 30 s de ratón y rueda, con `escritorio cuerpo off` y `on`:

| | sin el 804 | con el 804 |
|---|---:|---:|
| Recomponer el escritorio entero | 56,6 ms de media (peor 79,6) | 32,1 ms (peor 47,2) |
| Vueltas de más de 50 ms | 50 | 6 |
| Vuelta más larga | 97 ms | 63 ms |
| Núcleo 0 ocupado por el escritorio | 40,4 % | 36,4 % |

## Pruebas

- `make banco-escritorio BANCO_ARGS="--compara --antes 'escritorio cuerpo comprueba' --antes 'megadrive parcial comprueba'"`:
  36 recomposiciones con la ventana de la pantalla, 0 distintas; 623 repintados de Consolas por trozos, 0 distintos; y la pantalla
  final, idéntica a la de un latido completo.
- `tests/test_cuerpo_804.py`: las reglas que lo hacen seguro.
- `tests/test_mdapp_372.c`: los trozos de Consolas, otra vez 0 distintos.
- `make pixeles-check` con las 33 aplicaciones.
