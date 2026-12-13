# Parche 766: fechas y nombres largos en Archivos

Marca: `SOMA_766_FECHAS`. Del plan de Archivos (`CLAUDE.md`, «Lo siguiente»), lo que salió en la auditoría del gestor.

## Lo que cambia

- **Fechas.** Archivos enseña cuándo se cambió cada archivo: una columna **Modificado** en la vista de lista (si la ventana
  mide al menos 620 px de ancho), con «Hoy 14:30», «Ayer 09:05», «3 dic, 18:20» o «3 dic 2024», y la fecha completa en el panel
  de detalles. Un clic en la cabecera ordena por fecha, lo nuevo primero (otro clic, al revés). Viene de exFAT (Mi unidad, la
  carpeta de ROM, los USB exFAT) y de los USB FAT; RamFS y BIGFS no la guardan.
- **Nombres y rutas largas.** Antes los nombres se cortaban a 63 bytes y las rutas a 159: con un nombre o una carpeta larga,
  Archivos apuntaba a otra ruta (abrir, renombrar o borrar podía fallar o tocar otra cosa). Ahora caben nombres de 255 bytes y
  rutas de 511, y lo que no cabe no se enseña (lo dice abajo) en vez de enseñarse con la ruta cortada. El cuadro de renombrar
  admite 255 bytes y se desplaza para que se vea el cursor. El escritorio abre rutas de hasta 511 bytes.
- Fuera el diagnóstico temporal del 273 que contaba las teclas en el cuadro de renombrar.

## Cómo está hecho

- `src/apps/fm_fecha.h` (puro): `fmf_txt` (relativa a hoy) y `fmf_completa`, con el formato DOS (fecha << 16 | hora) de exFAT y
  FAT. «Hoy» y «Ayer» salen de `hora_local()`, que Archivos lee al dibujar.
- `fm_item`: `name[256]`, `full_path[FM_PATH]` con `FM_PATH` 512 y `fecha`. `fm_largo()` salta lo que no cabe.
- `fl`: `col_fecha` y `has_fecha`; los tipos de orden `FM_SORT_DATE_ASC` y `FM_SORT_DATE_DESC`.

## Pruebas

- `tests/test_fm_fecha_766.c` (14): hoy, ayer (también con cambio de mes y de año), este año, otro año, bisiestos, fechas que no
  son y búferes cortos.
- `tests/test_fm_largos_766.py`: tamaños, fechas de exFAT y FAT, lo que no cabe, ordenar, la columna, los detalles y el cuadro.
