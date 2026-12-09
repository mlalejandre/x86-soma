# Parche 660 — Cada orden, un bloque: si falló, cuánto tardó y copiar su salida

<!-- SOMA_660_BLOQUES -->

- Cuando una orden **falla**, el `>` de su línea se pone en **rojo** (en verde las que salen bien), para encontrarla de un
  vistazo al subir por la Terminal.
- Si **tardó un segundo o más**, lo dice detrás, atenuado: `soma ~> comprimir g.zip grande.bin  (10 s)`.
- El botón **Copiar** (y «Copiar» del menú), sin nada seleccionado, copia **la salida de la última orden**, sin colores
  («Copiada la salida de la última orden»). Con algo seleccionado, como siempre.

Vale para las órdenes de primer plano y las de segundo plano. `tc_replace_id`, `tc_raw_id` y `tc_text_range`
(`term_core.c`, en `tests/test_termcore.c`) cambian una línea ya escrita y sacan el texto de un tramo;
`term_bloque_fin` (`term_ui.c`) cierra el bloque.
