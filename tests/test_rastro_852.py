#!/usr/bin/env python3
# SOMA_852_RASTRO_RATON: el puntero de rescate (el que se mueve mientras la aplicacion esta ocupada, por ejemplo leyendo del
# pendrive) reponia el sitio viejo con el bufer de atras, que podia estar a medio pintar: rastro negro. Prueba de fuente; la de
# verdad es "pantalla rastro" en QEMU (con el parche: BIEN; sin el: MAL, 576 de 576 pixeles negros).
import os
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fallos = 0


def ck(cond, msg):
    global fallos
    if not cond:
        fallos += 1
        print("FALLO:", msg)


with open(os.path.join(RAIZ, "src/drivers/fb.c"), encoding="utf-8", errors="replace") as f:
    fb = f.read()
res = fb[fb.index("int fb_cursor_rescate("):fb.index("int fb_rastro_prueba(") if "int fb_rastro_prueba(" in fb and fb.index("int fb_rastro_prueba(") > fb.index("int fb_cursor_rescate(") else len(fb)]
ck("static uint32_t cur_bajo[" in fb, "hay copia de lo que hay debajo del puntero")
ck("cur_bajo[r * cursor_overlay_w + c] = vx >= 0" in fb, "el volcado guarda lo que tapa el puntero")
ck("fb_vram[off] = cur_bajo[r * cur_bajo_w + c]" in res, "el rescate repone el sitio viejo con la copia")
ck("fb_vram[(uint32_t)(vy * (int32_t)fb_cur_w + vx)] : 0" in res, "el sitio nuevo se lee de la pantalla")
ck("bajo ? cur_bajo[r * cursor_overlay_w + c] : fb_backbuffer[off]" in res, "el puntero se mezcla con lo que hay en pantalla")
print("test_rastro_852:", "FALLA" if fallos else "el puntero de rescate no usa el bufer de atras")
sys.exit(1 if fallos else 0)
