# Parche 1316: lo que fallaba en webs de verdad

<!-- SOMA_1316_VIVO -->

Va encima del 1315. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Los fallos sueltos que salieron al abrir webs en vivo (apartado 5.1 del plan), cada uno por su causa. Casi todos eran una cosa pequeña del motor que rompía muchas páginas.

## Qué fallaba y dónde

| Web | Qué era | Ahora |
|---|---|---|
| vscode.dev | `Function.prototype` no se podía llamar | El editor entero (se quedaba en 34 elementos) |
| Mapas de Google (flightradar24 y otras) | Lo mismo | Sin el error; el mapa carga sin pasar por él |
| notion.com, deepl.com (error 418 de React) | `Intl.Segmenter` cortaba las palabras en cada letra con acento; `localeCompare` ordenaba los alfabetos por su código | Lo que calcula la página coincide con lo que manda su servidor |
| codesandbox.io | Un `XMLHttpRequest` síncrono hacía correr las promesas pendientes a mitad de otro código | Sin error |
| elconfidencial.com | `(5).__proto__` no era `Number.prototype` | Sin error |
| squoosh.app, geogebra.org | No había `navigator.serviceWorker` | Existe, y `register()` se rechaza como en Chrome sin permiso |
| Avisos de cookies de Transcend (Notion) | Buscan en las clases (`Response.prototype.json`, `DOMImplementation.prototype.createDocument`, el `get` de `window.document`) lo que aquí estaba en cada objeto | Sin error |

## Lo demás que ha salido al mirarlo

- **Las promesas esperan a que acabe el código de fuera** (`rt->nido`): un `<script>` metido desde otro o un `click()` ya no las adelantan.
- **`isSecureContext` era siempre falso.** Ahora es cierto con https, en archivos y en `localhost`.
- **`MessageChannel`**: los mensajes pasaban sin copiarse y se perdían si aún no había quien escuchara. Tiene su clase, `start()` y `close()`; y van en cuanto se puede, sin el milisegundo de `setTimeout`: 2.000 idas y vueltas, de 2.240 ms a 32. `window.postMessage` también copia, y respeta el destino.
- **Nombres antiguos de los sucesos**: `e.srcElement`, `e.returnValue = false`, `e.cancelBubble = true`, `e.wheelDelta`, `e.fromElement` no existían. Y el suceso `formdata`.
- **`compareDocumentPosition`** recorría el documento entero en cada pregunta y con nodos de texto se equivocaba. Ahora es del motor (`M_ORDEN`).
- **`document.evaluate`** (XPath 1.0) entero, en `web_js_mas.js`.
- **`Intl`**: fechas relativas en francés, alemán, italiano, portugués y catalán, y cortas en español e inglés; `Intl.Locale` con alfabeto y opciones; `supportedLocalesOf` ya no dice que sí a todo.
- Atributos de HTML 4 como propiedades (`td.vAlign`, `hr.noShade`, `body.link`…), `HTMLScriptElement.supports`, `getModifierState`, `ReportingObserver`, `CookieChangeEvent`.
- `JSON.parse` contaba la posición del error desde el final.

## Pruebas

`tests/web/1316/`: ocho páginas, 260 líneas iguales que en Chrome. En `test_motor_web_959.py`, grupo 1316. El arranque de una página vacía cuesta lo mismo.

En el banco, `BANCO_CAMBIA` vale también con `BANCO_REPITE`: se puede poner un chivato en el script de una web grabada.

## Lo que queda

- **twitch.tv**: el error que queda es de su comprobación contra robots; no se ha investigado, a propósito.
- **diagrams.net** y las diferencias de Vue en **justwatch.com**: sin aclarar.
- Los puertos que se pasan a un worker llegan sin otro extremo (como antes): por eso no arrancan las extensiones de vscode.dev.
- `Intl` en japonés, polaco y neerlandés: siguen saliendo como en inglés.

## Archivos protegidos

Ninguno.
