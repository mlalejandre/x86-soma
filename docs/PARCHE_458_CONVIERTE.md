# Parche 458: convertir entre el documento editable y el maquetado

Segunda parte de la fusión del Maquetador con el Procesador de textos (la primera es el 457): ahora se pasa de una cosa a la otra.
Un documento maquetado (LaTeX o HTML) se convierte en un documento editable, y uno editable se maqueta en HTML o en LaTeX.

## Cómo se usa

- **De maquetado a editable**: en la vista de maquetación, **Convertir en editable** (o *Archivo > Convertir en documento
  editable*). Sale un documento nuevo, `<nombre>.docx` junto al maquetado, **sin guardar** (si ese nombre ya está abierto,
  `<nombre>-2.docx`...). El maquetado no se toca. `textos abrir archivo.tex` (o `.html`) hace lo mismo desde la orden.
- **De editable a maquetado**: *Archivo > Maquetar en HTML (.html)* o *Maquetar en LaTeX (.tex)*, o **Maquetar el editable** en la
  vista de maquetación (HTML). Se escribe junto al documento y se abre en la vista de maquetación, donde se puede exportar a PDF,
  revisar con IA, etc. El documento editable sigue siendo el suyo. También `textos guardar archivo.html|.tex`.

## Qué se conserva

| | HTML | LaTeX |
|---|---|---|
| Títulos 1 a 3, párrafos, alineación | `h1`–`h3` (con su ancla), `p`, `text-align` | `\section*`… dentro de `center`/`flushright` (lo justificado es lo normal en LaTeX) |
| Negrita, cursiva, subrayado, tachado | `strong`, `em`, `u`, `s` | `\textbf`, `\textit`, `\uline`, `\sout` |
| Superíndice, subíndice | `sup`, `sub` | `$^{\text{…}}$`, `$_{\text{…}}$` |
| Color, resaltado, tamaño, fuente | `span style` (y `code` para la monoespaciada) | `\textcolor[HTML]` y `\texttt` |
| Vínculos | `a href` | `\href` (los de dentro del documento, como texto) |
| Viñetas, numeradas, citas | `ul`, `ol`, `blockquote` | `itemize`, `enumerate`, `quote` |
| Tablas (encabezado, alineación, fondo) | `table` con `thead`/`th` | `tabular` con columnas `p{…}`; la primera fila en negrita es el encabezado |
| Imágenes | dentro del archivo (`data:`) | aparte: `<nombre>-imgN.png` junto al `.tex` |
| Salto de página | `break-before:page` | `\newpage` |
| Página | `<meta name="soma-pagina" content="A4; margen=30">` | `geometry` (A4, A5, carta, apaisado y márgenes) |
| Código | `pre` | `verbatim` |

Al leer un LaTeX cualquiera (de una persona o de la IA) se entienden además el título (`\title`, `\author`, `\date`,
`\maketitle`), el resumen, `\paragraph`, las notas al pie (entre paréntesis, de momento), `\cite`, `\caption`, `description`,
`thebibliography`, los acentos (`\'a`, `\~n`…), los guiones `--` y `---`, las comillas, y las fórmulas como texto (letras griegas
y símbolos, superíndices y subíndices de verdad, `\frac` como `a/b`, `\sqrt` como `√(…)`; centradas las de bloque). Lo que no se
entiende deja su último argumento como texto. En un HTML cualquiera, además, `<br>`, entidades, `colspan`, `caption`, las clases
de salto (`salto-pagina`, `diapositiva`) y nada de `script`, `style` o `svg`.

Las imágenes que no van dentro del archivo (`\includegraphics{grafica.png}`, `<img src="foto.png">`) se buscan junto al documento
al abrirlo (en `/usuario`, un USB, `/tmp` o `/workspace`); si no están, queda el texto `[imagen: grafica.png, 80 mm]`.

## Por dentro

- `src/apps/doc_fmt_lee.c`: `dc_de_html` y `dc_de_latex` (tipos `DCF_HTML` y `DCF_TEX` en `dc_lee_archivo`). En x86_64 se leen en
  el servicio aislado `mimesvc` (ring 3), como DOCX y ODT; vuelve el documento en el formato propio y el núcleo lo valida.
- `src/apps/doc_fmt.c`: `dc_escribe_html` y `dc_escribe_latex` (solo lo que entiende `tex.c` y compila `pdflatex`; si no está
  `ulem`, `\uline` y `\sout` se definen en el preámbulo).
- `src/apps/doc.c`: `doc_convierte` (maquetado → editable nuevo, con las imágenes de al lado), `doc_abre` de un `.tex`/`.html`, y
  `doc_guarda` en `.html`/`.tex` (exporta: el documento conserva su ruta; en LaTeX escribe también las imágenes).
- `src/apps/tex.c`: `\sout` (tachado), `\textcolor[HTML]{RRGGBB}`, `\textasciitilde`, `\textasciicircum` e `\IfFileExists` /
  `\providecommand` en el preámbulo.
- `src/apps/layout.c`: imágenes `data:` en los HTML. `src/apps/docgen.c`: un `<div class="salto-pagina">` vacío también salta.
- `src/apps/doc_gui.c`: los botones **Convertir en editable** y **Maquetar el editable**, y *Archivo > Maquetar en HTML / LaTeX*.

## Pruebas

- `tests/test_doc_fmt_458.py` (+ `tests/doc_cli_458.c`): ida y vuelta por HTML y LaTeX de un documento con de todo, el HTML bien
  formado, el LaTeX compilado con `pdflatex` (si está), un LaTeX y un HTML «de verdad», convertir a DOCX/ODT/HTML, trozos y basura
  con ASan.
- `tests/test_tex_458.c`: el LaTeX que escribe el procesador lo entiende entero el motor del maquetador (sin órdenes desconocidas).
- `tests/test_docgui_458.c`: en la ventana (con el maquetador de mentira): maquetar en HTML y LaTeX (con la imagen aparte),
  convertir en editable (botón y menú) con la imagen de al lado, los nombres, un HTML, «Maquetar el editable» y abrir un `.html`.
- En QEMU: un `.tex` con fórmulas, tabla e imagen → editable (por el servicio aislado) → maquetado en HTML con la imagen dentro.

Hace falta compilar (`make`).
