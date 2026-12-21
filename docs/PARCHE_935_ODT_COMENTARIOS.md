# Parche 935: los comentarios también en ODT (SOMA_935_ODT_COMENTARIOS)

El 934 trajo los comentarios al Procesador de textos y los guardaba en `.sdoc` y en Word. Al guardar en `.odt` (el formato de
LibreOffice) se perdían, y los de un `.odt` no se leían. Ahora van y vienen como los escribe LibreOffice.

## Cómo va en el archivo (`content.xml`)

- Donde empieza el tramo, `<office:annotation office:name="__Annotation__k">` con `<dc:creator>` (el autor; «SOMA» si es de
  aquí), `<dc:date>` (sin la «Z» final, como LibreOffice) y un `<text:p>` por línea del texto. Resuelto:
  `loext:resolved="true"` (por eso el documento declara el espacio de nombres `loext`).
- Donde acaba, `<office:annotation-end office:name="__Annotation__k"/>`. Un tramo puede ir de un párrafo a otro.
- Al leer: los de varios párrafos, con su texto en líneas; los resueltos; y los **de un punto** (sin `annotation-end`, como los
  que deja LibreOffice cuando no había nada elegido) van sobre la palabra de detrás (o, si no hay, la de delante). Los
  comentarios de dentro de un encabezado, un pie o una nota se siguen saltando (aquí solo van en el texto).

## Prueba

`tests/test_odt_comentarios_935.c` (en `make test`, 19 comprobaciones): ida y vuelta (las marcas, autor, fecha, texto escapado
en varias líneas, resuelto, el de SOMA, el tramo de un párrafo a otro y el texto sin el de los comentarios) y un ODT escrito a
mano como lo hace LibreOffice (uno de un punto, uno resuelto de dos párrafos, con su `annotation-end`).
