# Parche 1303: figuras que una página mete en un SVG

<!-- SOMA_1303_TROZOS -->

Va encima del 1302. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

Va aparte del plan: salió de una página del autor cuyo dibujo se veía vacío.

## Qué pasaba

Muchas páginas dejan un `<svg>` casi vacío y lo llenan con `innerHTML`. Dentro de un dibujo, `<circle …/>` se cierra solo; pero al leer ese trozo SOMA no miraba dónde iba y lo tomaba por HTML, donde esa barra no cierra nada. Cada figura
quedaba metida dentro de la anterior y solo se veía la primera.

## Qué cambia

- `innerHTML`, `outerHTML`, `insertAdjacentHTML`, `setHTMLUnsafe` y `createContextualFragment` leen el trozo según el sitio donde va: `<svg>`, `<math>` o, dentro de un `<foreignObject>`, otra vez HTML.
- `border-block`, `border-inline` y sus seis cortas de ancho, estilo y color. No se hacía caso de ellas, y faltaban las rayas entre secciones.
- Desplegables: el texto sigue a `text-align`; la flecha va a la misma distancia del borde que en Chrome, con las puntas suaves; el ancho y el alto automáticos, también como en Chrome.

## Pruebas

- `tests/web/1303/trozos.html` y `bordes.html`: catorce maneras de meter figuras, diecisiete bordes y cinco desplegables, con lo que da Chrome.
- La página del autor, al lado de Chrome: igual al cargar, al pulsar los botones, al arrastrar los anillos y en la tabla de dibujos. No va en el repositorio.

## Archivos protegidos

No toca ninguno.
