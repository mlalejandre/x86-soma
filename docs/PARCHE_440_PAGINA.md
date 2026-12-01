# Parche 440: la página, el encabezado y el pie en el procesador de textos

Tercer parche de la serie del **Procesador de textos** (431 formato de letra, 439 formato de párrafo). Este se ocupa de la
página: tamaño, orientación y márgenes, el encabezado y el pie de página (editables en su sitio, con el número de página y de
páginas), la primera página distinta y la numeración desde cualquier número.

## Qué se puede hacer

| Qué | Dónde |
|---|---|
| Tamaño A4, A5, Carta u Oficio; vertical u horizontal | panel **Página** (botón *Página*, *Archivo > Configurar página…* o botón derecho) |
| Márgenes de un toque (Normal 2,5 / 3 cm, Estrecho, Moderado, Ancho) o uno a uno (de 0,25 en 0,25 cm) | panel **Página** |
| Número de página de un toque: abajo en el centro, abajo a la derecha, arriba a la derecha o «Página X de Y» | panel **Página** |
| Editar el encabezado o el pie **en su sitio**: doble clic en el margen de arriba o de abajo (o un clic, si ya tiene texto) | la página |
| Insertar el número de página o el número de páginas | pestaña del encabezado, botón derecho |
| Volver al cuerpo | Esc, un clic en el texto, *Cerrar* en la pestaña |
| Primera página diferente (portada sin encabezado, o con el suyo) | panel **Página** |
| Distancia del encabezado y del pie al borde; empezar la numeración en otro número | panel **Página** |
| Quitar el encabezado o el pie | panel **Página** |
| Lo mismo desde la orden: `textos pagina a4 horizontal margenes 2 1,5 empieza 3 primera si`, `textos pie numero`, `textos encabezado centro Memoria {pagina}` | terminal, IA |

- El encabezado y el pie se escriben como el cuerpo: con la barra (letra, colores, alineación, sangrías, tabulaciones), copiar
  y pegar, deshacer y la IA. Mientras se editan, el cuerpo se ve en gris; al editar el cuerpo, son ellos los que se ven en gris.
- Los números van con su valor en cada página (en la pantalla, en el PDF y, como campos de verdad, en Word y LibreOffice).
- Un encabezado más alto que su hueco empuja el texto hacia abajo, como en Word y LibreOffice.
- La página de siempre es la que ya se escribía en los archivos (A4, 2,5 cm arriba y abajo, 3 cm a los lados), y ahora también
  se ve así: lo que se ve en la pantalla es lo que sale en el PDF, en Word y en LibreOffice. Ya no se pinta un número de página
  suelto: si se quiere, se pone en el pie.

## Cómo va por dentro

- `struct dc_pag` en el documento: ancho, alto, márgenes, distancia del encabezado y del pie al borde, el número de la primera
  página y la marca de primera página distinta, en veintavos de punto (twips). Cero es «la de siempre». `dc_pag_norma` deja
  siempre al menos 2 cm de texto.
- El encabezado, el pie y los de la primera página son documentos aparte (`zona[4]`, con su propia tabla de atributos): se
  editan, se copian (deshacer) y se guardan como el cuerpo. Los campos son un carácter de uso privado (U+E000 número de
  página, U+E001 número de páginas): un carácter más para el cursor, que se mide y se pinta con su valor.
- La maquetación saca la geometría de la página del documento (`struct geo`): el texto de la primera página y el de las demás
  pueden tener alto distinto (su encabezado puede ser otro). Los encabezados y pies se maquetan para cada página que se pinta,
  con el valor de sus campos.
- **SOMA-DOC 4**: el 3 con, tras la cabecera, `G ancho alto sup inf izq der cab pie inicio marcas` (solo si no es la de siempre)
  y cada encabezado o pie con texto como `Z <zona> <largo>` y ese documento entero (que no puede llevar ni G ni Z). Sin nada de
  eso se sigue escribiendo el 3, que leen las versiones anteriores. Se valida todo (la página ya en rango, cada zona una vez,
  los largos).
- **DOCX**: `w:sectPr` con `w:headerReference`/`w:footerReference` (default y first), `w:pgSz` (con `w:orient`), `w:pgMar`
  (con `w:header` y `w:footer`), `w:pgNumType w:start` y `w:titlePg`, en el orden del esquema; una parte `header*.xml` o
  `footer*.xml` por zona, con sus tipos y relaciones; los campos como `w:fldSimple` (`PAGE`, `NUMPAGES`). Al leer: la última
  sección, las relaciones, los campos simples y los de `w:fldChar` (también anidados, sin repetir el resultado guardado;
  otros campos se quedan con su texto), márgenes negativos y la encuadernación.
- **ODT**: el diseño de página en `styles.xml` (tamaño, orientación, márgenes; con encabezado, el margen de arriba es su
  distancia al borde y su alto mínimo lleva dentro la separación, como lo entiende LibreOffice), la página maestra `Standard` y,
  con la primera distinta, `First Page` con `next-style-name`; el primer párrafo la abre con `style:master-page-name` y
  `style:page-number`. Los estilos de los encabezados van en `styles.xml` con su propio prefijo. Al leer también vale
  `style:header-first` de ODF 1.3. Los campos: `text:page-number` y `text:page-count`.
- Medidas exactas en cm (1 cm = 1440 / 2,54 twips) al escribir y al leer: A4 sale como 21 × 29,7 cm y lo que vuelve de
  LibreOffice es idéntico.
- El estilo por defecto del ODT lleva el interlineado 1,15 que ya usaban SOMA y el DOCX: LibreOffice da ahora las mismas páginas
  con el ODT que con el DOCX.
- Arreglo: un ODT o DOCX dañado cuyo texto trae UTF-8 roto se lee con «?» en lo roto. Antes el texto pasaba tal cual y el núcleo,
  que lo vuelve a validar, rechazaba el documento entero como dañado.

## Pruebas

- `tests/test_doc_440.c`: la página de siempre, los límites, las zonas, los campos, copiar, SOMA-DOC 4 (ida y vuelta, el 3 si
  no hace falta el 4, lo que se rechaza) y fuzz.
- `tests/test_doc_fmt_440.py`: SOMA-DOC 4, ODT y DOCX dan lo mismo; el XML de DOCX y ODT; LibreOffice convierte ODT ↔ DOCX y
  vuelve igual, y al imprimir pone cada número en su página, del tamaño de la página y con las mismas páginas en ODT y DOCX;
  python-docx; campos de Word con `w:fldChar`; texto UTF-8 roto en un ODT y un DOCX dañados; fuzz.
- `tests/test_docgui_440.c`: la ventana de verdad: el panel (sigue abierto), apaisada, Carta, márgenes, «Página X de Y», el
  pie en gris, doble clic en el margen para el encabezado, escribir, el número desde la pestaña, la barra, Esc, un clic dentro
  y fuera, la primera página distinta con su propio pie, empezar en el 3, deshacer, el PDF del tamaño de la página, guardar en
  ODT y DOCX y volver a abrir con todo, y la orden `textos`.
- `tests/test_docgui_439.c` sigue pasando con los márgenes del documento (la tabulación centrada, en 8000).
