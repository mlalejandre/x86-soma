# Parche 965: fondos, bordes y sombras como en Safari

<!-- SOMA_965_PINTURA -->

## Qué fallaba

El fondo era un color, una imagen o un degradado de dos colores en vertical u horizontal. Los radiales y cónicos se imitaban con uno vertical. Había un solo radio para las cuatro esquinas, un borde redondeado solo podía tener un color y las sombras eran franjas aproximadas.

## Qué hace ahora

- **Lectura** (`web_pintura.inc`): `background` y sus partes se guardan como listas y, al acabar la cascada, se convierten en capas (`struct wfondo`), que comparten todos los elementos iguales. `border-radius` guarda ocho medidas.
- **Dibujo** (`web_fondo.inc`), por filas de píxeles y en punto fijo:
  - Degradados con una tabla de 1024 colores, mezclados con su transparencia. Paradas en %, px o ángulo, puntos medios y repetidos.
  - Curvas con ocho medidas por fila: bordes suaves también en esquinas elípticas.
  - Bordes: el anillo entre dos curvas, cada lado con su color y la junta en diagonal. Rayas y puntos con el mismo reparto que Chrome.
  - Sombras: la campana de Gauss, por fuera y por dentro, hasta ocho por caja.
  - `background-clip: text`, `-webkit-text-fill-color` y `outline`.
- El recorte de `overflow` con esquinas redondeadas es suave y ya no tiene tope de tamaño.
- Las animaciones de 964 mueven también las posiciones de fondo, las esquinas y las listas de sombras.

## Límites

- Los degradados se mezclan siempre en sRGB: `in oklch` se acepta, pero no cambia la mezcla.
- `border-style: double`, `groove` y `ridge` se dibujan lisos.

## Comprobado

- La página de prueba y una muestra de 27 cajas, comparadas con Chrome: las diferencias se quedan en el suavizado de algún borde.
- Los comprobadores de memoria, sin avisos.
