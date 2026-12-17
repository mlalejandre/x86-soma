# Parche 859 — navegar por otras webs

Después de ChatGPT (858) se pasó el navegador por un grupo de sitios reales en el banco del anfitrión (la página y sus scripts
reales, ver el doc 858): vuejs.org, svelte.dev, react.dev, nextjs.org, bbc.com, marca.com, rtve.es, duckduckgo.com,
Wikipedia en inglés y en español, Google, MDN, YouTube y ChatGPT. Lo que fallaba y se arregla aquí:

## Motor de JavaScript

- **Plantillas anidadas** (`web_js_parse.c`): una plantilla dentro de `${...}` dentro de otra plantilla se recorría con un
  contador plano. Una tercera plantilla con `}` dentro, como `` a.css`${f(`${(`}`,x)}`}` `` (styled-components en la BBC), la
  cerraba antes de tiempo: «plantilla sin cerrar». Ahora el salto es recursivo (`tpl_salta` / `tpl_codigo`).
- **Módulos con muchos nombres** (`web_js_module.c`): las listas `import {…}` y `export {…}` tenían un tope de 64 nombres. vuejs.org
  exporta 85 desde `runtime-core` y los nombres a partir del 65 llegaban como `undefined` («g no es una función»). Ahora se recorren
  en dos pasadas, sin tope.
- **`RegExp.$1`…`$9`, `lastMatch`, `leftContext`, `rightContext`, `lastParen` e `input`** (anexo B): los usa el gadget
  WikiMiniAtlas de Wikipedia. El motor guarda la última coincidencia (`rt->re_ult`).
- **`sort`, `reverse` y `fill` genéricos** sobre objetos con `length` (jQuery hace `sort.call(objetoJQuery, f)` en
  `uniqueSort`; en Wikipedia daba «método de Array llamado sobre un objeto que no es array»).
- **`Reflect.construct`** comprueba que el destino y `newTarget` son constructores (una flecha, un método o una función
  asíncrona lanzan `TypeError`, como en los navegadores): el código de react.dev lo usa para saber si hay clases nativas.
- **`performance.measure(n, 'navigationStart')`** y los demás nombres de `PerformanceTiming` valen 0.
- **`then` respeta `constructor[Symbol.species]`** y `Promise[Symbol.species]` existe. core-js comprueba eso y, si falla,
  sustituye `Promise` por la suya, que no tiene `allSettled` (lavanguardia.com: «allSettled no es una función»).
- **El `prototype` perezoso de una función es propio**: asignar `Hija.prototype = …` después de
  `Object.setPrototypeOf(Hija, Madre)` (tslib) ya no se pierde cuando `Madre.prototype` es de solo lectura. En Twitch,
  `ObservableQuery` de Apollo no heredaba de `Observable` («Observable cannot be called as a function»). Y
  `"prototype" in flecha` es falso: Preact (el aviso de cookies de Didomi en lavanguardia, marca y elmundo) fallaba en
  `A.prototype.render`.
- **`Date.prototype.getYear` / `setYear`** (AppMeasurement de Adobe en rtve.es).
- **Eventos `error` y `unhandledrejection` en `window`**: no existían. Ahora un error sin capturar (script, temporizador,
  tarea, oyente) dispara un `ErrorEvent`, y una promesa rechazada sin manejar, un `PromiseRejectionEvent`. También se llama a
  `window.onerror(mensaje, fuente, línea, columna, error)`. Si un oyente llama a `preventDefault()` (o `onerror` devuelve
  `true`), no se escribe en la consola. El motor llama a `__errHook` (`js_error_event` en `web_js_lib4.c`), sin recursión.

## DOM

- **CSSOM**: `<style>.sheet`, `<link rel=stylesheet>.sheet` y `document.styleSheets` no existían. styled-components (BBC) lanzaba
  su error 17 y emotion no podía insertar reglas. Las reglas de un `<style>` se leen de su texto. `insertRule` y `deleteRule`
  reescriben ese texto una sola vez por ráfaga (en una microtarea), porque el motor de estilos solo lee el texto.
  Reescribirlo en cada `insertRule` agotaba la memoria del documento con los miles de reglas de la BBC. `cssRules` se guarda
  en caché mientras no cambian las reglas.
- **Interfaces por etiqueta**: los hijos de `<svg>` son ya `SVGAElement`, `SVGPathElement`, `SVGGElement`… (heredan de
  `SVGGraphicsElement` y `SVGElement`). `<track>`, `<source>`, `<picture>`, `<time>`… tienen su interfaz `HTMLxxxElement` si el
  prólogo la crea (`proto_extra` en `web_js_dom.c`). El `<a>` de SVG da `href` como `SVGAnimatedString` (vitepress usa
  `href.animVal`). Se añaden `SVGAnimatedString` y compañía.
- **`<track>.track`** (TextTrack sin cues), **`video.textTracks`** y **`addTextTrack`** (svelte.dev).
- **`script.innerHTML` y `style.innerHTML`** son texto crudo: el stub de `__tcfapi` de la BBC (`r<t;r++`) ya no se analiza como
  HTML.
- **`offsetParent`**: `body` y `html` dan `null` (antes `body.offsetParent` era `body` y los bucles
  `do { e = e.offsetParent } while (e)` de sticky-js en lavanguardia.com no acababan: «tiempo de ejecución excedido»).
- **`navigator.getBattery()`** se resuelve como un equipo enchufado (los medidores no capturan el rechazo).
- **`iframe.contentWindow`** ya no es `null` mientras el marco está en el documento. Es una ventana mínima de otro origen
  (`postMessage` sin destino, `parent`, `top`). `contentDocument` sigue siendo `null`.
- **`performance.getEntries()[0]`** es la entrada `navigation` (`type: 'navigate'`), como en los navegadores (marca.com).

## Banco del anfitrión

El banco (`ythost`, fuera del repositorio) ahora ejecuta los módulos y los `defer` después de analizar el documento, como
`web_page.c`. También ejecuta los scripts que la página inserta aunque el DOM ya los haya marcado. Por eso react.dev y la BBC
parecían fallar sin hacerlo.

## Resultado en el banco

Sin errores: vuejs.org (solo el aviso de hidratación de Vue), svelte.dev, react.dev, nextjs.org, bbc.com, Wikipedia,
Google, MDN, YouTube, ChatGPT, duckduckgo.com, Twitch, w3schools y docs.github.com. Quedan algunos fallos de terceros en marca.com, rtve.es y elmundo.es. Spotify se queda en una recursión sin fin al arrancar (pendiente) (medidores y
anuncios que piden `PushManager` o respuestas JSON que no llegan).

ChatGPT necesita unos 1,3 GiB de montón JS. Casi todo son los árboles de 20 MiB de módulos: el intérprete guarda unos 30 bytes
por cada byte de código. Hay sitio de sobra dentro del tope de 3 GiB del portátil de 16 GB, pero hace falta bajarlo en un
parche aparte.

## Pruebas

- `tests/test_web_js_188.c`: grupos TPL, MOD, CSSOM, SVG, ERR, RXS, ARR, YEAR, NAV, SCR e IFR, RCON, PERF, SPEC, PROT y OFFP del 859 (180 casos).
