# Parche 1335: con la web ampliada con los dedos, las cabeceras fijas ya no tapan la pantalla

<!-- SOMA_1335_FIJOS -->

Va encima del 1334. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Remata la pinza del 1334. Lo que una página deja fijo en la ventana (la cabecera, un pie, un aviso) se ampliaba pegado a la esquina: al 300 %, una cabecera de 60 puntos tapaba 180 de la pantalla, siempre, y solo se veía su tercio izquierdo.

## Qué cambia

Ahora se porta como en una tableta:

- Al ampliar, la cabecera fija se amplía con lo demás y **se queda atrás al bajar** por la página, así que lo que se está mirando se ve entero.
- Al volver hacia arriba, **vuelve en cuanto se llega al borde**. Lo mismo hacia los lados y con lo que va fijo abajo: aparece al empujar hacia abajo.
- Lo pegajoso (`position: sticky`) de la página hace lo mismo.
- Sin ampliar con los dedos no cambia nada.

## Cómo va por dentro

Con la página ampliada hay dos ventanas: la que se ve y la de colocar, que es tantas veces más grande como la ampliación (parche 1334). Lo fijo va con la de colocar. Esa ventana solo se mueve cuando la que se ve la empuja por un borde.

- `struct wlay` (`web_layout.h`) guarda dónde empieza la ventana de colocar (`lvx`, `lvy`) y el tamaño de la que se ve. `vent_col` la pone al día con el desplazamiento de ahora, y es lo que usan pintar, buscar lo que hay bajo un punto y las medidas que piden los scripts. `vent_pega` da los límites para lo pegajoso.
- Una colocación nueva hereda la ventana de la anterior (`lv_pon` en `web_page.c`), y al cambiar la ampliación se queda en el mismo sitio de la página.
- Con la página ampliada no se usan las dos capas del parche 525: lo fijo ya no está quieto en la ventana, así que cada fotograma es la vista exacta.

## Lo que queda

- Con la página ampliada y algo fijo, desplazar depende de que el motor pinte cada cuadro. En webs pesadas se nota menos fino que sin ampliar.
- Lo pegajoso hacia los lados (la primera columna de una tabla) sigue pegándose a la ventana que se ve.
- Los scripts que colocan cosas con medidas en píxeles siguen equivocándose con la página ampliada (ver el 1334).

## Pruebas

- `tests/test_motor_web_959.py 1335` (`tests/web/1335`): una cabecera fija, un pie fijo y un pegajoso al 200 %, por una serie de desplazamientos. Se comprueba dónde dice la página que están, qué hay bajo dos puntos de la ventana y, en dos capturas, que se pintan ahí. Y que al volver al 100 % todo queda como antes.
- `tests/prueba_pinza_1334.py`, en QEMU, sigue bien.

No se ha probado con una pantalla táctil de verdad.

## Archivos protegidos

`src/apps/web_page.c` (heredar la ventana de colocar) y `src/user/websvc.c` (una condición: sin capas con la página ampliada). El autor dio permiso el 30 de diciembre de 2026.
