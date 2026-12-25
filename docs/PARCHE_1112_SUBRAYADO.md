# SOMA_1112_SUBRAYADO - los subrayados, como en los demas navegadores

El informe del 1109 listaba propiedades CSS que las webs usan y SOMA no conocia. Estas son las que se ven en casi cualquier pagina, porque van en los enlaces.

## Que cambia

- `text-decoration-color`: muchas webs esconden la raya de un enlace poniendola transparente y la ensenan al pasar el raton. SOMA la pintaba siempre.
- `text-decoration-style`: `double`, `dotted`, `dashed` y `wavy`; y `text-decoration-thickness` y `text-underline-offset`. Tambien dentro de `text-decoration: underline dotted red 2px`.
- `caret-color`: el color de la rayita de escribir en campos y en textos editables.
- **Donde va la raya**: el subrayado quedaba un punto mas abajo de lo debido, y desde letra de 20 era mas fino. Se ha medido Chrome con letra de 10 a 64 y ahora coincide el punto y el grosor de las tres
  rayas (por debajo, tachado y por encima).
- `getComputedStyle` y `CSS.supports` responden lo mismo que Chrome.

## Lo que no hace

- La raya no se interrumpe al cruzar las letras que bajan (`text-decoration-skip-ink`).
- Un hijo con otro color subraya con el suyo; Chrome usa el del elemento que puso la raya.
- Al cambiar de color con una transicion, salta en vez de ir poco a poco.

## Pruebas

`tests/web/subrayado_1112.html` (en `tests/test_motor_web_959.py`): valores calculados y rayas punto a punto, con lo que da Chrome.
