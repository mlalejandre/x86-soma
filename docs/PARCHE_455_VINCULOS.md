# Parche 455: vínculos en el procesador de textos

Séptimo parche de la serie del procesador de textos (431 letra, 439 párrafo, 440 página, 444 tablas, 445 imágenes,
454 ortografía). Los vínculos (hipervínculos) funcionan como en Word: se insertan con Ctrl+K, se ven azules y subrayados, se
abren con Ctrl+clic y se guardan en DOCX, ODT, Markdown y PDF.

## El modelo

Un vínculo es **un campo más del atributo de carácter** (`struct dc_atr`, `enl`): el número de su dirección en una tabla común a
todos los documentos (`dc_url_id`, `dc_url`). Así un vínculo se mueve, se copia, se pega en otro documento o en el encabezado y
se deshace como cualquier formato, y una misma dirección se guarda una vez. La tabla solo crece (hasta 8.000 direcciones y 4 MiB);
si se llenara, el texto nuevo se quedaría sin vínculo, nunca con otro.

- Una dirección vale si no tiene espacios, controles, comillas ni `< > \ ^ ` { | }`, es UTF-8 bien formado y no pasa de 2.000 bytes
  (`dc_url_valida`). Lo que escribe el usuario se completa (`dc_url_normal`): `www.x.es` y `x.es/y` → `https://…`,
  `ana@x.es` → `mailto:ana@x.es`; `#marca` y cualquier `esquema:` se dejan.
- Solo se **abren** `http://`, `https://` y `mailto:` (`dc_url_segura`): un `javascript:` o `file:` que llegue en un archivo se ve
  y se guarda, pero no se abre ni va al PDF.
- `dc_pon(d, a, b, DCC_ENL, id)` lo pone (0 lo quita) y `dc_enlace_rango` da el del cursor y su tramo. `dc_aplica` (quitar el
  formato, la brocha) no toca el vínculo.

**SOMA-DOC 7**: el 6 con, delante de los atributos, las direcciones que usan (`U dirección`, numeradas desde 1) y un campo más en
cada `A` (el número de la suya). Se escribe el 7 solo si algún carácter tiene un vínculo; si no, el de siempre. Se valida al
leer (direcciones, números).

## En la ventana

- **Ctrl+K**, el botón **Vínculo** (segunda fila) o el botón derecho: la barra *Texto* / *Dirección* (Tab pasa de una a otra).
  Con texto elegido, ese texto se convierte en vínculo; sin nada elegido, se escribe el texto (o la dirección, como se escribió).
  Dentro de un vínculo, Ctrl+K lo edita: *Cambiar* (la dirección o el texto, que se escribe con el formato de su primera letra) o
  *Quitar vínculo*. Todo se deshace de un paso.
- Azul (`#0563C1`, el de Word) y subrayado, salvo que tenga otro color puesto.
- Botón derecho sobre un vínculo: *Abrir el vínculo*, *Editar el vínculo…*, *Copiar la dirección* (sin `mailto:`), *Quitar el
  vínculo*. El pie dice la dirección del vínculo del cursor (un clic ahí lo abre).
- **Ctrl+clic** lo abre: la ventana deja la dirección pendiente (`doc_gui_url_pendiente`) y el bucle del escritorio (`gui.c`)
  abre el navegador, o Correo si es `mailto:`. Un clic sin Ctrl solo pone el cursor.
- **Al escribir**: al pulsar espacio o Intro detrás de `www.…`, `http://…`, `https://…` o un correo, se convierte en vínculo, sin
  los signos de alrededor (`, . ; : ) ! ? " '` detrás, `( " '` y comillas latinas delante). Es un paso aparte: Ctrl+Z deja el texto
  sin vínculo. No se hace en letra de máquina (código) ni sobre lo que ya es un vínculo.
- Escribir justo detrás de un vínculo no lo alarga (como Word); escribir dentro, sí.

## Archivos

| | Escribe | Lee |
|---|---|---|
| **DOCX** | `<w:hyperlink r:id="rIdU…">` alrededor de sus tramos, con su relación `hyperlink` externa (`TargetMode="External"`) en `document.xml.rels` o en la del encabezado/pie; `w:anchor` para `#marca`; los tramos con el estilo de carácter *Hyperlink* (azul y subrayado, en `styles.xml`) | `w:hyperlink` (`r:id` o `w:anchor`), los campos `HYPERLINK "…"` (`w:fldChar` con `w:instrText` partido en varios trozos, con `\l`, `\o`…) y `w:fldSimple`; una relación que falta o no vale deja el texto sin vínculo |
| **ODT** | `<text:a xlink:href="…">` con el estilo *Internet link* | `text:a` (con los `text:span` de dentro; el azul y la raya del estilo *Internet link* no se copian como formato) |
| **Markdown** | `[texto](dirección)` por fuera de las marcas (`[la **web**](…)`); los paréntesis de la dirección como `%28 %29` | `[texto](dirección)` (con paréntesis emparejados dentro) y `<https://…>`; `[esto]` suelto o una dirección que no vale, texto |
| **PDF** | cada vínculo `http`, `https` o `mailto`, una anotación `/Link` con `/URI` sobre su texto (`pdfw_page_enl`) | — |

## La orden

```
textos vinculos                         los vínculos del documento: párrafo, texto y dirección
textos escribe Lee [la guía](https://www.soma.es/guia)
```

## Pruebas

- `tests/test_doc_455.c`: direcciones válidas y no, lo que escribe el usuario, la tabla común, poner/quitar, el del cursor, quitar
  el formato, el rango mezclado, copiar y pegar en otro documento, el pie, SOMA-DOC 7 (ida y vuelta, el de siempre si no hay
  vínculos, lo que se rechaza), Markdown (marcas dentro, paréntesis, `<…>`, lo que no es un vínculo), compactar, fuzz (4.000).
- `tests/test_doc_fmt_455.py` (con `tests/doc_cli_455.c`): ida y vuelta en SOMA-DOC, DOCX, ODT y Markdown; el XML (relaciones,
  `&` escapado, el pie, el estilo) bien formado; LibreOffice reescribe en DOCX y ODT y vuelve igual; python-docx los lee; los
  campos de Word; lo roto; fuzz con ASan.
- `tests/test_docgui_455.c`: la ventana (Ctrl+K, el botón, editar, cambiar el texto con su negrita, quitar, Ctrl+Z, al escribir,
  Ctrl+clic, el menú, `javascript:` no se abre, el pie) y el PDF con sus anotaciones.
- `tests/test_doc_440.c`: «el 7 no existe» pasa a ser «el 8 no existe».

Hace falta compilar (`make`).
