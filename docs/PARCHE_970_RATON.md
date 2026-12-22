# Parche 970: el ratón de las páginas, de verdad

<!-- SOMA_970_RATON -->

## Qué fallaba

Al motor le llegaba un único mensaje, "clic", cuando ya había terminado. Pulsar, mover con el botón pulsado y soltar no existían para la página. Tampoco la rueda ni el botón derecho.

## Cómo queda

- **`browser.c`** manda cada fase (`J_RATON`, `W3C_CLICK` con `a[5]`): pulsar al pulsar, soltar al soltar aunque el ratón no se mueva, salir de la vista y menú.
- **`web_raton.inc`** reparte los sucesos en el orden de los navegadores: `pointer*` antes que `mouse*`, y `out`, `leave`, `over`, `enter` al cambiar de elemento. El clic es del elemento común a donde se pulsó y donde se soltó.
- **`web_js_raton.js`**: `setPointerCapture`, `offsetX`, `getModifierState` y arrastrar y soltar con `DataTransfer`.
- Mover el ratón no cuesta nada en una página que no lo escucha: se mira en una tabla antes de llamar a JavaScript.
- Debajo del contenido sigue estando `<html>`, como en Chrome.
- Dos pruebas antiguas (818 y 819) miraban el texto exacto del código viejo: ahora miran el nuevo.

## Comprobado en SOMA

En QEMU, con ratón y teclado: deslizador, dibujo en un lienzo, arrastrar una tarjeta, rueda, menú propio y escribir con negrita en una caja editable.

## Qué falta

- Arrastrar archivos de SOMA a una página.
- La imagen de lo que se arrastra no acompaña al puntero.
