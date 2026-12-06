# Parche 524 — `s += x` deja de ser cuadrático

<!-- SOMA_524_CADENAS -->

Punto 2 del plan de `docs/NAVEGADOR_ANALISIS_523.md`.

## El fallo

Cada `s += x` copiaba la cadena entera en una nueva. En un bucle que va alargando `s` (montar HTML, CSV, JSON a mano, el
código que generan los empaquetadores...) eso es cuadrático: 50 000 vueltas de un carácter tardaban **5,5 s** en el anfitrión
(Chrome: 3 ms), y en QEMU mucho más.

## El arreglo (src/apps/web_js_run.c)

- Una cadena puede tener sitio de sobra detrás (`cap`) y una marca `solo`: «la tiene una sola variable y nadie la ha leído desde
  que se creó».
- `s += x;` y `s = s + x;` como sentencia, con `s` una variable local (de función o de bloque) que vale una cadena: si la cadena
  es `solo` y le queda sitio, `x` se escribe detrás y no se copia nada; si no, se crea una nueva con el doble de sitio y queda
  marcada `solo`.
- Cualquier lectura de la variable (pasarla a una función, guardarla en un array o un objeto, una clausura, `t = s`, `return s`)
  quita la marca, y la copia por vuelta de un `for (let ...)` también: la cadena que otro tiene **nunca** se cambia.
- Lo demás (variables globales, `with`, constantes, `s` que no es cadena, parejas suplentes partidas) sigue por el camino de
  siempre.

| | antes | después |
|---|---|---|
| 50 000 `s += carácter` en una función (anfitrión) | 5496 ms | 13 ms |
| 50 000 `s += '<li>' + i + '</li>'` en una función (anfitrión) | — | 54 ms |
| Banco del navegador en QEMU (`bench.html`, prueba `cadenas`, 30 000 caracteres) | 1762 ms | 152 ms |
| Banco del navegador en QEMU (`bench.html`, prueba `html`: se arma el HTML con `+=` y se asigna a `innerHTML`) | 1272 ms | 51 ms |
| Banco del navegador en QEMU (`bench.html`, las 7 pruebas) | 5477 ms | 2776 ms |

Las variables globales de un script (fuera de toda función) no se aceleran todavía: esas son propiedades del objeto `window` y
cualquier código puede leerlas sin pasar por la variable.

## Pruebas

| Prueba | Resultado |
|---|---|
| `jsrun_host_274`: 10 casos de alias (copia en otra variable, en un array, en una clausura, `for (let ...)`, `s += s`, el lado derecho reasigna `s`, clave de objeto, objetos con `toString`, números y `null`, pareja suplente partida), comparados con Node, y el tiempo de 50 000 vueltas | 40 casos OK |
| Pruebas del motor de JavaScript (`test_web_js_*`, `test_web_dom_146`, mutaciones, eventos, `fuzz_js_200`...) | 14 bien |
| Banco en QEMU (`bench.html`), la misma imagen de 523 y la de 524 | `cadenas` 1762 → 152 ms, `html` 1272 → 51 ms; el resto igual dentro del ruido (Chrome: 1 y 4 ms) |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, jsrun): 51 bien, ninguna falla |
