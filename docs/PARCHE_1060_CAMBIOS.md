# Parche 1060: control de cambios en el Procesador de textos, compatible con Word y LibreOffice

<!-- SOMA_1060_CAMBIOS -->

Lo que quedaba de las ideas del Procesador de textos: las notas son del 459, los comentarios del 934 y faltaba el control de cambios.

## Cómo se usa

- **Cambios** (segunda fila) abre la barra de abajo y, si el documento no tenía cambios, empieza a marcar. **Ctrl+Mayús+E** enciende y apaga el
  marcado, como en Word.
- **Escribir** deja el texto subrayado; **borrar** lo deja tachado y el cursor pasa de largo. Lo que uno mismo acaba de insertar se borra de verdad.
- Unir o partir párrafos también se marca: se ve el signo ¶, tachado o subrayado.
- Cada persona tiene su color (el tuyo, rojo). La raya del margen señala las líneas con cambios.
- **Anterior** y **Siguiente** eligen un cambio, y la barra dice cuál es («2 de 7 · Borrado por Ana, 20/12/2026 09:00»). **Aceptar** y
  **Rechazar** actúan sobre él, o sobre todo lo elegido, y pasan al siguiente. **Aceptar todos** y **Rechazar todos**, de una vez.
- Todo se deshace con Ctrl+Z. Deshacer no enciende ni apaga el marcado.
- Orden: `textos cambios` los lista; `textos cambios marcar si|no`; `textos cambios aceptar|rechazar [n]`.

## Archivos

| Formato | Qué guarda |
|---|---|
| DOCX | `w:ins`, `w:del` con `w:delText`, el fin de párrafo en `w:pPr/w:rPr`, y `w:trackRevisions` si se sigue marcando. Al leer, también el texto movido de Word |
| ODT | `text:tracked-changes`, con lo borrado en su región, como LibreOffice |
| SOMA (`.sdoc`) | «SOMA-DOC A», solo si hay cambios o se está marcando |
| PDF, HTML, LaTeX, Markdown, texto | el documento con todo aceptado (el mensaje lo dice) |

## Qué no se marca

- Los cambios de formato (negrita, estilo, sangría): se hacen sin marcar. Los que trae un archivo de Word se leen ya aplicados.
- Añadir o quitar filas y columnas de una tabla. El texto de las celdas, sí.
- Lo que se escribe en el encabezado, el pie y las notas.
- En ODT, un fin de párrafo borrado entre dos elementos de una lista se guarda sin borrar.

## Por dentro

- La marca va en el atributo de cada carácter (`ins`, `del`: el número de su revisión + 1), como los vínculos (455) y los comentarios (934): sigue
  al texto en todo lo que se edite. La del fin de párrafo va en el párrafo (`mins`, `mdel`). Quién y cuándo, en `d->rev`.
- `d->rastreo` es la revisión con la que se marca. `doc_paso`, que ya se llamaba antes de cada edición para deshacer, la pone al día: una por
  tramo de diez minutos. `dc_inserta`, `dc_borra` y `dc_parte` hacen el resto, así que reemplazar, pegar, el corrector o la orden `textos` también marcan.
- `dc_final` da una copia con todo aceptado: la usan los formatos sin cambios, el PDF y la IA.

## Pruebas

- `tests/test_cambios_1060.c`: el núcleo. 400 series de 25 ediciones al azar, de dos autores: rechazar todo da siempre el original, y aceptar
  todo, lo que se ve sin lo tachado. Y 20.000 archivos estropeados.
- `tests/test_doc_fmt_1060.py`: cinco documentos en DOCX y ODT. **LibreOffice** los convierte de un formato al otro sin perder ninguno y, al
  aceptarlos y al rechazarlos todos, le queda el mismo texto que a SOMA.
- `tests/test_docgui_1060.c`: la ventana, con el pintado, la barra, el botón derecho y los guardados.

Sin comprobar con Word: aquí no lo hay. El XML sigue el esquema de Office y LibreOffice lo lee bien, pero conviene abrir uno en Word.

Hace falta compilar (`make`).

`docs/INDICE.md` no va en este parche, para que se pueda aplicar en cualquier orden con los del navegador: se rehace con
`python3 tools/indice_docs.py`.
