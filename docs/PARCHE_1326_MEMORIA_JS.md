# Parche 1326: la mitad de memoria para el JavaScript de las webs grandes, y un informe que dice en qué se va

<!-- SOMA_1326_MEMORIA_JS -->

Va encima del 1325. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Lo que se quedaba sin hacer falta

Con una herramienta nueva (`tools/banco_web/memoria_js.py`: quién pidió la memoria que sigue viva) se ha visto que lo que más ocupaba no eran los datos de la página, sino **el análisis de sus programas**: el árbol que se hace al leerlos y que, una vez traducido a instrucciones (1314), ya no sirve.

- **Cada función sujetaba a sus hermanas.** En el árbol, una función lleva detrás la que la sigue; quedarse con una era quedarse con el resto. Ahora se separa.
- **Los nombres para los avisos de error** (`a.b.c is not a function`, del 1324) sujetaban un trozo de árbol. Ahora se guarda dónde está escrito y se vuelve a leer si hace falta.
- **El guion principal de YouTube es una sola función de 10 MB que se llama una vez**, y su análisis (60 MB) se quedaba para siempre. Las funciones largas que se analizan al momento también se pueden soltar y volver a analizar.
- **El análisis va en trozos de memoria aparte**: al soltarlo se devuelven enteros, en vez de dejar huecos entre lo demás.
- **Una recogida de más cuando la página lleva un rato quieta** (unos doce segundos sin tocarla ni hacer casi nada), una sola vez: suelta lo de arrancar.

## Medidas

Webs grabadas, abiertas veintidós segundos, motor compilado para Linux en la máquina de la sesión:

| Web | JavaScript antes | ahora |
|---|---|---|
| youtube.com | 384 MB | 165 MB |
| xataka.com | 45 MB | 24 MB |

El Corte Inglés no para de moverse y ahí no llega a haber un rato quieto: lo vivo tras recoger baja, pero el informe varía mucho de una vez a otra. El tiempo de procesador no cambia. La memoria que se suelta la aprovecha el navegador para lo siguiente que abra; el proceso no se la devuelve al sistema.

## `navegador fluidez` dice por qué

Antes contaba los fotogramas y lo que tarda en contestar al ratón y al teclado. Ahora añade lo que cuenta el motor desde la última vez:

```
  JavaScript (por instrucciones): la tarea más larga 149 ms; de más de 16 ms: 32
  recoger memoria: 7 veces, 145 ms en total, la peor 34 ms; de 16 ms o más: 4
  estilos y colocar: la vez más larga 153 ms; de más de 16 ms: 26
  memoria: JavaScript 44 MB, fotos 16 MB y 18 KB sin descodificar (de 1)
```

Se usa igual: la primera vez empieza a medir, se navega un rato y la segunda da el informe. En el banco, `BANCO_MIDE=1`.

## `navegador js arbol` y `navegador js instrucciones`

Para saber si un fallo de una web es de la traducción a instrucciones había que reiniciar con `soma.jsinstr=off`. Ahora basta con `navegador js arbol` y volver a abrir la página; `navegador js instrucciones` vuelve a lo normal. No se guarda. Con esto y lo anterior quedan hechos los pasos A3 y B7 del guion.

## De paso

El lienzo leía hasta siete octetos más allá del nombre de una letra (`ctx.font`). Era una lectura sin consecuencias, de antiguo; la encontró ASan en idealo.es.

## Pruebas

Las páginas del 1314 y del 1324 se repiten soltando el análisis en cada recogida (`HL_SUELTA=1`), que es lo más duro para este cambio, y dan lo mismo. La huella de los árboles de 10.036 programas (`test_lexer_846`) es la misma de antes. test262 rápido y ASan en ocho webs grabadas, con lo soltado en cuarentena, sin novedad. Nada se ha medido en el T480s.

## Archivos protegidos

`src/core/web_r3_abi.h` (la orden nueva, `W3C_MEDIDAS`), `src/user/websvc.c` (contestarla) y `src/apps/web_page.c` (el texto). El autor dio permiso el 30 de diciembre de 2026.
