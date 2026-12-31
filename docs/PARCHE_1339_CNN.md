# Parche 1339: la web que se quedaba 30 segundos parada, y estilos más rápidos en las webs grandes

<!-- SOMA_1339_CNN -->

Va encima del 1338. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Primer fruto del paso 2 de la línea de trabajo: cien webs nuevas por el banco. Lo que apareció no fue un error que se repite, sino una web (cnn.com) que dejaba la página **30 segundos sin contestar**, cinco de cada seis veces.

## Qué pasaba

La cabecera de cnn.com esconde opciones del menú de una en una hasta que caben: «mientras no quepa, esconde otra y vuelve a medir». El motor tenía un tope: si una misma tarea llevaba 3 segundos recolocando, dejaba de recolocar y **contestaba las medidas de antes**. Desde ahí el ancho no bajaba nunca, el script daba vueltas sin fin, y solo acababa al cortarlo el límite de 30 segundos por script.

El tope era del parche 976 y pretendía lo contrario: que una página no se atascara midiendo.

## Qué cambia

**1. Una medida es siempre la de ahora.** Ya no hay tope al recolocar. El límite general de 30 segundos por script sigue.

**2. Lo que hacía falta para llegar a esos 3 segundos.** En una web con muchas reglas, cada cambio pequeño rehacía los estilos de la página entera (140 ms). Tres causas, y las tres son de cualquier web grande:

- **Tablas con tope fijo.** Se apuntaba de qué depende cada regla en tablas de 400 `:has()` y 700 reglas entre hermanos. cnn.com tiene 1.237 y 2.229. En cuanto una no cabía, se rehacía todo cada vez. Ahora las tablas crecen.
- **Reglas que se daban por imposibles**: un `:has()` dentro de otro, y `:nth-child(2 of .algo)`. Ahora se siguen como las demás.
- **Marcar de más.** Meter un `<script>` en `<body>` marcaba toda la página, porque `.tarjeta > div:first-child` *podría* tocar a cualquier `div`. Ahora se mira también lo que la regla pide por encima (`.tarjeta`), y los atributos.

**3. Evaluar de más.** Con mil `:has()`, cualquier atributo `data-loquesea` que pusiera un script evaluaba cientos, dos veces cada uno, por culpa de un filtro muy basto. Ahora se confirma el nombre antes.

## Medido

| cnn.com, 6 segundos | Antes | Ahora |
|---|---|---|
| Tarea más larga | 30.001 ms (5 de cada 6 veces) | 1.480 ms |
| Procesador | 35 s; 8,5 s cuando no se atascaba | 4,2 s |
| Elementos rehechos al meter y quitar 20 cosas en `<body>` (página de prueba) | 186.000 | 4.600 |

En 99 webs grabadas, 4 segundos cada una, una sola vez: 136,0 s de procesador antes, 127,3 s ahora (un 6 % menos). Bajan de forma clara as, mundodeportivo, genbeta, directoalpaladar, xataka, lidl, filmaffinity, eldiario y elpais, entre un 12 y un 21 %. En rtve sube unos 50 ms sobre 800, porque apuntar más reglas también cuesta.

## Lo que han dicho las cien webs

- **17 no se pueden usar para probar**: contestan con una comprobación contra robots, un acceso denegado o un error. Se quedan fuera y no se vuelven a tocar.
- **En las 83 restantes no hay ningún error de JavaScript que se repita y sea del motor.** Los que se repiten son peticiones que no están en la grabación.
- **Ninguna caída.**

Queda mirar cómo se ven una por una. Ya hay una apuntada: el aviso de spiegel.de sale oscurecido, como si estuviera debajo de su propio fondo.

## Herramientas

- **`tools/banco_web/repetidos.py`**: pasa muchas webs grabadas de una vez y cuenta en cuántas sale cada error.
- El uso al azar (`desgaste.py`) hace ahora también pinzas, zoom de Ctrl + y scripts que miden y desplazan.

## Pruebas

- `tests/test_motor_web_959.py 1339` (`tests/web/1339`). Un script que mide durante 3,5 segundos seguidos: el motor de antes daba 304.739 medidas viejas, ahora ninguna. Y cambios al azar sobre una página con 3.300 reglas de estas, comprobando tras cada uno que rehacer solo lo que toca da lo mismo que rehacerlo todo.
- Se ha comprobado que la prueba sirve: rompiendo a propósito cada una de las cuatro partes nuevas, falla.
- El mismo comprobador en diez webs (cnn, lidl, hola, abc, bbva, vodafone, as, theguardian, elpais, getbootstrap): 0 diferencias.
- ASan en las pruebas, en cnn.com y en dos tandas de uso al azar sobre 118 webs: sin errores.

## Archivos protegidos

`src/apps/web_page.c` (quitar el tope al recolocar). El autor dio permiso el 30 de diciembre de 2026.
