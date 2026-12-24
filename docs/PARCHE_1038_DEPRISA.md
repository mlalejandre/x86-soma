# Parche 1038: las webs cargan con entre un 10 y un 55 % menos de trabajo

<!-- SOMA_1038_DEPRISA -->

## Qué pasaba

En las webs pesadas, lo que más tarda en SOMA no es la red: es ejecutar su JavaScript y calcular sus estilos. Se ha medido en qué se va ese tiempo con las webs grabadas del banco y con seis bibliotecas de las que usa casi todo el mundo.

## Medidas

Milisegundos de procesador hasta que la página da por acabada la carga. Mediana de siete pasadas, alternando el motor de antes y el de ahora:

| Web | Antes | Ahora | |
|---|---|---|---|
| rtve.es | 1.562 | 709 | −55 % |
| elcorteingles.es | 9.996 | 7.608 | −24 % |
| github.com | 887 | 685 | −23 % |
| elmundo.es | 1.286 | 1.008 | −22 % |
| marca.com | 1.714 | 1.359 | −21 % |
| bbc.com | 2.822 | 2.239 | −21 % |
| aemet.es | 2.849 | 2.353 | −17 % |
| wikipedia.org | 288 | 259 | −10 % |
| youtube.com (portada) | 1.141 | 1.054 | −8 % |

JavaScript suelto, en millones de instrucciones: React 2.076 → 1.555, Vue 1.088 → 815, acorn 3.366 → 2.473, lodash 3.990 → 2.776, jQuery 618 → 468, un guion ofuscado 1.559 → 1.087.

Son medidas en el banco, en una máquina de dos núcleos. En el T480s la proporción debería ser parecida, pero no está medida allí.

## Cómo va

**El intérprete** (`web_js_run.c`)

1. Cada `o.nombre` del programa recordaba dónde estaba la propiedad solo si el objeto compartía forma con otros. Ahora recuerda también el sitio en los objetos que tienen la suya propia, y comprueba el nombre. En elcorteingles.es eran 14 millones de búsquedas por carga.
2. `o["nombre"]` se trata como `o.nombre`.
3. `{ a, b }` y `this.x = v` pasan de una forma a la siguiente sin buscarla.
4. Las funciones corrientes (sin `arguments`, sin generadores, sin valores por defecto) van por un camino corto, y cada nodo se despacha con un salto por tabla.
5. Las cuentas se hacen con las instrucciones del procesador en el sitio, en vez de llamar a una función por suma. Solo en el proceso del navegador: el núcleo sigue sin usarlas.
6. Con mucha memoria libre se espera algo más entre recogidas.

**Los estilos** (`web_incr.inc`)

1. Una clase, un `id` o un atributo que cambia en un elemento con mucho dentro solo marca a los descendientes que pueden ser lo elegido por alguna regla que lo nombra.
2. Al entrar o salir un elemento solo se marcan los hermanos a los que les puede cambiar algo: los de `+`, `~`, `:first-child`, `:nth-child` y parecidos.
3. Un tipo de letra que llega solo cambia con qué cara se escribe.
4. Si la página usa contadores, se rehacen los que cuentan o los muestran, no todos.
5. Marcar casillas, elegir opciones o cambiar un enlace desde un guion marca a quien depende de ello.
6. Las variables de CSS se buscan una vez por rama, y las listas de tipos de letra una vez por lista.

## Comprobado

- `tests/web/1038_deprisa.html`: 1.089 comprobaciones de lo que podía cambiar con los atajos. En SOMA (QEMU) da lo mismo que en el banco.
- Todos los operadores con 99 números especiales cruzados (585.000 resultados): los mismos bits que antes.
- `tests/web/1038_hermanos.html`: 90 reglas y 60 tandas de cambios al azar por semilla. Con 110 semillas, la pasada corta de estilos da siempre lo mismo que la entera. Quitando a propósito el aviso a los hermanos, la prueba lo caza.
- En nueve de las webs grabadas, la pasada corta comparada con la entera después de cada cambio: ninguna diferencia.
- ASan y UBSan, limpios en las páginas del parche.

## Límites

- En elcorteingles.es casi un tercio del tiempo se va en un guion contra robots que calcula sumas de comprobación. No hay atajo para eso.
- Sigue siendo un intérprete: con mucho JavaScript, Chrome es varias veces más rápido.
