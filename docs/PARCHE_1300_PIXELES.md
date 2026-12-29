# Parche 1300: rellenar, mezclar, escalar y desenfocar sin divisiones por punto

<!-- SOMA_1300_PIXELES -->

Va encima del 1299. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## Qué pasaba

Casi todo lo que cuesta dibujar una web son unas pocas cuentas repetidas en cada punto, y estaban llenas de divisiones:

- **Escalar una imagen**, la primera vez que se ve cada foto y un `<canvas>` en cada cambio: entre una y nueve divisiones de 64 bits por punto solo para saber qué columnas mirar, que son las mismas en todas las filas.
- **Mezclar** un color medio transparente: tres divisiones por punto. **Un dibujo girado o ampliado**: otras tres, y se miraban también los puntos que caen fuera de él.
- **Desenfocar** (sombras, `filter`, `backdrop-filter`): cada color por separado, saltando por la memoria.
- **Un lienzo que cambia** se escalaba entero dos veces por cuadro: una para saber si había cambiado y otra para pintarlo.

## Qué cambia

Las cuentas van en `src/apps/web_px.h`: dos colores en cada multiplicación y ninguna división cuando lo que hay debajo es opaco, que es casi siempre. Además:

- Las columnas de una imagen escalada se calculan una vez por imagen.
- Un rectángulo relleno calcula su primera fila y repite; un degradado recto avanza sumando.
- De un dibujo girado se mira solo el tramo de cada fila que cae dentro.
- El desenfoque trabaja de ocho en ocho filas, y los trozos lisos no se vuelven a calcular.
- Para saber si un lienzo ha cambiado basta el número de su último dibujo.

**El resultado es el mismo, punto por punto.**

## Medidas

Milisegundos de procesador por cuadro, en el banco y sin SSE, como en el equipo:

| | Antes | Ahora |
|---|---|---|
| Diálogo sobre fondo desenfocado: pintar | 43 | 19 |
| `filter: drop-shadow` en una tarjeta: pintar | 11 | 6 |
| Barras con sombra y degradado en un lienzo | 28 | 11 |
| Texto en un lienzo | 13 | 9 |
| Lienzo de 1400 x 1400: ponerlo en la página | 37 | 16 |

**Falta verlo en el T480s.**

## Pruebas

- `tests/test_pixeles_1300.c`: las cuentas nuevas contra las de siempre: todas las mezclas posibles de un canal, todos los promedios, cuatro millones de puntos entre cuatro y miles de filas desenfocadas.
- Las 188 páginas de `tests/web`, fotografiadas con el motor de antes y con el nuevo (1280 x 3000): iguales punto por punto; una tiene una animación y sale en otro instante. De catorce webs grabadas, once iguales; las otras tres también cambian solas entre dos cargas del mismo motor.
- Las 461 comprobaciones del navegador, bien. Con los comprobadores de memoria, sin avisos.

## Archivos protegidos

No toca ninguno.
