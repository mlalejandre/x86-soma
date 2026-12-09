# Parche 673 — Pestañas y paneles en la Terminal

<!-- SOMA_673_PESTANAS -->

| Atajo | Qué hace |
|---|---|
| **Ctrl+T** | otra Terminal **en pestaña**, en la columna de esta (si flotaba, las dos pasan a la columna izquierda) |
| **Ctrl+D** | otra Terminal **al lado** (esta a un lado y la nueva al otro) |
| **Ctrl+AvPag / Ctrl+RePag** | la pestaña siguiente / anterior |

También con palabras en la Terminal: «nueva pestaña», «otra terminal», «divide», «al lado» (`tc_sinonimo`). Cerrar sigue
siendo `salir` o la ×. `help` lo cuenta.

No hay un gestor de pestañas nuevo: se usan las **columnas** (476) y las **pilas** (477) de Horizonte, que ya dibujan una pestaña
por ventana en el título, se pueden arrastrar y aparecen en la barra como «Terminal 3 +1» (`term_nueva`, `term_pestana_otra`,
al final de `gui_horizonte.c`). Cada Terminal tiene su sesión, su historial y su carpeta; la nueva empieza donde se estaba.

Arreglado al probarlo (con varias Terminales a la vez, antes también pasaba al abrir una segunda Terminal):
- Al cambiar de Terminal aparecía una línea «soma ~>» de más: la marca de «la última línea es el prompt» (`live_on`) era una
  para todas las sesiones; ahora es una por sesión (`term_ui.c`).
- El prompt con la carpeta (`term_set_prompt`) también es uno por sesión: las de detrás ya no enseñan «soma>» a secas.
- La sugerencia atenuada, la barra de buscar y lo que está en marcha solo se dibujan en la Terminal de delante (antes se colaban
  en las otras).

Pruebas: `tests/test_terminal_672.c` (las palabras); el resto, en QEMU.
