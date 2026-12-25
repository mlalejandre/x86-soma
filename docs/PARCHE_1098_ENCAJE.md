# SOMA_1098_ENCAJE - lo que se veia mal en webs de verdad

Se han abierto webs reales desde SOMA (en QEMU), se ha guardado cada pagina tal como la tenia SOMA y se ha comparado caja por caja con Chrome.
Esto es lo que salia distinto. Vale para quien navega a mano, no solo para el modo autonomo.

## Webs que no funcionaban

- **Lo de dentro de un `<template>`** no salia en `innerHTML` ni se copiaba con `cloneNode`. Vue saca de ahi sus `<template v-if>`: instant-gaming.com
  encontraba 12 juegos y no ensenaba ninguno.
- **Un `<svg>` sin cerrar** se cierra con el primer `<div>`, como dice la norma. gog.com entera quedaba dentro de un dibujo de 0 x 0: pantalla gris.
- **Angular (Zone.js)**: `MutationObserver`, `IntersectionObserver` y otras 25 interfaces ensenan sus metodos con `for in`, y un `onload` u `onclick`
  redefinido por la pagina avisa una vez. Avisaba dos.
- **`Intl` de verdad** (`web_js_intl.js`): `formatToParts`, monedas, unidades, rangos, fechas largas, `normalize()` y orden alfabetico con acentos. De 590
  comprobaciones, 577 dan lo mismo que Chrome; en espanol, ingles, frances y portugues, todas. trivago.es ponia "ES - undefined".

## Maquetacion

- **Absoluto dentro de un enlace en linea** (`<a>` con `position: relative` y `::before`): se mide con lo que ocupa el enlace. Se media con la
  pagina entera y, en Google Vuelos, un enlace invisible del pie se quedaba con todos los clics.
- **Bloque al lado de un flotante**: si no cabe, baja. Se estrechaba: la primera semana del calendario salia encima de la segunda. Su margen se mete
  debajo del flotante y su ancho en % es el del bloque, no el del hueco.
- **Flotantes que se salen de su bloque**: van encima del fondo del bloque siguiente, y reciben el clic. "Aceptar cookies" de aemet.es no se podia pulsar.
- **`flex: 31%`** crece (lo que no se dice en `flex` vale 1). **`flex-shrink: 1000`** y `flex-grow: 9999` ya no se dan la vuelta.
- **Encoger algo con `height: 100%`** en una columna flex: lo minimo es su contenido. Un `height` en % no se estira.
- **Campos con el ancho en %** no imponen su ancho a la fila. **`height: 100%`** vale tambien en un flotante.
- **`position: relative` en celdas** y **`justify-self` en bloques**.
- **`subgrid`**, `gap: normal`, columnas de texto con su ancho y su hueco, y `em` y `ch` en `@container`.
- **`max-height` y `min-height` en %**, tambien en imagenes. `<svg width="1em">`. Un boton de alto fijo con algo dentro de `height: 100%`.
- **`initial`, `unset` e `inherit`** en casi todas las propiedades (`web_inicial.inc`).
- **Tablas** con columnas en % o con `table-layout: fixed`. `vertical-align: text-top`, `text-bottom` y `bottom`.
- **Lo que una caja recorta no ensancha la pagina**: salia una barra horizontal de mas.
- Una esquina redonda que se sale por la derecha de la ventana ya no sale negra.

## HTML, JavaScript y letras

- **`<template shadowrootmode>`** (arbol sombra declarado en el HTML), con `attachShadow` sobre el.
- **`<label for>` dentro de un arbol sombra**: el "Solo ida" de renfe.com no se marcaba al pulsar su rotulo.
- **`<script charset="ISO-8859-1">`** en una pagina UTF-8, y `TextDecoder` con ISO-8859-15, -2, -5, -7, -9, KOI8-R y Windows-125x: AEMET ponia "s?b." y
  Renfe "CHAMART?N".
- Lo escondido con `visibility: hidden` ya no recibe clics por su texto.
- La consola de la pagina recibe el teclado aunque el panel de SOMA este abierto.

## Pruebas

Las paginas `tests/web/*_1098.html` dan los mismos numeros en SOMA y en Chrome. `python3 tests/test_motor_web_959.py 1098`

## Falta

`web_page.c` esta protegido y no se ha tocado. Ahi quedan: `label.click()` desde JavaScript dentro de un arbol sombra, `content: url()` en un elemento
corriente y `getComputedStyle` de `flex`, de `gap` con dos valores y de `top` en %.

Distinto de Chrome todavia: el tamano de letra se redondea a pixeles enteros y un bloque no se parte entre dos columnas. Por la pasarela del emulador no
pasan las peticiones con permiso previo (CORS con OPTIONS): el buscador de wallapop.com no se ha podido probar.
