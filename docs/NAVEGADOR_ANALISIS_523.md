# El navegador de SOMA frente a Chrome: qué falta y en qué orden se arregla

<!-- SOMA_523_NAVEGADOR -->

Análisis del parche 523. No se ha comparado leyendo el código de Chromium (30 millones de líneas), sino **midiendo lo mismo en
los dos**: el mismo banco de pruebas (`tools/banco_web/`) abierto en Chrome 158 (sin interfaz, en el anfitrión) y en el navegador de
SOMA (en QEMU), más un corpus de 98 bibliotecas reales de npm pasadas por el analizador de JavaScript de SOMA. Cada punto de la lista
sale de una prueba que falla en SOMA y pasa en Chrome, o de una medida.

## Lo que ya hace bien (y no hace falta tocar)

- De 207 sondas de lenguaje, API web, DOM y CSS, **183 dan lo mismo que en Chrome**: clases con campos privados, generadores, async,
  BigInt, Proxy, Intl, expresiones regulares modernas, fetch/XHR/URL/Blob, IndexedDB, observadores, Custom Elements, Shadow DOM,
  grid y flex con gap, `aspect-ratio`, `:has()`, `@layer`, `@supports`, variables, `calc()`, `min()`...
- React 18, Preact + htm, jQuery 3 (DOM, eventos, `animate`, `ajax`), Bootstrap 5 (rejilla, botones, `collapse`), Bulma (680 KB de CSS),
  lodash y dayjs funcionan como en Chrome.
- Tras los dos arreglos del parche 523, el analizador de JavaScript se traga 90 de las 98 bibliotecas del corpus sin un solo error
  (TypeScript, Babel, three.js, d3, echarts, pdf.js, mermaid, tinymce...). De las 8 restantes, 6 son módulos ES cargados como
  script clásico (Chrome también da error) y las 2 de video.js no acabaron de ejecutarse en 30 s en la prueba del anfitrión, sin
  error de sintaxis.

## Lo que falta, por prioridad

### Fluidez y velocidad (lo que más se nota)

| # | Fallo | Medida | Parche |
|---|---|---|---|
| 1 | La rueda no responde mientras el motor ejecuta un script, analiza CSS o decodifica imágenes | en una portada con anuncios, 1,7 s de media hasta que la vista se pinta (peor 2 s) | **523** |
| 2 | Concatenar cadenas (`s += x`) es cuadrático | 50 000 vueltas: 5,5 s (Chrome: 3 ms) | 524 |
| 3 | Con cabecera fija o pegajosa (casi todas las webs actuales) cada paso de rueda obliga a repintar la página entera | ~290 ms por paso en QEMU; sin cabecera, 0 (se corre el fotograma) | 525 |
| 4 | El intérprete de JavaScript es lento en bucles (árbol, sin compilar) | bucle de 2 M vueltas: 440 ms (V8 sin JIT: 30 ms) | 533 (un tercio menos de trabajo; compilar, más adelante) |

### Compatibilidad

| # | Falta | Efecto | Parche |
|---|---|---|---|
| 5 | Canvas 2D no pinta (`getContext('2d')` existe pero no dibuja) | Chart.js, gráficas, juegos, firmas, editores de imagen: lienzo en blanco | 526 (hecho) |
| 6 | `CSS.supports()` | las webs que preguntan antes de usar una propiedad toman el camino de emergencia | 530 (hecho) |
| 7 | `clamp()` | muy usado en tamaños de letra adaptables: textos y anchos sin aplicar | 530 (hecho) |
| 8 | CSS anidado (`&`), `@container`, columnas (`columns`), `writing-mode` | maquetaciones modernas descolocadas | anidado: 530 (hecho); columnas: 534 (hecho); `@container` y `writing-mode`, pendientes |
| 9 | Alpine.js no arranca | webs hechas con Alpine o htmx + Alpine: sin interactividad | 531 (hecho) |
| 10 | `Path2D`, `OffscreenCanvas`, `createImageBitmap` | lo mismo que 5, en bibliotecas gráficas más nuevas | 526 (hecho) |
| 11 | WebAssembly, MediaSource, Service Worker, Shared Worker, geolocalización, `ClipboardItem` | vídeo en streaming (MSE), apps web instalables, juegos/editores en WASM | grandes; más adelante |

### Interfaz del navegador (lo que Chrome trae y SOMA no)

Zoom de página (Ctrl + / Ctrl − / Ctrl 0), marcadores, página de historial, buscar en la página con Ctrl+F (hoy es «/»), más de
6 pestañas y pestañas en segundo plano que no se descarten, consola de JavaScript para ver los errores de la página, selección de
texto con el ratón para copiar, modo privado. Se irán haciendo después de los de arriba, empezando por el zoom, Ctrl+F y la consola.

## Cómo se mide

`tools/banco_web/` (ver `prepara.sh`): un servidor que sirve las páginas y apunta lo que cada una informa, las sondas
(`sondas.html`), una página por biblioteca (React, Vue, Preact, jQuery, Alpine, Bootstrap, Bulma, Chart.js, marked/lodash/dayjs) y
páginas largas con fotos y scripts pesados. En SOMA, `navegador medidas` dice cuánto tardó la vista en pintarse tras cada
desplazamiento.
