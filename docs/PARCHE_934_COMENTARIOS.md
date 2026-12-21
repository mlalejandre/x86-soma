# Parche 934: comentarios en el Procesador de textos (SOMA_934_COMENTARIOS)

De las ideas pendientes que pidió el autor: «notas al final, comentarios y control de cambios en el Procesador de textos». Las
notas ya estaban (459); este parche trae los **comentarios**, como en Word y LibreOffice. El control de cambios queda para otro.

## Cómo se usa

- **Nuevo comentario**: se elige el texto y se pulsa **Comentario** (segunda fila de botones) o, con el botón derecho, «Nuevo
  comentario». Sin nada elegido, comenta la palabra del cursor. Se escribe en la barra de abajo e Intro.
- Lo comentado se ve en **amarillo claro**; con el cursor dentro, más fuerte, y su globo se marca en azul con una raya hasta el
  texto.
- A la derecha de la página, una **columna de globos**, cada uno a la altura de su texto: autor («Tú» para los de SOMA), fecha y
  el texto (hasta cuatro líneas; el del cursor, entero). Un clic en un globo lleva el cursor a lo comentado. El activo tiene
  **Editar**, **Resolver** (o **Reabrir**) y **Borrar**, que también están en el botón derecho («Editar el comentario»,
  «Resolver el comentario», «Borrar el comentario»).
- Los **resueltos** se quedan en una línea gris («✓ Resuelto · autor») y su texto deja de estar en amarillo.
- Si la ventana es estrecha y no cabe la columna, solo se ve el globo del comentario del cursor, encima de la página.
- Ctrl+Z deshace poner, editar, resolver y borrar.
- En el PDF y al imprimir no salen (como en Word por defecto).
- Orden: `textos comentarios` los lista (párrafo, el texto comentado, autor y comentario).

## Cómo está hecho

- **Modelo** (`doc_core`): un comentario es un campo más del atributo de cada carácter, `com` (su número + 1), como los vínculos
  (455). Así sigue al texto en todo lo que se edite sin tocar cada operación: escribir dentro lo alarga, borrar lo acorta, partir
  y unir párrafos lo lleva consigo, y deshacer funciona. Un carácter lleva como mucho uno. La tabla `d->com` guarda el texto
  (hasta 8000 bytes, sin controles), el autor, la fecha (ISO, UTC) y si está resuelto; solo crece, y lo que ya no está en el
  texto ni se ve ni se guarda. Como un vínculo, escribir justo detrás del tramo no lo alarga y «Quitar el formato» no lo quita.
  Copiar y pegar no lleva los comentarios (los de otro documento se quitan al pegar).
- **SOMA (`.sdoc`)**: «SOMA-DOC 9» = el 8 con, detrás de las notas, cada comentario («M resuelto largos» y en la línea siguiente
  autor, fecha y texto) y un campo más en cada atributo. Sin comentarios se sigue escribiendo el 3 al 8 de antes. Al leer se
  valida todo (largos, UTF-8, números de comentario).
- **Word (`.docx`)**: `w:commentRangeStart`/`w:commentRangeEnd` alrededor del tramo (también de un párrafo a otro) y la llamada
  `w:commentReference`; el texto en `word/comments.xml` (cada línea, un párrafo; autor y fecha) y si está resuelto en
  `word/commentsExtended.xml` (`w15:done`, por el `w14:paraId` de su último párrafo), como lo escribe Word. Al leer, los de Word
  y LibreOffice, con sus varias líneas; uno dentro de otro se queda en el de dentro.
- Los demás formatos (Markdown, HTML, LaTeX, texto) no los llevan: se guarda el texto, sin los comentarios. ODT, desde el 935.
- **Ventana** (`doc_gui`): `pinta_linea` pinta el amarillo y apunta dónde empieza cada comentario a la vista; `com_panel` pone los
  globos en orden, sin que se monten. La página se corre a la izquierda para dejar sitio a la columna si cabe.

## Prueba

`tests/test_comentarios_934.c` (en `make test`, 38 comprobaciones): poner y buscar, que sigan al texto al escribir delante y
dentro, partir y unir párrafos, que quitar el formato no los quite, la lista por orden, el texto sin controles, copiar el
documento, guardar y leer «SOMA-DOC 9» (texto, autor, fecha, resuelto, tramo), que lo que no está no se guarde, que un número de
comentario de más no se lea, que sin comentarios se guarde la versión de antes, que pegar otro documento no traiga los suyos, el
corte de un texto largo sin partir una letra, y la ida y vuelta por Word (marcas en `document.xml` de un párrafo a otro,
`comments.xml` con el texto escapado, `commentsExtended.xml` con el resuelto, y al leerlo, lo mismo que había).

`tests/test_doc_440.c` comprobaba que «SOMA-DOC 9» no se leía («todavía»): ahora se lee, y lo que se rechaza es lo de después
del 9.

## Probado en QEMU

En el Procesador de textos: doble clic en una palabra, **Comentario**, escribir e Intro (el amarillo, el globo activo con sus
botones y la raya); **Resolver** (queda «✓ Resuelto · Tú» y el texto sin amarillo); otro comentario debajo, sin montarse; con el
cursor fuera, los globos sin marcar.

## `test_srcfs`

La copia de las fuentes en el disco (SRCFS) ya iba llena con el 933 (0 KiB libres, 76 archivos fuera): desde el 836 es un respaldo
«lo que quepa» (el módulo de arranque lleva siempre todas) y, cuando el código crece, se quedan fuera carpetas enteras del final.
Con lo que añade este parche le tocó a `net/`, que era justo la carpeta que miraba `test_srcfs` («src_ls net/»). La prueba mira
ahora una carpeta que esté de verdad en la imagen (`net/` si está; si no, la primera del manifiesto que no sea `core/`).
