# Parche 967: cada cosa en su sitio

<!-- SOMA_967_MAQUETA -->

## Qué fallaba

Al comparar 176 trozos de página habituales con Chrome, 68 quedaban distintos: barras que no llegaban abajo, cosas sin centrar, columnas de más o de menos, altos del 100 % que no contaban, textos un píxel más abajo.

## Qué hace ahora

- **Flex** (`web_flex.inc`): el reparto de la norma, con mínimos, máximos y redondeo que no se acumula; varias líneas con `align-content`; márgenes automáticos; lo estirado cuenta como alto definido para los porcentajes de dentro.
- **Rejilla** (`web_flex.inc`, `web_pistas.inc`): pistas con mínimo y máximo, `fit-content`, `min-content`, `max-content`, `auto-fill` y `auto-fit`, filas y columnas implícitas, líneas y zonas con nombre, `dense`, y las abreviadas `grid` y `grid-template`.
- **Sin repetir trabajo**: cada caja recuerda lo que midió y dónde quedó. Cuarenta flex uno dentro de otro se maquetan sin que el tiempo se dispare.
- **Absolutos**: porcentajes sobre el contenedor entero, márgenes automáticos en los dos ejes y posición natural cuando no se dice otra.
- **Letra**: lo que sube y baja cada fuente sale de la propia fuente. `line-height` guarda milésimas.
- **En línea**: cada `<span>` tiene su caja, `position: relative` lo mueve y los subíndices quedan donde deben.
- **Imágenes y SVG**: conservan la proporción antes de cargar.
- **Selectores**: hasta ocho clases y seis atributos por elemento. Antes, a partir de tres y dos, el resto se olvidaba.
- Los controles de formulario no heredan la letra de la página, como en los demás navegadores.

## Límites

- Las medidas siguen siendo píxeles enteros. Donde Chrome acumula fracciones (interlineados de 22,4 píxeles) puede haber uno o dos píxeles de diferencia en un texto largo.
- `subgrid` se trata como si no estuviera.

## Comprobado

- 196 casos, con un píxel de margen, en SOMA y en Chrome.
- Una aplicación de ejemplo (React, Tailwind, Radix): el menú y el diálogo salen casi idénticos a los de Chrome.
