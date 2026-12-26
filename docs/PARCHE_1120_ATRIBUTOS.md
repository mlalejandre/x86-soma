# SOMA_1120_ATRIBUTOS - setAttributeNS ponia el nombre donde no era

Encontrado al guardar un video de pexels.com: donde va el reproductor salia una franja y debajo un hueco gris.

## Que pasaba

- `setAttributeNS(espacio, nombre, valor)` tomaba el espacio por el nombre: `setAttributeNS(null, "d", "M0 0")` ponia un atributo llamado `null` con valor `d`. Lo mismo `getAttributeNS`, `removeAttributeNS` y
  `hasAttributeNS`. Asi dibujan sus SVG muchas graficas y mapas, y asi rellena sus plantillas el reproductor de Mux y todos los hechos con media-chrome.
- `for (const a of el.attributes) a.value = ...` no cambiaba el elemento, y quitar atributos mientras se recorren no se notaba.
- `class Plantilla extends DocumentFragment` creaba un fragmento corriente, sin los metodos de la clase. Igual con `Text` y `Comment`.
- `new Text()` decia «undefined».

## Que cambia

Las cuatro llamadas, como en Chrome. Cada atributo es un nodo (`Attr`): el mismo objeto cada vez, con su `value` atado al elemento, su `localName`, `prefix` y `namespaceURI`. `el.attributes` se recorre viva. Lo creado
con `new` es de la clase que lo pide. El reproductor de pexels.com se ve y se maneja.

## Pruebas

`tests/web/atributos_1120.html` (bloque 1120 de `tests/test_motor_web_959.py`): 19 casos, con lo que contesta Chrome.

## Lo que no hace

`setAttributeNS(null, "xlink:href", ...)` tendria que dar error y se acepta. `class X extends Document` no se puede crear.
