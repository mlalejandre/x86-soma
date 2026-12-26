# SOMA_1126_TABLAS - las tablas, los fondos de página y los iconos, como en Chrome

Tanda de webs de otro estilo: enciclopedias, documentación, webs antiguas y de la administración, puestas al lado de Chrome. Casi todo lo que salía mal era de tablas, o de cosas que las webs de ahora
usan poco y las de siempre mucho.

## Tablas

- **Bordes juntos** (`border-collapse: collapse`). Solo contaban los bordes de las celdas, así que un `tr { border-bottom: 1px solid }`, lo más corriente en una tabla con renglones, no se veía. Ahora cada raya de
  la rejilla la gana la celda, la fila, el grupo de filas, la columna, el grupo de columnas o la tabla, por el orden de CSS 2: `hidden` quita la raya; si no, la más ancha; a igual ancho, el estilo que más se ve;
  a igual estilo, la de más adentro. Está en `web_tabla.inc`. La raya guarda de quién es, no su color, para que un cambio de color no obligue a recolocar.
- **Títulos** (`caption`, `display: table-caption`). Van fuera del borde, encima o debajo según `caption-side`, y no ensanchan la tabla más que por su palabra más larga. El pie de las fotos de cualquier wiki
  (mediawiki.org) salía encima de la foto.
- **`<col>` y `<colgroup>`**: ancho, fondo y bordes. Una `<col>` suelta abre su `<colgroup>`, como manda la norma, y `col:first-child` acierta.
- **Fondos de fila y de grupo**: en las celdas, no en el hueco entre ellas, y también imágenes y degradados.
- `frame`, `rules` y `background` (atributos), `empty-cells`, el alto de una tabla estirada por un flex (se reparte entre sus filas) y su línea base.

## Bordes

`double`, `groove`, `ridge`, `inset` y `outset` se pintaban lisos. Ahora, con los tonos de Chrome, medidos en 20 colores. Una `<hr>` ya no es un caso aparte.

## La imagen de fondo de la página

La imagen de fondo de `<body>` o de `<html>` **no se pedía nunca**: las imágenes de fondo se piden cuando se pintan a la vista, y el fondo de la página se pinta antes de decir que se está pintando. Los
degradados y los colores sí salían, y por eso no se había visto. `getComputedStyle` da ahora la dirección entera.

## Iconos

- Un `<svg>` con `viewBox` y sin medidas, dentro de algo que se ajusta a su contenido (un botón en una barra), no cuenta para su ancho. SOMA contaba 300 puntos: en jodrellbank.net las flechas del menú tapaban la web.
  Sin `viewBox`, mide 300 x 150. `min-width` y `min-height` ponen el otro lado con su proporción.
- Varias `@font-face` con el mismo nombre son una sola letra, también sin `unicode-range`: la «FontAwesome» de Font Awesome 6 son cuatro archivos y solo se usaba el último, así que faltaba la mitad de los iconos.
- `<object data="logo.svg">` y `<embed>` con una imagen se ven. Si un `<object>` no es ni imagen ni documento (un Flash), se ve lo que lleva dentro, que para eso está.

## Lo demás

- `<br clear="all">` y `br { clear: both }` no limpiaban los flotantes.
- **Renglones acabados en retorno de carro.** Un guion así (nationalgeographic.com.es) se perdía entero en su primer comentario `//`. El programa, el HTML y el XML los leen ahora como salto de línea, y en
  JavaScript acaban renglón también U+2028 y U+2029.
- El banco de pruebas descifra Brotli, como el sistema: hay servidores que lo mandan se pida o no.
- `ejecutar.py`: `core/mem.c` se había quedado fuera del respaldo de las fuentes en el disco, por lo que ha crecido el navegador (lo encontró la batería completa, con el 1125). Ahora ceden antes el JavaScript
  pasado a `.h` y las tablas de letras, que se generan con una herramienta. El módulo de arranque las lleva siempre todas.

## Pruebas

Bloque 1126 de `tests/test_motor_web_959.py`: ocho páginas con lo que da Chrome y una de bordes y fondos, por el color de 40 puntos (el cuadro entero sale igual, sin un punto distinto).
`tests/test_srcfs_pack.py`: 42 de 42.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_net.c`, `src/apps/web_page.c`. <!-- SOMA_1130 -->

## Lo que se ha visto y queda

- `</b>` con un párrafo abierto dentro (berkshirehathaway.com) cierra también el párrafo. Falta el emparejado de etiquetas cruzadas de la norma.
- Un `<svg>` con proporción dentro de un `inline-flex` de alto fijo debería ensancharlo.
- `getComputedStyle(img).display` da `inline-block`, no `inline`.
