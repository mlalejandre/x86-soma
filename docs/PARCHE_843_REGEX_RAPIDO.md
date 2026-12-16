# Parche 843: expresiones regulares sin buscar en vano, y banco de velocidad del motor JS

Marca: `SOMA_843_REGEX_RAPIDO`.

## Por dónde empezar

Es el primer parche de la tanda de velocidad del navegador. Antes de tocar nada, un banco de medida:
`tests/banco_js_843.c` (`make banco-js`).

- **Qué mide**:
  - lo que tarda en cargarse (analizar y ejecutar) cada biblioteca real: React, Vue, jQuery, lodash, Chart.js, marked,
    Bootstrap y Alpine;
  - 21 tareas típicas: bucles enteros y con decimales, objetos y clases, propiedades dinámicas, cadenas, arrays, JSON,
    regex, recursión, cierres, `Map`/`Set`, lodash, marked, crear DOM, `innerHTML`, jQuery, React y Vue.
- **Cómo se fía uno de él**:
  - cada tarea comprueba su resultado contra el de Node, así que una «mejora» que rompa algo sale como ERROR;
  - con `--guarda` y `--compara` se ve el antes y el después.

La primera medida señaló algo muy concreto: **marked** (Markdown a HTML) tardaba 862 ms en convertir 300 párrafos. Casi todo
ese tiempo se iba en el motor de expresiones regulares.

## El problema

`wre_exec` intentaba emparejar en **cada posición** del texto. Los analizadores (marked, y casi todos los de Markdown, plantillas
o código) avanzan probando `/^.../` sobre lo que queda del texto, una regla detrás de otra. Cada intento fallido recorría el resto
del texto entero, posición por posición. Eso es cuadrático.

## Lo que cambia (`src/apps/web_regex.c`)

- **Ancladas**: si todas las alternativas empiezan por `^` y no hay `/m`, solo se prueba en la posición 0 (o nada si se empieza
  más adelante).
- **Primer carácter**. Al compilar se calcula por encima el conjunto de bytes con los que puede empezar un emparejamiento:
  - qué entra: letras con y sin mayúsculas en `/i`, clases, `.`, grupos y alternativas, y repeticiones (si pueden faltar,
    también lo que sigue);
  - los bytes que no pueden empezar se saltan sin intentar;
  - el conjunto solo tiene bytes ASCII y bytes que abren un carácter UTF-8, así que saltar nunca cae en mitad de un
    carácter;
  - si algo puede emparejar vacío o no se sabe (referencias atrás), no hay conjunto y se busca como antes.
- **Sin cambios**: `/y` (pegajosa) se comporta como antes.

## Resultado (`make banco-js`, mejor de 3, anfitrión)

| | antes | después | |
|---|---:|---:|---|
| marked (300 párrafos) | 862 ms | 112 ms | ×7,7 |
| regex | 26,7 ms | 24,9 ms | ×1,07 |
| total del banco | 2795 ms | 2030 ms | ×1,38 |

El resto de tareas queda igual (ruido de ±5 %).

## Pruebas

- **`tests/test_regex_843.c` + `tests/gen_regex_843.py`**: 4000 expresiones regulares al azar contra V8. Se generan anclas,
  clases, grupos, alternativas, repeticiones perezosas, mirar delante y detrás, referencias atrás, y las banderas `i`, `m`, `s`,
  `u` e `y`, sobre textos con acentos y saltos de línea. Se compara exec con `lastIndex`, el recorrido con `/g`, `replace` y
  `test`. Las 3482 que V8 acepta dan lo mismo en SOMA, antes y después del cambio.
- **Las pruebas del motor JS** (`test_web_js_*`): siguen bien.
- **El banco** comprueba el resultado de cada tarea.
