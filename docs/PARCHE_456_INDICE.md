# Parche 456: índice (tabla de contenido) en el procesador de textos

Octavo parche de la serie del procesador de textos (431 letra, 439 párrafo, 440 página, 444 tablas, 445 imágenes,
454 ortografía, 455 vínculos). Un índice de los títulos con sus páginas, como el de Word: se inserta con un botón, se actualiza,
lleva a los títulos con Ctrl+clic y se guarda de forma que Word y LibreOffice lo reconocen.

## El modelo

- **Estilos nuevos**: *Índice 1*, *Índice 2* e *Índice 3* (`DCE_IND1..3`; sangría 0, 0,42 y 0,85 cm, como los `toc 1..3` de
  Word). Un índice es un tramo de párrafos seguidos con esos estilos (`dc_indice_rango`).
- **La marca de un título** (`dc_ancla`): `#` + su texto, con lo que no puede ir en una dirección como `%XX` (los espacios,
  `%20`); el segundo título con el mismo texto, `#texto#2`, y así. `dc_ancla_busca` da el título de una marca.
- **Cada línea del índice** (`dc_indice_pon`): el texto del título (sin campos ni imágenes), un tabulador a la derecha con puntos
  en el borde del texto y la página; toda la línea es un vínculo (parche 455) a la marca de su título. Las líneas llevan su
  sangría puesta (en ODT los tabuladores cuentan desde ella).
- **Las páginas** (`dc_indice_paginas`): las de la maquetación del PDF (`indice_numeros` en la ventana, dos vueltas por si un
  número más largo mueve algo).
- `dc_indice_pon` en un índice que ya hay lo cambia en su sitio; fuera de las tablas (delante de una, si el cursor está en ella).
  Sin títulos, pone una línea que explica qué hacer.

## En la ventana

- Botón **Índice** y botón derecho («Insertar un índice» / «Actualizar el índice»): en el cursor (en medio de un párrafo, detrás
  de él) o, dentro de un índice, lo actualiza. Un paso de deshacer.
- **Ctrl+clic** en una línea: al título (la vista lo sigue). Si no está («¿ha cambiado? Actualiza el índice»), lo dice.
- Las líneas se ven en negro, sin subrayar (como en Word), aunque son vínculos.
- **PDF**: si el documento tiene índice, se imprime una copia con las páginas al día; el documento no cambia.
- Intro al final de una línea del índice sigue con texto normal. El menú de estilos no ofrece los del índice.

## Archivos

| | Escribe | Lee |
|---|---|---|
| **DOCX** | estilos `TOC1..3` (en `styles.xml`); el tramo dentro de un campo `TOC \o "1-3" \h \z \u` (Word lo actualiza); cada título con `w:bookmarkStart`/`End` `_Toc` + 8 cifras (de su marca) y cada línea con `w:hyperlink w:anchor` a ella, sin el estilo *Hyperlink* | `toc 1..3` / `TOC1..3` (y `TOC Heading`, normal); las marcas `w:bookmarkStart` de los títulos: los vínculos a ellas pasan a ser vínculos a los títulos (`dc_marcas_resuelve`), así los índices de Word (con `PAGEREF`) funcionan |
| **ODT** | estilos *Contents 1..3* (en `styles.xml`); `text:bookmark` en cada título y `text:a xlink:href="#_Toc…"` | *Contents 1..3*; `text:bookmark` y `text:bookmark-start` (los `__RefHeading___Toc…` de LibreOffice); con `TabsRelativeToIndent = false` (los ODT que LibreOffice hace de un DOCX) los tabuladores se cuentan desde el margen |
| **Markdown** | cada línea, `[texto	página](#marca)` | — |
| **SOMA-DOC** | los estilos 7, 8 y 9 | lo mismo |

## La orden

```
textos indice        pone el índice delante del primer párrafo (o actualiza el que hay)
textos indice 3      delante del párrafo 3
```

## Pruebas

- `tests/test_doc_456.c`: las marcas (codificación, repetidos, lo que no es un título), buscarlas, los nombres `_Toc`, poner el
  índice (niveles, texto, tabulador, vínculos), las páginas, rehacerlo en su sitio, Intro al final de una línea, SOMA-DOC, sin
  títulos, en una tabla, las marcas de un archivo.
- `tests/test_doc_fmt_456.py` (con `tests/doc_cli_456.c`): ida y vuelta en SOMA-DOC, DOCX y ODT; el XML (campo TOC, estilos,
  marcas y anclas); Markdown; python-docx; un índice como los de Word; LibreOffice en los dos sentidos.
- `tests/test_docgui_456.c`: el botón, las páginas tras los saltos, Ctrl+clic, actualizar (y Ctrl+Z), el PDF al día sin tocar el
  documento, `textos indice`, el menú de estilos, un título cambiado, Intro.

Hace falta compilar (`make`).
