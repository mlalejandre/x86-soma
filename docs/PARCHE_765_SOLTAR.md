# Parche 765: soltar archivos en las aplicaciones

Marca: `SOMA_765_SOLTAR`. Cuarto paso del plan de Archivos y arrastrar y soltar (`CLAUDE.md`, «Lo siguiente»), sobre el núcleo
del 764.

## Lo que se puede hacer

Lo que se arrastra desde Archivos se puede soltar en otras ventanas. La tarjeta junto al puntero dice qué pasará y, si la
aplicación no lo acepta, «Aquí no»:

| Ventana | Qué acepta | Al soltar |
|---|---|---|
| Terminal | cualquier archivo o carpeta | pega las rutas en la línea de órdenes donde está el cursor (con comillas si llevan espacios) |
| Chat de SOMA | hasta 6 archivos | los adjunta a la pregunta, como el clip |
| Correo | un archivo de Mi unidad o /tmp (hasta 20 MB; nunca configuración ni claves) | lo adjunta al correo que se está escribiendo o abre uno nuevo con él |
| Bloc de notas, editor de código | hasta 8 archivos de texto o código (txt, md, csv, json, py, c, html...) | los abre, cada uno en su ventana |
| Visor de imágenes | hasta 8 imágenes (png, jpg, gif, bmp, webp, svg) | las abre |
| SOMA Paint | una imagen (png, jpg, bmp, gif) | la abre |
| Lector de PDF | hasta 8 PDF | los abre |

Las carpetas solo se aceptan en el Terminal (y en Archivos, 764). Lo de BIGFS no se abre en las aplicaciones.

## Cómo está hecho

- `gui_arrastre.c`: `arr_app_accion(app)` dice qué haría cada aplicación según las rutas (todas tienen que valer) y
  `arr_entrega(app)` lo hace al soltar. La tarjeta enseña `g_arr.accion` («Abrir», «Adjuntar», «Pegar la ruta», «Mover aquí»...).
- Correo: `correo_arr_adjunta()` (al correo que se escribe, o a uno nuevo) con las mismas reglas que `correo_redactar_adjunto()`,
  ahora juntas en `adj_valida()`. Correo solo lleva un adjunto: si ya había uno, se cambia y lo dice.
- Chat: `chat_arr_adjunta()`, como el clip (`anade_adjunto`).
- Terminal: las rutas entran en `cur_cmd` en la posición del cursor y se repinta al soltar.

## Pruebas

- `tests/test_soltar_765.py`: qué acepta cada aplicación, qué hace al soltar, Correo y el chat con sus reglas, Terminal con
  comillas y el repintado.
