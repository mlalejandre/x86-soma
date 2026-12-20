# Parche 916 — Las funciones del framebuffer que no pintan, una vez

<!-- SOMA_916_STUBS_FB -->

Octavo de la lista de mejoras, en pequeño.

## El problema

Las pruebas del anfitrión que pintan ventanas (Documentos, Calculadora, Correo, Consolas...) compilan la aplicación con un
framebuffer de mentira, y cada una llevaba su copia de todas las funciones de `fb.h` que usa la aplicación. Cuando el núcleo añade
una función nueva y una aplicación la usa, se rompen al enlazar todas las pruebas que la compilan, hasta añadirla en cada una:
`test_mdapp_372` se rompió así por tres funciones vacías del barrido. `fb_damage` estaba copiada, idéntica, en 28 pruebas.

## Qué cambia

- `tests/stubs_fb_nada.c`: las funciones de `fb.h` que **no pintan**: `fb_damage` (marcar zonas sucias), las de la pantalla de
  verdad (`fb_hw_width`, `fb_hw_height`, `fb_get_info`), las del barrido y la medida (`fb_medida_cero`, `fb_medida_lee`,
  `fb_linea_fisica`) y `fb_juego_cuadro`. Las 28 pruebas lo enlazan (en su línea del Makefile) y ya no las definen.
- Las que **pintan** (rellenar, recortar, letras, sombras, capas) siguen en cada prueba: no son iguales (unas guardan capturas,
  otras cuentan llamadas, otras no hacen nada), y juntarlas sería un cambio grande para poco.
- Regla en `CLAUDE.md`: una función nueva de `fb.h` que no pinta va a `tests/stubs_fb_nada.c`.

## Pruebas

- Las 28 pruebas pasan igual que antes (compiladas y ejecutadas una a una) y `mac_check` las enlaza como en el Mac de GitHub.
- `tests/test_stubs_fb_916.py` (en `make test`): cada función de `stubs_fb_nada.c` está declarada en `fb.h`, y ninguna de las
  pruebas que lo enlazan la vuelve a definir.
