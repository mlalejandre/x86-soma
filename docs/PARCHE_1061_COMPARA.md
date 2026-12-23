# Parche 1061: comparar dos versiones de un documento, y revisar lo que propone la IA palabra por palabra

<!-- SOMA_1061_COMPARA -->

Va encima del 1060 (control de cambios).

## Cómo se usa

- **Comparar**: con la versión de antes abierta, *Archivo > Comparar con otra versión…* y se elige la de después (DOCX, ODT, Markdown, texto o
  SOMA). Se abre la barra de cambios en la primera diferencia. **Aceptar todos** deja el texto de la otra; **Rechazar todos**, el que había.
- **Revisar lo de la IA**: se le pide como siempre (con algo elegido o el documento entero) y, en lugar de *Reemplazar*, se pulsa **Revisar**.
  Los cambios llevan el nombre «IA» y su color. *Reemplazar*, *Insertar* y *Copiar* siguen ahí.
- Las dos cosas piden que no haya cambios marcados sin resolver, para no mezclarlos. Un Ctrl+Z las deshace.

## Qué se compara

El texto. Un cambio que sea solo de formato no sale. Los párrafos nuevos traen su estilo; las palabras nuevas de un párrafo, en *Comparar*,
su formato y, en *Revisar*, el de donde entran. Una tabla que solo está en la otra versión entra como párrafos. Lo que hay en encabezados,
pies y notas no se compara. La IA no ve las imágenes, los campos ni los párrafos vacíos, así que *Revisar* no los quita.

## Por dentro

`dc_compara`: primero se emparejan los párrafos y después, dentro de cada pareja, las palabras, las dos veces con la subsecuencia común de más
peso. Dos párrafos se emparejan si son iguales o comparten bastantes palabras (una firma de 256 bits de cada uno). Un número con decimales es
una palabra. Un espacio o una coma sueltos entre dos cambios se juntan con ellos. En documentos muy largos se va por tramos, con 4 MiB como mucho.

## Pruebas

- `tests/test_compara_1061.c`: 3.000 parejas al azar y una de 6.000 párrafos: aceptar da siempre la otra versión y rechazar, la de antes. Y que
  el formato, los vínculos, los comentarios, las tablas y las imágenes de lo que no cambia se quedan.
- `tests/test_docgui_1061.c`: el botón **Revisar**, el menú, el cuadro de abrir y la orden.

La IA de las pruebas contesta un texto fijo: falta usarlo con el modelo de verdad.

Hace falta compilar (`make`). `docs/INDICE.md` no va en este parche (ver el 1060).
