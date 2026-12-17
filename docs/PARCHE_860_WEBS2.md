# Parche 860 — más webs: Alpine.js, Spotify, Twitch y periódicos

Segunda ronda por sitios reales en el banco del anfitrión, después del 859: Twitch, Spotify, Ars Technica, lavanguardia.com,
elmundo.es, CNN, The Verge, eltiempo.es y Wallapop.

## Arreglos

- **`with` y `this`** (`web_js_run.c`): dentro de `with (obj)`, una llamada `f()` que se resuelve en `obj` recibe `obj` como
  `this`, como en los navegadores. Alpine.js evalúa sus expresiones con `with (scope)` y los métodos de `x-data` usan
  `this.campo`. En arstechnica.com daba `false` o «isCategoryExcluded no está definido» (131 errores; ahora 4, de terceros).
- **Contenido de los `<template>`**: pasa a su fragmento (`content`) antes de que corra ningún script y otra vez en
  `DOMContentLoaded`. Antes los hijos seguían en el árbol hasta que alguien leía `content`; al moverlos, los MutationObserver
  veían nodos nuevos y Alpine (`x-teleport`) evaluaba expresiones fuera de su `x-data`.
- **`template.content` usa los accesores nativos de Node**: React Aria redefine `HTMLTemplateElement.prototype.firstChild` y
  `appendChild` a partir de `content`, y `content` → `firstChild` → `content` no acababa. Spotify se quedaba en «Maximum call stack
  size exceeded» al arrancar; ahora arranca.
- **`iframe.contentWindow` hereda de la ventana**: los scripts que sacan funciones nativas «limpias» de un marco
  (`iframe.contentWindow.Date`, `JSON`…, como hace el píxel de TikTok) las encuentran. `document` sigue siendo `null`.
- **Los métodos de `console` son enumerables**, como en los navegadores (el registro de Piano en elmundo.es copia
  `Object.keys(console)` y luego llama a `count`).

## Resultado en el banco

Twitch sin errores y Spotify arranca (queda un error de Redux de la propia página). En Ars Technica quedan 4 errores de
terceros: uno es otra recursión sin fin, pendiente de mirar.

## Pruebas

- `tests/test_web_js_188.c`: grupos WITH, TPL, IFRW y CON del 860 (184 casos).
