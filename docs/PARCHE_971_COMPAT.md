# Parche 971: lo que las páginas esperan encontrar

<!-- SOMA_971_COMPAT -->

## Cómo se ha buscado

Dos comparaciones con Chrome 158. La primera, todos los objetos globales y sus propiedades. La segunda, 30 bibliotecas y 100 páginas completas de npm, mirando errores y diferencias de imagen.

## Qué estaba mal

- **Lenguaje.** `super.x = v` daba error. `arguments[0] = v` no hacía nada. `` String.raw`\u...` `` no se analizaba. Las expresiones con mitades de par (`[\ud800-\udbff][\udc00-\udfff]`, las de emojis) no encontraban nada. `map` de una lista con otro prototipo daba el tipo que no era.
- **`"transform" in el.style`** era siempre falso: así comprueban las bibliotecas de animación lo que hay. Ahora hay una tabla con los 741 nombres de Chrome (`web_css_nombres.h`).
- **`children` y `getElementsByClassName`** eran listas fijas: `while (l.length) quita(l[0])` no acababa nunca. Ahora están vivas y son `HTMLCollection`, no `Array`.
- **`DOMParser`** devolvía un objeto que imitaba un documento. Ahora es un documento (`wd_doc_nuevo` en `web_html.c`), y el XML tiene su propio lector.
- **`<template>`**: su documento era la propia página. De ahí el fallo de DOMPurify.
- **Módulos**: un `await` suelto no hacía esperar a quien lo importaba; los workers no podían ser módulos ni leer blobs de la página.

## Qué falta

- SVG desde JavaScript (`getBBox`, `createSVGPoint`...): va en su propio parche.
- Validación de formularios.
- WebSocket, `crypto.subtle`.
