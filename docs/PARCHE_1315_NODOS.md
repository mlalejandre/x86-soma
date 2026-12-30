# Parche 1315: páginas con muchos elementos

<!-- SOMA_1315_NODOS -->

Va encima del 1314. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Una página no podía tener más de 60.000 nodos en total. Al llegar, `document.createElement` devolvía `null`, el analizador dejaba de leer y la página se rompía sin avisar.

## Qué cambia

- **Con memoria grande, el tope lo pone la memoria del documento** (`ar.limit`, que ya dependía de la del equipo). Queda uno de 2.000.000 de nodos como red (`TOPE_NODOS`). Con poca memoria sigue en 60.000.
- Al abrir una página se leen como mucho 88.000 nodos (`TOPE_LEER`), porque con más de 90.000 `web_page.c` le quita el JavaScript. Ese archivo está protegido y no se ha tocado. Lo que añaden los scripts después no tiene ese límite.
- Con el tope quitado salieron costes que crecían con el cuadrado del número de hermanos, y se han corregido:
  - `:nth-child`, `:nth-last-child`, `:nth-of-type`, `:first-of-type` y compañía contaban desde el principio para cada elemento. Ahora se recuerda el último de cada padre (`orden_de`).
  - `a ~ b` volvía a mirar todos los de antes. Dentro de una pasada se recuerda la respuesta (`detras_de`).
  - Meter o quitar elementos de uno en uno miraba cada vez a todos los hermanos para saber a cuáles les cambiaba el estilo. Pasadas 200.000 miradas en la misma tanda se marcan todos de una vez (`her_cuenta`).

## Medido

Motor del banco, en la máquina de la sesión; Chrome, en la misma máquina.

| Prueba | Antes | Ahora | Chrome |
|---|---|---|---|
| 100.000 `<i>` y `querySelectorAll('i:nth-child(3n)')` | 245 s | 16 ms | 2 ms |
| Meter 60.000 `<i>` de uno en uno, con reglas que miran a los hermanos | más de 19 s: se cortaba | 0,6 s | 0,05 s |
| Primera colocación de esos 60.000 | — | 0,33 s | 0,6 s |
| `querySelectorAll('b ~ i')` con 60.000 | 178 s | 12 ms | 2 ms |

## Pruebas

`tests/web/1315/hermanos.html`: 25 líneas iguales que en Chrome (70.000 nodos, 17 selectores sobre 65.000 hermanos, y los colores de una lista que crece, mengua y cambia de orden). En `test_motor_web_959.py`, grupo 1315.

## Lo que queda

- Los nodos que se tiran no se recuperan hasta que acaba la tarea: un script que cree millones sin parar llega al límite de memoria.
- `:nth-child(n of selector)` sigue contando desde el principio.

## Archivos protegidos

Ninguno.
