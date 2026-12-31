# Parche 1340: avisos tapados por su propio fondo, webs que enseñaban sus scripts, lichess descolocada y medir gratis

<!-- SOMA_1340_ENCIMA -->

Va encima del 1339. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Las 82 webs nuevas que se pueden probar, miradas **una por una**. Casi todas se ven como en Chrome. Las que no, tenían cada una un fallo distinto, y todos son de uso corriente, no de esa web.

## Qué se veía mal

**1. El aviso de cookies, debajo de su propio fondo oscuro** (spiegel.de). El motor reserva los números de orden más altos para lo que va por encima de toda la página (los `<dialog>` y los `popover`). Muchos avisos de cookies usan justo ese número, `z-index: 2147483647`, y se confundían con uno. Ahora el orden de la página y el de lo que va por encima no se tocan, y también se puede animar un `z-index` grande (se cortaba en 32.000).

**2. La página enseñaba sus scripts y sus hojas de estilo como texto** (atrapalo.com). Empieza su hoja con `* { all: unset; display: revert }`, un «reset» muy extendido. `revert` es «lo que diría el navegador», y para un `<script>` eso es no verse. Se trataba como «quítalo». Ahora `revert` vuelve a lo del navegador en cualquier propiedad, y `revert-layer` a la capa de debajo. De paso, `all: revert` y `all: inherit` no se reconocían si había un espacio detrás de los dos puntos.

**3. Todo amontonado a la izquierda** (lichess.org). `grid-template-areas: ". .main. ."` son cinco casillas: el CSS comprimido pega los puntos a los nombres. Se leían tres.

## Qué iba mal sin verse

**4. Un selector sin cerrar daba error.** `querySelectorAll('[a]:not([b="c"]')`, con un paréntesis de menos, vale en Chrome: lo que queda abierto al final se da por cerrado. En vodafone.es hacía fallar un script.

**5. Medir muchas cajas seguidas.** En vodafone.es, `getBoundingClientRect` costaba 2 ms por elemento. Tres causas juntas:

- El reloj de las animaciones avanzaba **dentro** de un script: cada medida recalculaba lo que se estuviera moviendo. En Chrome solo avanza entre un cuadro y otro. Ahora se mira una vez por tarea.
- Que cambiase el estilo de **cualquier** cosa de la página obligaba a preparar de nuevo **todos** los dibujos SVG. Ahora, solo si cambia algo de dentro de un dibujo.
- Buscar un icono por su nombre recorría el almacén entero (2.300 piezas) por cada `<use>`. Ahora hay una tabla.

## Medido

| | Antes | Ahora |
|---|---|---|
| Medir los 5.735 elementos de vodafone.es | 12 s, calculado (en 3 s daba tiempo a 1.456) | 88 ms |
| Página de prueba con 1.500 iconos y algo que se mueve | 70 medidas en 15 s | 9.019 en 0,33 s |

En 98 webs grabadas, 4 segundos cada una, una sola vez: 125,5 s de procesador antes y 124,7 s ahora, es decir, igual. Solo cambia con claridad atrapalo.com (1.326 a 990 ms), que ya no coloca sus scripts como texto.

## Pruebas

- `tests/test_motor_web_959.py 1340` (`tests/web/1340`). El orden, `revert`, la rejilla y los selectores se han comparado con lo que contesta Chrome a las mismas páginas: igual, salvo que aquí los márgenes se redondean a píxeles enteros.
- `BANCO_SVG=1` avisa ahora también de los dibujos que se dan por buenos sin serlo («viejos»): 0 en las 82 webs. Quitando a propósito los avisos de cambio, los detecta.
- ASan en las pruebas y en vodafone, atrapalo, lichess, spiegel, laliga y elpais: sin errores.

## Lo que queda apuntado

- lichess.org, un.org y vodafone.es contestan ya a Chrome con una comprobación contra robots o un acceso denegado, y medium.com también a SOMA: no se vuelven a visitar. Lo de arriba está hecho con las copias normales que ya había.
- Los errores de React de laliga.com (418 y 425) también salen en Chrome: son de la web.

## Archivos protegidos

`src/apps/web_page.c` (mirar las animaciones una vez por tarea). El autor dio permiso el 30 de diciembre de 2026.
