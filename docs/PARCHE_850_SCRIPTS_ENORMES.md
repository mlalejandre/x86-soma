# Parche 850: los scripts enormes (YouTube) se analizan con 4 veces menos memoria

Marca: `SOMA_850_SCRIPTS_ENORMES`.

## Qué pasaba

Con el 842 el módulo base de YouTube ya llegaba entero (7 MiB), pero la consola decía:
`Uncaught RangeError: script demasiado grande para la memoria del navegador (7168 KiB de fuente, 206 MiB libres)`.

Dos causas:

1. **`add_var` era cuadrático.** Cada variable nueva de una función copiaba la lista entera de nombres a un bloque nuevo y la
   recorría para ver si ya estaba. La función que envuelve un script grande declara decenas de miles de nombres (YouTube, más de
   65 535): para mermaid (3,4 MB) el análisis reservaba 420 MiB, 324 de ellos solo en copias de esa lista; con 70 000 variables
   el análisis ni siquiera acababa en un minuto.
2. **La comprobación previa** suponía 64 bytes de montón por byte de fuente (de antes del recolector), así que 7 MiB pedían 448 MiB
   y se rechazaban.

## Qué cambia

- `add_var` (`web_js_parse.c`): la lista crece al doble y, a partir de 16 nombres, un índice por puntero (los nombres están
  internados) dice si un nombre ya está. Mismo contenido y mismo orden que antes. `struct jfi` gana `vcap`, `vh` y `vhcap`.
- `do_eval` (`web_js_api.c`): la comprobación previa pasa a 24 bytes por byte de fuente, lo que de verdad ocupa el árbol
  (23–33 medidos con vue, react-dom, chart.js y mermaid). Si aun así no cabe, salta el tope del montón como siempre.

## Resultados

| Script | Antes | Ahora |
|---|---|---|
| mermaid.min.js (3,4 MB) | 420 MiB, 463 ms | 90 MiB, 166 ms |
| función con 70 000 variables | no acaba en 60 s | 36 MiB, 0,2 s (con ASan) |

## Comprobación

- `tests/test_scripts_enormes_850.c` (en `make test`): 70 000 variables más repeticiones; la lista queda con todas, una vez y en
  orden, con poca memoria.
- El árbol es el mismo: los árboles de 296 bibliotecas reales y los de `test_lexer_846` salen idénticos a los del analizador de
  antes. La huella de `test_lexer_846` cambia porque la prueba leía como si fuera un nodo el `jfi` de los campos de clase (y ese
  struct ha crecido); ahora lo resume aparte. La huella nueva está calculada también con el analizador de antes.
