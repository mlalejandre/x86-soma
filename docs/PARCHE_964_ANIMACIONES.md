# Parche 964: las páginas se mueven

<!-- SOMA_964_ANIMACIONES -->

## Qué fallaba

SOMA reconocía `transition` y `animation`, pero solo para avisar a la página de que «ya habían acabado». Nada se movía: las ruedas de carga estaban quietas, los menús aparecían de golpe y `element.animate()` no hacía nada.

## Qué hace ahora

- **Lectura** (`web_css.c`): `@keyframes` (y `@-webkit-keyframes`), las doce propiedades de `transition` y `animation` como listas completas, y `@starting-style`.
- **Mezcla** (`web_mueve.inc`): las propiedades se agrupan (`AG_OPACITY`, `AG_TRANSFORM`, `AG_WIDTH`...). `wc_difiere` dice qué grupos cambian entre dos estilos y `wc_mezcla` calcula el punto intermedio. Los colores se mezclan con su transparencia; las transformaciones, función a función o por matriz. Todo en punto fijo.
- **Reloj** (`web_anim.inc`): cada elemento que se mueve guarda su estilo sin animar y sus tramos. Al recalcular estilos se ve qué ha cambiado y desde dónde; en cada cuadro se pone el valor que toca.
  - Solo dibujo (opacidad, transform, colores, sombras): se repinta, sin maquetar.
  - Tamaños y márgenes: se maqueta, sin recalcular estilos.
  - Tamaño de letra: se recalcula todo.
- **JavaScript** (`web_js_anima.js`): `Animation`, `KeyframeEffect`, `getAnimations()`, `finished`, pausa, marcha atrás, velocidad, `commitStyles()`.
- `getComputedStyle` da el valor de este instante y las listas de `transition-*` y `animation-*`. La opacidad 0 ya no se lee como 1.
- Filas de rejilla con `0fr` a `1fr`: el truco habitual para desplegar un bloque sin saber su alto.

## Límites

- Se mezcla lo que SOMA sabe dibujar. `filter`, `clip-path` y los trazos de dentro de un SVG no se animan todavía.
- El color de un icono SVG se redibuja en cada paso; con muchos iconos a la vez puede ir más lento.

## Comprobado

- `tests/web/964_animaciones.html`: SOMA 52/52, con los comprobadores de memoria 52/52 y Chrome 52/52.
- 6000 elementos en transición a la vez: la página sigue respondiendo.
- `soma.anima=off` lo apaga.
