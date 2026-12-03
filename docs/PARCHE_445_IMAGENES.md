# Parche 445: imágenes en el procesador de textos

Quinto parche de la serie del procesador de textos (431 letra, 439 párrafo, 440 página, 444 tablas). Las imágenes van en línea
con el texto, como en Word cuando una imagen está «en línea con el texto»: se insertan desde un archivo, se cambian de tamaño
arrastrando su esquina y se guardan y se leen en DOCX, ODT, Markdown y SOMA-DOC.

## El modelo

Una imagen es **un carácter** del texto: U+E100 + su número en `d->img` (tres bytes en UTF-8, como los campos de número de
página del 440). Así se mueve, se borra, se copia y se deshace como cualquier letra, y la maquetación la trata como una letra del
tamaño de la imagen que apoya en la línea base (la línea crece lo que haga falta). De cada imagen se guarda su formato (PNG, JPEG
o GIF, reconocido por su cabecera, sin decodificar), sus píxeles naturales, su tamaño en el documento (twips) y sus **bytes tal
cual**, que se comparten con un contador entre las copias del documento: deshacer no los duplica.

Lo que llega de fuera (texto pegado, archivos) nunca trae imágenes falsas: un carácter de ese rango en un texto se cambia por
U+FFFD. Al pegar un trozo de otro documento sus imágenes se copian (los mismos bytes); al guardar se quitan las que ya no están
en el texto (`dc_img_limpia`).

## En la ventana

- **Imagen** en la barra (o *Archivo > Insertar una imagen…*, o el botón derecho): una barra para escribir la ruta, con las
  imágenes de la carpeta Imágenes, de Documentos, de Descargas y de los USB para elegir de un clic. Entra en el cursor a 96 ppp y,
  si es más ancha que el texto (o que la celda), a ese ancho, con su proporción. El cursor queda detrás.
- **Un clic** en una imagen la elige: un borde y su esquina. **Arrastrando la esquina** cambia de tamaño en vivo, con su
  proporción y sin pasar del ancho del texto; se deshace de un paso.
- **Botón derecho** sobre ella (o el botón Imagen con ella elegida): un cuarto, la mitad o todo el ancho del texto, o su tamaño.
- Escribir con ella elegida la sustituye, como en Word; Supr o Retroceso la quitan.
- Se decodifica **en el proceso aislado** de las imágenes (como las del navegador: en x86_64 ningún decodificador corre en el
  núcleo) y se guarda ya a su tamaño en pantalla en una caché pequeña. Si no se puede decodificar, se ve un recuadro gris.
- El PDF las lleva (la página se pinta igual que en la pantalla).
- También las tablas de los encabezados y pies (de Word) se pintan con sus bordes.

## Archivos

| | Escribe | Lee |
|---|---|---|
| **DOCX** | `w:drawing` / `wp:inline` con `wp:extent` (EMU), `a:blip r:embed`; `word/media/imagenN.png/.jpeg/.gif`, sus relaciones (también las de los encabezados y pies, en `word/_rels/footer1.xml.rels`) y sus tipos | `wp:inline` y `wp:anchor` (las flotantes, en línea), VML (`v:imagedata`), de `mc:AlternateContent` solo la de `mc:Choice`; en el cuerpo y en los encabezados y pies |
| **ODT** | `draw:frame` en línea (`as-char`) con su tamaño y `draw:image` en `Pictures/`, en el manifiesto | `draw:frame` (anclado al carácter o al párrafo) con su `draw:image` del ZIP, sin su título ni descripción; las de fuera (http://), no |
| **Markdown** | `![imagen](data:image/png;base64,…)`, con sus bytes (a la IA solo le llega «[imagen]») | lo mismo, a 96 ppp |
| **SOMA-DOC 6** | líneas `I ancho alto bytes` con sus bytes en base64 en la siguiente | se comprueba al leer (cabecera, base64, largos) |

Lo que falta o no es una imagen (una relación que no existe, un archivo del ZIP roto) se salta y se lee el resto.

## Pruebas

- `tests/test_doc_445.c`: cabeceras PNG, JPEG (base y progresivo) y GIF, y lo que no; crear, insertar, tamaño y sus límites, el
  texto y la búsqueda sin ellas, lo de fuera sin imágenes falsas, copiar el documento (bytes compartidos), pegar en otro, limpiar
  y renumerar, SOMA-DOC 6 (ida y vuelta, lo roto), Markdown (data: y «[imagen]»), fuzz. Sin fugas (ASan).
- `tests/test_doc_fmt_445.py` (con `tests/doc_cli_445.c`): ida y vuelta exacta (bytes y tamaños) en SOMA-DOC 6, ODT y DOCX, con
  una imagen en una celda y otra en el pie; Markdown; el XML; LibreOffice convierte ODT ⇄ DOCX y vuelve igual, y su PDF lleva las
  cuatro imágenes; python-docx las lee y SOMA lee la suya (`add_picture`); Word con `wp:anchor`, VML y `mc:AlternateContent`;
  ODT con un marco anclado al párrafo; lo roto; fuzz.
- `tests/test_docgui_445.c`: la ventana (con un decodificador de mentira que da la imagen roja): la barra con las imágenes, insertar,
  la línea que crece, el clic, la esquina, el menú, escribir encima y deshacer, copiar y pegar, una grande al ancho del texto, lo
  que no es una imagen, el PDF, y guardar en ODT y DOCX y volver a abrir.
