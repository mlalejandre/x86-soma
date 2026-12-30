# Parche 1314: el JavaScript, traducido a instrucciones

<!-- SOMA_1314_INSTRUCCIONES -->

Va encima del 1313. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Etapa C del plan (y el paso A3). Hasta ahora el navegador ejecutaba el JavaScript recorriendo el árbol del programa, nodo a nodo. Ahora cada función se traduce, la primera vez que se la llama, a una
lista de instrucciones cortas, que es lo que se ejecuta.

## Qué se nota

Trabajo del procesador en los seis primeros segundos, con webs grabadas (el mismo motor, por el árbol y con instrucciones):

| Web | Por el árbol | Con instrucciones | |
|---|---|---|---|
| aemet.es | 2.723 ms | 1.830 ms | -33 % |
| bbc.com | 3.803 ms | 2.920 ms | -23 % |
| idealo.es | 3.611 ms | 2.834 ms | -22 % |
| youtube.com | 1.972 ms | 1.874 ms | -5 % |
| elmundo.es, marca.com | casi todo es pintar | | igual |

En las pruebas pequeñas, entre 1,2 y 6 veces más rápido según lo que se haga; los bucles, las cuentas, los `switch` y los `try` quedan ya a la altura de Chrome sin compilador o por delante.

## Cómo es

- **`web_js_bc_comp.inc`, el traductor.** Una máquina de registros: los parámetros y las variables que no usa ninguna función de dentro son registros, sin ámbito que buscar. Las que sí usa alguna siguen en
  un ámbito, como antes. Cuáles son se sabe mirando el texto de las funciones de dentro, que casi siempre están aún sin analizar.
- **`web_js_bc_maq.inc`, la máquina.** Instrucciones de 8 octetos. Llamar de una función traducida a otra no gasta pila de C ni copia los argumentos. Los `try` van en una tabla: solo hay un punto de
  recogida por entrada, y solo si hace falta.
- **Generadores y funciones `async`** también: el marco de su cuerpo se aparta mientras esperan y vuelve al reanudarse.
- **El árbol se suelta** en cuanto la función está traducida. Si la función deja de usarse, se suelta también lo traducido, y si se la vuelve a llamar se rehace (1123).
- **Lo que no se traduce** sigue por el árbol: las funciones con `with` o `eval` directo, el cuerpo de los módulos y el código suelto de los scripts. En las webs medidas, menos de una llamada de cada cien.
- La decisión es de la función y no cambia: el código de dentro recuerda en qué ámbito está cada variable.

`soma.jsinstr=off` al arrancar SOMA lo apaga entero. En el banco, `BANCO_JS=arbol`; `BANCO_MIDE=1` dice cuántas funciones y llamadas van de cada manera, `BANCO_JS_VUELCA=nombre` escribe las instrucciones
de una función y `BANCO_JS_NO=1` las que se quedan por el árbol.

## Lo que cambia para las webs

- `f(argumentos)` con una `f` que no es una función evalúa antes los argumentos, como manda la norma.
- `this` en una función corriente llamada con un número o un texto es su objeto (`f.call(5)`).
- El nombre de una expresión de función no se puede cambiar desde dentro.

## Comprobado

- `tests/web/1314/`: 800 programas al azar, 54 casos dirigidos de orden de evaluación, `arguments` y funciones con decenas de miles de variables, todos con lo que da Chrome, y además por el árbol.
- Fuera del repositorio, 14.000 programas al azar más contra Node: ninguno da distinto por las instrucciones y bien por el árbol.
- test262 entero: ninguna de las que pasaban deja de pasar. `test_motor_web_959` entero. Con ASan, UBSan y el recolector forzado cada pocas reservas.
- No está medido en el T480s.

## Arreglado de paso

- `i in lista` y `for (k in lista)` no veían un índice puesto con `Object.defineProperty(lista, '0', { get })`, ni los índices del prototipo. Lo del `for-in` venía del 1313.
- `[arguments] = [7]`, `for (arguments of x)` y `({ arguments = 4 } = {})` funcionan como en la norma, y un parámetro cambiado dentro de un patrón se ve en `arguments`.

## Archivos protegidos

Ninguno.
