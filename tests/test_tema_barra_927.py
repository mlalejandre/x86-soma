#!/usr/bin/env python3
"""SOMA_927_TEMA_BARRA: con el tema claro, la barra (921) y los iconos de sysicon se pintan como el resto.
  - fb_fondo_rect (lo que hay entre las piezas de la barra sin imagen de fondo) pasa el color por el tema, como fb_clear: antes
    se quedaba en negro con el escritorio claro.
  - Los rellenos de los iconos (cajas, circulos y poligonos de sysicon, que escriben pixeles a mano) pasan por fb_tema_color,
    como las lineas (fb_line_aa): antes el cuerpo de la camara de la barra se quedaba claro sobre claro.
  - fb_tema_color es el mismo tema_c de las primitivas (no una copia que se pueda desviar)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
fallos = 0; n = 0
def ck(c, que):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
fb = (R / "src/drivers/fb.c").read_text()
m = re.search(r"void fb_fondo_rect\(.*?\n\}\n", fb, re.S)
ck(m and "color = tema_c(color, 0);" in m.group(0) and m.group(0).index("tema_c") < m.group(0).index("fast_fill_span"), "fb_fondo_rect: el color, con el tema, antes de rellenar")
ck(re.search(r"void fb_clear\(uint32_t color\) \{ fb_clear_c\(tema_c\(color, 0\)\); \}", fb) is not None, "fb_clear hace lo mismo")
ck("uint32_t fb_tema_color(uint32_t c) { return tema_c(c, 0); }" in fb, "fb_tema_color es tema_c")
ck("uint32_t fb_tema_color(uint32_t c);" in (R / "src/drivers/fb.h").read_text(), "fb_tema_color en fb.h")
si = (R / "src/ui/sysicon.c").read_text()
for f in ("r_circle", "r_rbox", "r_poly"):
    m = re.search(r"static void %s\([^)]*\)\n\{\n(.*?)\n" % f, si, re.S)
    ck(m and "rgb = fb_tema_color(rgb)" in m.group(1), f"{f}: lo primero, el color con el tema")
ck("fb_tema_color(I_col)" not in si, "las lineas de los iconos no se convierten dos veces (ya lo hace fb_line_aa)")
hz = (R / "src/ui/gui_horizonte.c").read_text()
ck("fb_fondo_rect(g.barra.x, g.barra.y, g.barra.w, g.barra.h, 0x00000000u)" in hz, "la barra repone el fondo con el negro del escritorio (que el tema aclara)")
print(f"{'FALLO' if fallos else 'ok '} test_tema_barra_927: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
