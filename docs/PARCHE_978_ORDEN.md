# Parche 978: menús, ventanas y avisos de las webs salen encima de lo que deben

<!-- SOMA_978_ORDEN -->

## Cómo funciona

Cada elemento posicionado, transparente o girado es una «capa». `orden_haz` recorre las cajas una vez y reparte las capas entre sus contextos, ya ordenadas. Al pintar el contenido normal las capas se saltan; se pintan cuando les toca, y el clic las mira al revés.

Una capa sin `z-index` no forma contexto, pero si nada de lo que lleva dentro se sale de su sitio se trata como si lo formara, porque el resultado es el mismo y cuesta menos.

## Qué falta

- `backdrop-filter`, `filter` y `mix-blend-mode` cambian el orden, como deben, pero su efecto aún no se dibuja.
- Un `z-index` en un elemento de línea sin caja propia no se tiene en cuenta.
