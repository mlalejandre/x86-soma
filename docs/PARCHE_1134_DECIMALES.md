# SOMA_1134_DECIMALES - renglones partidos por el mismo sitio que en Chrome

A veces un texto se partía una palabra antes que en Chrome, y la caja salía un renglón más alta. La causa eran los redondeos: SOMA medía cada palabra y cada caja en puntos enteros, y los decimales que se
perdían en cada una se sumaban a lo largo del renglón.

- Las palabras y los blancos se suman ahora en 1/64 de punto, y cada caja guarda lo que su ancho exacto se aparta del entero (`cq`): los porcentajes, las cajas flexibles y las rejillas (`1fr` de 1000 entre 3 son 333,33).
- Un texto ya no se parte por menos de medio punto cuando su caja mide justo lo que el propio texto pidió.
- Las cajas se siguen dibujando en puntos enteros.

Mirando páginas para comprobarlo salieron tres fallos más, ya arreglados:

- **Texto justificado.** Los blancos de alrededor de una negrita o de un enlace no contaban: el hueco se repartía entre los demás, el fondo del enlace se quedaba en su sitio de antes, y un renglón con un icono no se justificaba.
- **Medir un trozo de texto desde JavaScript** (`Range.getClientRects` y `getBoundingClientRect`). Si el trozo empezaba y acababa dentro de un mismo texto, se le sumaba **todo lo que venía detrás en la página**. Lo usan los
  editores, los globos de ayuda y las webs que recortan titulares.
- El blanco de los extremos de un texto cuenta en esa medida, como en Chrome.

## Medidas

Con 5.357 cajas al azar (flexibles, rejillas, tablas, flotantes y renglones; semillas que no se usaron para hacer el arreglo), comparadas con Chrome:

| | Antes | Ahora |
|---|---|---|
| Con distinto número de renglones | 93 | 69 |
| Con el mismo ancho y alto, al punto | 2.760 | 2.944 |

De las 6.420 con las que se trabajó, si además las letras tienen un tamaño entero, las de distinto número de renglones pasan de 79 a 29.

## Lo que queda

- El tamaño de letra sigue siendo entero: `.9rem` son 14 puntos y no 14,4. Es la causa de la mayoría de las que quedan.
- Los anchos escritos con decimales en puntos (`width: 101.25px`) y las columnas de las tablas se redondean.
- `getClientRects` de un enlace partido en dos renglones da un solo rectángulo que los abarca, y Chrome da dos.

## Pruebas

`tests/web/1134`: `renglones` (240 filas de cajas al azar: 1.086 de los 1.092 textos con los mismos renglones que Chrome; los otros 6 no se comprueban), `justos` (textos que caben por menos de un punto; al centro, a la derecha y
justificado) y `justos2` (justificado con fondos, rellenos y cajas en el renglón). Las pruebas del motor, bien; recolocar solo un trozo, igual que entero (5 páginas al azar); el repintado de 11 webs grabadas, sin un punto distinto. Visto en QEMU.
Con la semilla 6 de `1036_recoloca.html` hay un punto que no se repinta bien; ya pasaba con el 1130.

Archivos: `web_layout.c/.h`, `web_flex.inc`, `web_sel.inc`, `web_js_edita.js`. No toca archivos protegidos.
