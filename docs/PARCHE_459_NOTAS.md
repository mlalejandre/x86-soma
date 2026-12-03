# Parche 459: notas al pie en el Procesador de textos

El Procesador de textos tiene notas al pie, como Word y LibreOffice: una llamada numerada en el texto y su nota abajo de la misma
página, separada con una raya.

## Cómo se usa

- **Nota al pie** (segunda fila de botones) o el botón derecho («Insertar una nota al pie»): pone la llamada en el cursor (detrás
  de lo elegido, si hay algo elegido) y lleva el cursor a la nota, abajo de la página. Se escribe en ella como en el texto (con
  formato, vínculos e imágenes). **Esc** o un clic en el texto vuelve detrás de la llamada.
- Un **clic en una nota** la edita. **Doble clic** o **Ctrl+clic** en la llamada, o «Ir a la nota» en el botón derecho, lleva a su
  nota.
- Se numeran solas, por orden (una nota nueva delante de otras corre los números). Borrar la llamada borra la nota; copiar y pegar
  texto con llamadas copia sus notas. Ctrl+Z deshace.
- La página guarda sitio abajo para sus notas: una línea con una nota que no cabe pasa a la página siguiente con su nota. Las
  notas salen también en el PDF.
- Una nota no lleva otras notas, ni tablas, ni saltos de página; en el encabezado y el pie no hay notas.
- Orden: `textos nota <n> <texto>` pone una nota al final del párrafo n; `textos notas` las lista. Con `textos escribe` (Markdown):
  `texto[^1]` y, en otra línea, `[^1]: la nota`.

## Archivos

| Formato | Escribe | Lee |
|---|---|---|
| SOMA (`.sdoc`) | «SOMA-DOC 8»: cada nota, un documento («N largo») | sí (validado: cada nota con su llamada, una vez) |
| DOCX (Word) | `word/footnotes.xml` (separadores −1 y 0; notas 1..n con `w:footnoteRef` y el estilo «footnote text»), sus relaciones (imágenes y vínculos de las notas) y `w:footnoteReference` con el estilo «footnote reference» | sí, también las de Word y LibreOffice (sin el tabulador de detrás del número) |
| ODT (LibreOffice) | `text:note` con su `text:note-citation` y su `text:note-body` (estilo «Footnote») | sí |
| Markdown | `texto[^1]` y, al final, `[^1]: la nota` | sí, con cualquier identificador (`[^nota-larga]`) |
| HTML | `<sup class="nota"><a href="#nota-1">1</a></sup>` y, al final, `<section class="notas">` con una lista | sí, también las de pandoc (`footnote-ref`, `section.footnotes`) |
| LaTeX | `\footnote{...}` | sí (`\footnote[n]{...}` también) |
| Texto | `[1]` y las notas al final | — |
| PDF | abajo de cada página | — |

En Markdown y LaTeX una nota de varios párrafos queda en uno; en LaTeX, sin sus imágenes.

## Por dentro

- `doc_core`: una llamada es un carácter propio en el texto (U+F000 + el número de la nota en `d->nota`, 3 bytes, como las
  imágenes); el texto de cada nota es un documento aparte (`struct dc_doc`). `dc_nota_nueva`, `dc_inserta_nota`, `dc_nota_en`,
  `dc_nota_orden`, `dc_notas_hay`, `dc_nota_copia` y `dc_notas_limpia` (las que ya no tienen llamada fuera, las repetidas copiadas,
  todas por orden; se llama al guardar). Lo que llega de fuera (pegar texto) no trae llamadas.
- `doc_gui`: las notas se miden antes de cortar las líneas en páginas (a un 82 % del tamaño, como el texto de nota de Word); cada
  línea con llamadas pide su sitio abajo; `notpx` dice dónde va cada nota. Editar una nota usa lo mismo que el encabezado y el
  pie (`g_zona` = `DCZ_N` + su número).
- `doc_fmt.c` / `doc_fmt_lee.c`: los formatos de la tabla (las lecturas, aisladas en `mimesvc` en x86_64).

## Pruebas

- `tests/test_doc_459.c`: el núcleo (insertar, numerar, borrar, limpiar, copiar, pegar, SOMA-DOC 8 bien y mal formado, Markdown,
  texto plano y basura con ASan).
- `tests/test_doc_fmt_459.py` (+ `tests/doc_cli_459.c`): ida y vuelta en DOCX, ODT, HTML, Markdown y LaTeX; el XML; LibreOffice
  (lo que reescribe en DOCX y ODT vuelve igual); pandoc; pdflatex; trozos.
- `tests/test_docgui_459.c`: la ventana (el botón, escribir, Esc, la numeración, el pie pintado con su raya, clics, doble clic,
  el menú, deshacer, una nota que no cabe, DOCX, PDF, lo que no se puede y `textos nota`).
- `test_doc_440` y `test_doc_455`: el «SOMA-DOC 8» ya existe (lo que no existe es el 9).

Hace falta compilar (`make`).
