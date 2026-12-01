# Parche 431: formato de letra completo en el procesador de textos

Primer parche de la serie que convierte el **Procesador de textos** (368) en uno moderno y completo. Este se ocupa del formato
de carácter; los siguientes, del párrafo, la página, las tablas, las imágenes, las listas multinivel, los estilos, la ortografía,
los comentarios y la interfaz por pestañas.

## Qué se puede hacer

| Qué | Dónde | Atajo |
|---|---|---|
| Fuente: Liberation Sans, Serif o Mono (o la del estilo) | lista de fuentes (cada una se ve con su letra) | |
| Tamaño en puntos (8 a 72 en la lista; 1 a 200 con la orden) | lista de tamaños, A+ y A− | Ctrl+Mayús+> / Ctrl+Mayús+< |
| Color de letra | botón A (pone el último) y su flecha (paleta, Automático, Otro color… en #RRGGBB) | |
| Resaltado | botón ab y su flecha (los 15 colores de Word, Sin resaltado, Otro color…) | |
| Superíndice y subíndice | botones x² y x₂ (uno quita el otro) | Ctrl+Mayús+P / Ctrl+Mayús+B |
| Quitar el formato | botón A× y menú del botón derecho | Ctrl+Espacio |
| Copiar el formato (brocha) | botón de la brocha: se elige el texto y, al soltar, lo toma; un clic, la palabra | Esc la deja |

- Sin selección, lo elegido vale para lo que se escriba a continuación y **sigue tras Intro**. En un párrafo vacío se guarda en su
  marca de párrafo: aunque se salga y se vuelva, lo que se escriba allí lo lleva.
- La barra enseña la fuente y el tamaño de donde está el cursor (en gris, los del estilo) y los deja en blanco si lo elegido
  mezcla varios. Si la ventana es estrecha, la barra sigue en una segunda fila.
- La línea crece con la letra más grande que lleve; el resaltado ocupa el alto de su letra; el superíndice sube y el subíndice
  baja a un 65 % del tamaño. El PDF sale igual que la pantalla.
- Orden `textos formato <n[-m]> ...`: `negrita cursiva subrayado tachado superindice subindice serif sans mono 14pt 10,5
  color <rojo|azul|...|#RRGGBB|auto> resaltado <amarillo|...|#RRGGBB|no>`, o `sin` para quitarlo. Se deshace con `textos deshacer`.

## Cómo va por dentro

- Cada byte de texto lleva un **atributo** de 16 bits. Los 64 primeros son solo marcas (el número es la máscara: 0 normal,
  1 negrita...), así que todo lo de antes sigue valiendo igual. Los demás están en una tabla del documento
  (`struct dc_atr`: marcas, fuente, tamaño en medios puntos, color y resaltado con un bit de «puesto», para que el negro puesto
  no sea «automático»). La tabla solo crece mientras se edita; si se llena (60 000), se compacta y se renumera.
- Cambiar un campo en un tramo mezclado (`dc_pon`, `dc_formato`, `dc_aplica`) cambia solo ese campo en cada atributo y recuerda
  las últimas traducciones. Pegar entre documentos traduce los atributos de uno a otro.
- Cada párrafo tiene su **marca** (`fm`): el formato con el que se escribe si está vacío. Intro la hereda; borrar todo el texto la
  deja con el formato que tenía.
- Formato propio **«SOMA-DOC 2»**: la tabla (`A marcas fuente tamaño color fondo`), y cada párrafo con su texto y sus tramos
  (`atributo largo ...`). Se valida entero (atributos que existen, colores bien formados, tramos que suman y no parten un
  carácter UTF-8). «SOMA-DOC 1» se sigue leyendo. mimesvc lo devuelve en el 2.
- **ODT**: un estilo de texto automático por atributo usado (`fo:font-size`, `fo:color`, `fo:background-color`,
  `style:text-position="super 58%"`, `style:font-name` con sus `font-face-decls`). Al leer, las propiedades del estilo hijo mandan
  sobre las del padre y las de un span sobre las del párrafo.
- **DOCX**: `w:rFonts`, `w:sz`, `w:color`, `w:highlight` (si es uno de los 16 de Word) o `w:shd`, `w:vertAlign`, en el orden del
  esquema. Al leer, las fuentes se reconocen por el nombre (Times, Georgia, Cambria... son Serif; Courier, Consolas... Mono).
- La maquetación mide cada tramo con su tamaño y su letra, y el resumen de cada párrafo mezcla lo que valen sus atributos (no su
  número), para no aprovechar cortes viejos tras deshacer.

## Pruebas

- `tests/test_doc_431.c`: tabla de atributos, campos en tramos mezclados, sup/sub, rango mezclado, marca de párrafo, pegar entre
  documentos, «SOMA-DOC 2» (ida y vuelta, el 1, datos rotos y fuzz), Markdown con sup/sub y la compactación (con la tabla pequeña).
- `tests/test_doc_fmt_431.py`: SOMA-DOC 2, ODT y DOCX dan lo mismo; XML bien formado; LibreOffice entiende cada propiedad del ODT
  y lo que LibreOffice reescribe en DOCX y ODT vuelve igual; python-docx lee fuente, tamaño, color, resaltado y sup/sub del DOCX y
  SOMA lee los de python-docx; fuzz.
- `tests/test_docgui_431.c`: la ventana pintada de verdad: menús de fuente y tamaño, A+/A−, paletas, otro color, sup/sub, lo
  pendiente y tras Intro, la marca de un párrafo vacío, Ctrl+Espacio, la brocha arrastrando, deshacer, que se pinta (resaltado,
  rojo, superíndice más alto, línea más alta), la orden `textos formato`, y guardar en ODT y DOCX y volver a abrir con todo.
