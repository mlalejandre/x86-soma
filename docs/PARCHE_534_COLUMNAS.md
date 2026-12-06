# Parche 534 — Columnas CSS en el navegador

<!-- SOMA_534_COLUMNAS -->

Punto 8 del plan de `docs/NAVEGADOR_ANALISIS_523.md` (la parte de columnas).

## El fallo

SOMA no conocía la maquetación en columnas: `columns`, `column-count`, `column-width` y compañía se ignoraban, y el contenido salía
en una sola columna muy larga. Afecta a periódicos y revistas, a listas en varias columnas y a las referencias de Wikipedia
(`column-width: 30em`). Además, `CSS.supports('column-count', '3')` decía que no.

## El arreglo

**CSS** (`src/apps/web_css.c`, `web_css.h`)

- Se leen `column-count`, `column-width` y su atajo `columns`, `column-rule` (y sus `-width`, `-style`, `-color`), `column-fill`
  y `break-inside: avoid`.
- También se aceptan los nombres antiguos `-webkit-` y `-moz-`, `page-break-inside` y `column-break-inside`.
- `column-gap` ya existía, por la rejilla. Si no se da, vale 1em, como en Chrome.

**Maquetación** (`src/apps/web_layout.c`, `web_layout.h`)

- **Número y ancho de columnas.** Se calculan como en la especificación, a partir de `column-count`, `column-width` y el ancho
  disponible. El contenido se maqueta una vez al ancho de una columna.
- **Trocear en unidades.** El contenido se divide en piezas que van a una columna u otra:
  - las líneas de texto;
  - las cajas que no se pueden partir: las que tienen fondo, borde o sombra, `break-inside: avoid`, elementos de lista, flex,
    rejillas, tablas, imágenes.
  - Las cajas sin nada que pintar propio, como un `<p>` o un `<div>` contenedor, se abren y se reparten sus líneas.
- **Equilibrar.** Se busca, por bisección, el alto de columna más bajo con el que todo cabe en N columnas.
  - Un margen al principio de una columna se recorta, salvo en la primera.
  - Se respetan viudas y huérfanas (2 líneas): un párrafo no deja una línea suelta arriba ni abajo del corte.
  - Con alto fijo y `column-fill: auto`, las columnas se llenan en orden.
- **Colocar.** Cada unidad se corre a su columna.
  - Una caja partida que al final cae entera en una columna se mueve ella sola.
  - Las cajas partidas entre columnas se ensanchan para abarcar sus trozos, de modo que el clic y el pintado las encuentren.
- **Dibujar `column-rule`.** La línea va en medio de cada separación, en continuo, a trazos o a puntos.
- **Contexto de bloque propio.** El contenedor multicolumna establece su propio contexto de bloque.
- **`column-span: all`.** Todavía no está.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_web_cols_534.c` (nueva): 7 casos de cajas comparados con Chrome (`columns`, `column-count`, `column-width`, `break-inside`, márgenes, `column-fill: auto`, `column-rule`), texto en dos columnas, clic en la segunda columna, píxeles de la línea, y bloques sin columnas sin cambios | 51 comprobaciones, 0 fallos |
| `cols534.html` en QEMU frente a Chrome (`getBoundingClientRect`) | 41 de 43 medidas iguales. Las 2 que difieren son de texto (otra fuente): la palabra cae en la segunda columna igual que en Chrome |
| `cols534b.html` en QEMU (periódico en 3 columnas y lista de referencias con `column-width`) | alto 175 (Chrome 175); referencias en 3 columnas con alto 102 (Chrome 103), mismo reparto que Chrome |
| `sondas.html` (207 sondas) | 191 iguales a Chrome (antes 190; la nueva es «columnas») |
| Pruebas del anfitrión de maquetación (`docgen_248`, `bgimg_347`, `clic_354`, `css_530`, `estilos_351`, `layout_181`, `paint_346`, `rem_346`, `serif_347`, `maquetar_352`) | todas bien, como antes |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css): 56 bien, ninguna falla |
