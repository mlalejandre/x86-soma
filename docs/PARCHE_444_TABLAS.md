# Parche 444: tablas en el procesador de textos

Cuarto parche de la serie del procesador de textos (431 formato de letra, 439 párrafo, 440 página). Las tablas funcionan como
en Word: se insertan con una rejilla, se escriben pasando de celda en celda con Tab y se guardan en ODT, DOCX y Markdown.

## El modelo

Como en Word, **las celdas son párrafos normales** que dicen de qué tabla, fila y columna son (`tabla`, `fila`, `col`) y su
sombreado (`fondo`). Una tabla es un tramo seguido de párrafos, fila a fila y columna a columna, sin huecos; una celda, uno o más
párrafos seguidos (todo el formato de letra y de párrafo vale dentro, también las listas). Lo de la tabla entera está en
`d->tb[tabla - 1]`: número de columnas, su ancho en twips (mínimo 0,5 cm, hasta 32 columnas), los bordes (todos, exterior o
ninguno) y si la primera fila se repite en cada página. `dc_tablas_ok` comprueba que todo esté bien formado; lo que llega de
fuera mal formado se aplana a párrafos.

Las operaciones (`doc_core.h`): `dc_tabla_nueva`, `dc_tabla_fila`, `dc_tabla_col` (la columna de al lado se parte en dos),
`dc_tabla_quita_fila/_col`, `dc_tabla_quita`, `dc_tabla_bordes`, `dc_tabla_cab`, `dc_tabla_ancho` (la de al lado cede o toma, sin
bajar del mínimo), `dc_celda_fondo`. Borrar nunca junta celdas (se borra tramo a tramo dentro de cada celda); pegar un trozo con
tablas fuera de una tabla mete sus párrafos enteros con sus tablas; dentro de una celda, solo el texto. Copiar como texto pone
tabuladores entre las celdas de una fila.

## En la ventana

- **Tabla** en la barra: una rejilla de 10 × 8 que sigue al ratón («3 × 2»); un clic inserta la tabla en el cursor (en un párrafo
  vacío, delante de él; al final de uno, detrás; en medio, lo parte; dentro de una tabla, detrás de ella), del ancho del texto.
- **Tab**: a la celda siguiente con su texto elegido; en la última, una fila nueva. **Mayús+Tab**: a la anterior.
- Las **flechas** arriba y abajo van a la línea de encima o de debajo en la pantalla, en la misma columna; un clic busca la línea
  más cercana en vertical y en horizontal (en una tabla hay varias a la misma altura).
- La **regla** es la de la celda: empieza en su margen y mide su ancho (sangrías y tabulaciones de la celda).
- El **panel** (con el cursor en una tabla) y el **botón derecho**: fila arriba o abajo, columna a la izquierda o a la derecha,
  quitar la fila, la columna o la tabla; bordes todos, exterior o ninguno (sin bordes se ve una rejilla de puntos que no se
  imprime); sombreado de las celdas elegidas (10 colores); repetir la primera fila en cada página.
- El **ancho de una columna** se cambia arrastrando su borde derecho, en vivo y de 0,5 en 0,5 mm; la de al lado cede lo que gana
  (la última hace la tabla más ancha). Se deshace de un paso.
- **Maquetación**: cada celda tiene 0,19 cm de margen a los lados (el de Word); una fila mide lo que su celda más alta y no se
  parte entre páginas; si la tabla lo pide, su primera fila se pinta otra vez arriba de cada página nueva. El PDF sale igual.

## Archivos

| | Escribe | Lee |
|---|---|---|
| **DOCX** | `w:tbl` con `tblW`, bordes según el modo, `tblLayout fixed`, márgenes de celda, `tblGrid`, `tblHeader`, `tcW`, `shd` | lo mismo; `gridSpan` y `vMerge` se rellenan con celdas vacías; los bordes de tabla y de celda (los de LibreOffice van por celda); una tabla dentro de otra, aplanada en su celda |
| **ODT** | `table:table` con estilo de ancho, `table-column` con su ancho, `table-header-rows`, celdas con bordes, fondo y márgenes (estilos compartidos) | lo mismo, con `covered-table-cell`, columnas y celdas repetidas, y tablas dentro aplanadas |
| **Markdown** | tablas de barras con la fila de separación y la alineación (`:---:`); `|` escapado | la primera fila en negrita y repetida |
| **SOMA-DOC 5** | líneas `T` con las tablas y una `C tabla fila columna fondo` tras cada párrafo de celda | se comprueba al leer |

## Pruebas

- `tests/test_doc_444.c`: el núcleo (insertar, filas, columnas, anchos, bordes, sombreado, borrar sin juntar celdas, partir y unir
  dentro de una celda, pegar, texto con tabuladores, SOMA-DOC 5 y lo roto, Markdown).
- `tests/test_doc_fmt_444.py` (con `tests/doc_cli_444.c`): ida y vuelta exacta en SOMA-DOC 5, ODT y DOCX; Markdown con las mismas
  celdas; el XML (DOCX y ODT) bien formado y con lo esperado; LibreOffice convierte ODT ⇄ DOCX y vuelve igual (anchos ± 2 twips)
  y su PDF tiene las celdas en fila; python-docx lee las tablas de SOMA y SOMA la de python-docx; tablas de Word con `gridSpan`,
  `vMerge` y anidadas, y de LibreOffice con celdas cubiertas y repetidas; fuzz del lector.
- `tests/test_docgui_444.c`: la ventana pintada en el anfitrión: la rejilla, insertar, Tab y Mayús+Tab, la fila nueva, las celdas
  pintadas en su sitio con sus bordes, las flechas por columnas, el clic en una celda, la regla, el panel, el sombreado y la
  rejilla de puntos, arrastrar una columna y deshacer, el botón derecho, el encabezado repetido en la página 2 sin partir filas,
  quitar la tabla y deshacer, copiar y pegar filas, el PDF, y guardar en ODT y DOCX y volver a abrir.
