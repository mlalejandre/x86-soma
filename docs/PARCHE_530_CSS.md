# Parche 530 — `CSS.supports`, `@supports` de verdad, `min()`/`max()`/`clamp()` con % y CSS anidado

<!-- SOMA_530_CSS -->

Puntos 6, 7 y parte del 8 del plan de `docs/NAVEGADOR_ANALISIS_523.md`.

## Los fallos

- **`CSS.supports()` devolvía siempre `false`.** Las webs que preguntan antes de usar algo tomaban el camino de emergencia.
- **`@supports` se aplicaba siempre**, también `@supports not (...)` y lo que pide propiedades que no existen. Se juntaban el
  camino moderno y el de emergencia.
- **`min()`, `max()` y `clamp()` que mezclan % con px elegían argumento suponiendo un contenedor de 800 px.**
  `width: min(100%, 300px)` en una columna de 120 px salía de 300 px, y `clamp(100px, 50%, 250px)` en 200 px salía de 250 en
  vez de 100. Es el patrón típico de los contenedores (`min(100%, 1200px)`) y de los rellenos adaptables.
- **CSS anidado** (`.a { … & .b { … } .c { … } @media (…) { … } }`): todo lo de dentro se perdía. Además, la regla de fuera
  se aplicaba a todo, con declaraciones mezcladas con selectores.

## El arreglo (`src/apps/web_css.c`, `web_css.h`, `web_layout.c`, `web_js_dom.c`, `web_js_prelude.h`)

- **`@supports`:** se evalúa la condición, con `not`, `and`, `or`, paréntesis anidados y `selector(...)`.
  - Una declaración vale si la propiedad existe en el motor.
  - Para `display` y `position` se mira además el valor: solo valen los que la maquetación sabe hacer, así que
    `display: subgrid` y `masonry` dicen que no.
  - Las propiedades propias (`--x`) siempre valen.
- **`CSS.supports(prop, valor)` y `CSS.supports("cond")`:** usan lo mismo (el nativo `__csssup`). Como en Chrome, una
  declaración sin paréntesis o sin cerrar también vale.
- **`min()`, `max()` y `clamp()` que mezclan % y px y ocupan todo el valor:** se guarda la expresión entera en un almacén común
  sin duplicados (4096 entradas). `struct wlen` lleva su número en el hueco de relleno que ya tenía, así que no ocupa más.
  - La maquetación la evalúa con el ancho de verdad del contenedor (`lenv` → `wc_expr_eval`).
  - Si el almacén se llena, queda la aproximación de antes.
  - El valor de un `parse_len` pasa de 96 a 200 caracteres (un `clamp()` largo no cabía).
- **CSS anidado:** una regla con bloques dentro se parte.
  - Las declaraciones propias van como una regla normal.
  - Cada regla de dentro lleva el selector combinado: `&` es el padre, y sin `&` queda «padre hijo» (vale también con
    `>`, `+` y `~`). Con varios padres se hacen todas las combinaciones, y la recursión llega a 8 niveles.
  - `@media`, `@supports` y `@layer` de dentro aplican sus declaraciones al selector de fuera.

Con `soma.weblayout=off` (o el modo seguro) todo queda como antes.

## Medidas (`tools/banco_web/www/css530.html`; igual que Chrome salvo dos diferencias de redondeo y de barra)

| | 529 | 530 | Chrome |
|---|---|---|---|
| `max(50%,120px)` / `clamp(100px,50%,250px)` en 200 px | 100 / 250 | 120 / 100 | 120 / 100 |
| `min(100%,300px)` / `clamp(...)` en 120 px | 300 / 250 | 120 / 100 | 120 / 100 |
| 7 reglas anidadas (`& .k`, `.m`, `&.z`, `> .d`, varios padres, `@media` dentro) | ninguna (1266 de ancho) | todas | todas |
| `@supports not (display:grid)` y `@supports (foo:bar)` | se aplicaban | no se aplican | no se aplican |
| `CSS.supports` (7 casos) | todo `false` | igual que Chrome | — |
| `sondas.html`: sondas iguales a Chrome (de 208) | 188 | 191 (`CSS.supports`, `clamp()`, anidado) | — |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_web_css_530` (anfitrión, ASan): `min`/`max`/`clamp` con %, en `width` y en `padding` y en `style=`; 7 formas de anidar; 8 `@supports`; `wc_supports` con condiciones bien y mal escritas | 28 comprobaciones, 0 fallos |
| `test_web_layout_181`, `test_web_estilos_351`, `test_web_paint_346`, `test_web_rem_346` | sin cambios, 0 fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, css, html, jsrun): 55 bien, ninguna falla |

Queda del punto 8: `@container`, columnas (`columns`) y `writing-mode`.
