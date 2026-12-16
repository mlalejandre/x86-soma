# Parche 846: el analizador de JavaScript lee los scripts un 30 % más rápido

Cuarto parche de la serie de velocidad del navegador. Marca: `SOMA_846_LEXER_RAPIDO`.

## Qué se ha medido

Al cargar una página, antes de ejecutar nada, el navegador analiza cada script. Con `make banco-js --solo carga` (cargar React,
Vue, jQuery, lodash, Chart.js, marked, Bootstrap y Alpine), el analizador léxico (`lex` en `src/apps/web_js_parse.c`) era el 31 %
del tiempo. Para cada operador recorría la lista de los 58 operadores; para cada nombre, las 38 palabras reservadas midiendo cada
una; cada carácter de una cadena se copiaba a un búfer uno a uno, y cada número pasaba por texto.

## Qué cambia (en `web_js_parse.c`)

- Clases de carácter por tabla (empieza nombre / sigue nombre), con exactamente las mismas clases que antes.
- Operadores agrupados por su primer carácter, en el mismo orden de la lista de siempre (así se elige el mismo); las palabras
  reservadas, por su primera letra y con su longitud ya calculada.
- Una cadena sin escapes ni saltos de línea (casi todas) se toma tal cual del texto; con escapes sigue el camino de siempre.
- Un entero decimal de hasta 15 cifras sin `_`, `.`, exponente ni `n` (casi todos los números) se convierte directamente: es exacto
  en un doble, igual que lo que daba pasar por texto.
- En el analizador sintáctico, las comprobaciones de operadores y nombres miran primero el primer carácter.
- **Arreglo**: en una plantilla con `${...}` que contiene otra plantilla, el texto guardado de una función de dentro (el que da
  `Function.prototype.toString`) se medía entre dos copias distintas del texto y su longitud salía de la diferencia de dos
  direcciones de memoria: podía leer fuera del texto. Ahora se restaura la posición del token anterior al salir de la plantilla.

## Resultados

Cargar las 8 bibliotecas del banco: 1246 → 867 millones de instrucciones (−30 %). En tiempo, ×1,2–1,5 en las bibliotecas grandes
(Vue, jQuery, lodash), y también ganan las tareas que analizan código o JSON con frecuencia (marked ×1,38, cadenas ×1,38).

## Por qué no cambia nada

- `tests/test_lexer_846.c` (en `make test`) analiza 10 036 programas (casos escritos a mano con todo el léxico, sopas de tokens,
  números y cadenas al azar con semilla fija; la mitad con errores de sintaxis) y resume cada árbol en una huella: tipos,
  operadores, banderas, líneas, cadenas, números, variables y texto de cada función, y los mensajes de error. La huella esperada es
  la del analizador de antes del parche (con el arreglo de plantillas aplicado).
- Durante el desarrollo se compararon los árboles de 296 bibliotecas reales (21 MB de JavaScript): idénticos. Las únicas
  diferencias con el analizador sin arreglar eran las longitudes basura del caso de las plantillas.
