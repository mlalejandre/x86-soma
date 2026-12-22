# Parche 966: las hojas de estilo modernas se entienden enteras

<!-- SOMA_966_HOJAS -->

## Qué fallaba

Las hojas actuales se apoyan en tres piezas que SOMA leía a medias:

- `@layer`: el contenido se aplicaba, pero sin tener en cuenta el orden de las capas.
- `@property`: se ignoraba. Tailwind 4 declara así unas 50 variables; sin su valor inicial, los degradados, las sombras y los desplazamientos no eran válidos y desaparecían.
- `@container`: las reglas de dentro se tiraban.

## Qué hace ahora

- **Capas**: cada regla recuerda la suya. `regla_clave` ordena por origen, capa, especificidad y aparición; con `!important` las capas cuentan al revés. Lo que no está en ninguna capa gana.
- **Variables declaradas**: `find_var` cae en el valor inicial, y las que no se heredan se quitan de la lista que ven los hijos (`vars_h`).
- **Contenedores**: la condición se mira en el contenedor más cercano (o en el que tiene ese nombre), con el tamaño que tuvo al maquetar. Si al maquetar cambia, se repite el cálculo, dos veces como mucho.

## Comprobado

- La página de prueba, igual en SOMA y en Chrome; los comprobadores de memoria, sin avisos.
- Una aplicación de ejemplo con React 19, Tailwind 4, Radix y Framer Motion se ve como en Chrome salvo detalles de colocación, que son lo siguiente.
