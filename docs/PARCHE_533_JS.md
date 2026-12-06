# Parche 533 — JavaScript más rápido en bucles, cuentas y llamadas

<!-- SOMA_533_JS -->

Punto 4 del plan de `docs/NAVEGADOR_ANALISIS_523.md`. Todo el cambio está en `src/apps/web_js_run.c`.

## Dónde se iba el tiempo

El intérprete recorre el árbol del programa. Con `callgrind`, en un bucle de cuentas y en una ordenación con función de
comparación, casi todo el tiempo se iba en tres cosas:

- **Buscar variables por nombre.** Cada `i`, `s` o `x` de un bucle se buscaba en la lista de variables del ámbito, en cada vuelta.
- **Hacer las cuentas con decimales de software.** El núcleo no usa la FPU. Por eso cada `i < n`, `i + 1` o `s % m` pasaba por
  rutinas de coma flotante de software que cuestan decenas de operaciones, aunque los números fueran enteros pequeños.
- **Preparar cada llamada.** Antes de entrar en cada llamada se borraba entero el hueco de sus variables y se añadían una a una
  (comprobando si ya estaban).

## El arreglo

- **Variables locales sin buscar.** Cada identificador del árbol recuerda en qué ámbito y en qué posición encontró su variable la
  última vez. Antes de usar ese dato se comprueba que el nombre sigue en esa posición, así que un acierto nunca da una variable
  equivocada. Si no acierta (otro ámbito, `with`, variable de fuera), se busca como siempre.
  Se usa al leer, al asignar, en `+=` y compañía, y en `++`/`--`.
- **Cuentas con enteros.** Cuando los dos operandos son enteros de valor absoluto menor que 2^30, `+ - * / %`, las comparaciones
  y las operaciones de bits se hacen con enteros. El resultado es exactamente el que daría la coma flotante.
  Los casos que dan `-0`, fracciones, `NaN` o infinitos siguen por el camino de siempre (`0 * -5`, `-6 % 3`, `7 / 2`, `1 / 0`).
- **Hojas sin rodeo.** Los operandos que son un número o una variable se evalúan sin pasar por el `switch` general.
- **Llamadas más baratas.** Al entrar en una función nueva se borra solo la cabecera del ámbito. Sus variables se colocan de una
  vez (la lista ya viene sin repetidos), y cada parámetro va directo a su hueco.

## Pruebas

Las cifras son operaciones de CPU contadas con `callgrind` en el anfitrión, con el mismo intérprete antes (parche 532) y después.
No dependen de la carga de la máquina.

| Programa | Antes | Ahora | |
|---|---|---|---|
| bucle de 3 M vueltas con `*`, `+`, `%` y 300 000 objetos (`b1.js`) | 7 569 M | 4 947 M | −35 % |
| bucle de 300 000 vueltas (`b2.js`) | 695 M | 469 M | −33 % |
| 20 000 objetos y `sort` con función de comparación (`b3.js`) | 599 M | 490 M | −18 % |
| banco mixto: bucle, objetos, cadenas, ordenar, JSON (`bench.js`) | 1 316 M | 905 M | −31 % |

En QEMU, con `bench.html` (dos pasadas de cada versión; el tiempo de QEMU varía bastante de una pasada a otra):

| Medida (ms) | 532 | 533 |
|---|---|---|
| bucle | 970 / 1268 | 716 / 487 |
| objetos | 282 / 378 | 217 / 216 |
| ordenar | 825 / 685 | 505 / 461 |
| total de las 7 medidas | 2725 / 2897 | 1814 / 1599 |

| Prueba | Resultado |
|---|---|
| React, Vue, Preact, Alpine, jQuery, lodash/dayjs/marked, Bootstrap, Bulma, Chart.js en QEMU | las 21 pruebas bien, con los mismos resultados que antes |
| `jsrun_host_274`: caso nuevo «aritmetica entera» (`-0`, `%` negativo, división exacta e inexacta, desplazamientos, límites de 2^30), comparado con Node | 43 casos OK |
| `test_web_js_183/185/186/187/187a/188`, `test_web_mutation_147`, `test_web_maquetar_352` | 107, 76, 139, 41, 24 y 151 casos OK; sin fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css): 55 bien, ninguna falla |
