# Parche 1036: un cambio en una web larga ya no recoloca la página entera

<!-- SOMA_1036_RECOLOCA -->

## Qué pasaba

Con el 1034, un cambio de color se pinta sin más. Pero en cuanto algo cambiaba de tamaño o entraba un elemento nuevo se rehacían todas las cajas de la página. En una portada de periódico son entre 6 y 27 ms cada vez, y muchas webs lo hacen varias veces seguidas.

## Cómo va

Cada caja guarda su sitio respecto a la que la contiene. Si dentro de un elemento no ha cambiado nada, su caja sirve tal cual aunque se mueva entera.

1. Cada cambio del árbol o de los estilos marca su elemento y el camino hasta el principio de la página.
2. Al recolocar se rehacen las cajas del camino. Las demás se enganchan como estaban.
3. Al colocarlas, una caja que ya se colocó con el mismo ancho y el mismo alto se queda como quedó.

Se hace la página entera cuando cambia la ventana, llega un tipo de letra, cambian reglas de estilo que obligan a repasarlo todo o las cajas viejas ocupan demasiado. Lo repartido en columnas y el HTML metido en dibujos se rehacen siempre.

## Medidas

Un cambio de relleno en un elemento visible hacia la mitad de la página, en el banco. Milisegundos, dos pasadas:

| Web | Entera | Solo el trozo |
|---|---|---|
| rtve.es (11.061 nodos) | 26,9 · 22,2 | 6,5 · 8,0 |
| marca.com | 13,2 · 16,2 | 2,4 · 2,5 |
| elmundo.es | 10,3 · 8,2 | 1,6 · 2,6 |
| bbc.com | 7,2 · 6,2 | 1,4 · 2,0 |
| wikipedia.org | 5,7 · 5,0 | 3,0 · 3,4 |
| elcorteingles.es | 5,5 · 5,2 | 2,8 · 2,5 |

Incluye recalcular los estilos, que en rtve.es son 5 de esos 6,5–8 ms.

## Comprobado

- `BANCO_REPINTA=1` hace al lado la maquetación entera después de cada una parcial y compara todas las cajas, sus textos y, una de cada siete veces, tres pantallas punto por punto. En las diez webs grabadas, 396 veces y ninguna distinta.
- `tests/web/1036_recoloca.html` mete, quita, mueve y cambia elementos al azar: tablas, listas, flotantes, rejillas, columnas, árboles sombra, formularios y dibujos. Más de 160 semillas de 300 cambios cada una, sin diferencias al terminar. Cuatro quedan en `test_motor_web_959.py`.
- Así salieron también cuatro fallos que ya estaban antes, con la maquetación entera. Son los de la lista del `CHANGELOG`, y la prueba los mira.
- ASan y UBSan, limpios.

## Límites

- Una página con miles de cambios repartidos por todas partes gana poco: el camino a cada uno es casi toda la página.
