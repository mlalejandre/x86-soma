#!/usr/bin/env python3
# SOMA_808_MEZCLA_JUSTA: lo que la ventana translucida de arriba acaba de pintar ella sola (entera, por trozos, un cuadro del juego) se
# mezcla siempre al volcar, sin solapes; asi el latido ya no tiene que recomponer entero detras de cada repintado (la regla del 803
# solo queda si no cabe). Prueba de fuente; la de verdad: make banco-escritorio BANCO_ARGS="--compara --ventanas
# 'archivos,terminal,calculadora,megadrive ventana' --antes 'escritorio opacidad 85'": identica a un latido completo.
import os
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0


def ck(cond, msg):
    global ok, fallos
    if cond:
        ok += 1
    else:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


def funcion(src, cab):
    i = src.find(cab)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j + 3]


fb = lee("src/drivers/fb.c")
pon = funcion(fb, "static void tr_fz_pon(int32_t x0, int32_t y0, int32_t x1, int32_t y1)\n{")
ck("menos lo que ya esta" in pon and "tr_fz_lleno = 1" in pon, "lo apuntado no se solapa (cada punto, una vez), y si no cabe se dice")
pr = funcion(fb, "static void tr_present(void)\n{")
ck(pr.find("tr_forzar = 1;") >= 0 and pr.find("tr_forzar = 1;") < pr.find("dirty_rects[i].x0"), "al volcar, primero lo recien pintado y despues lo sucio")
ck("tr_fzn = 0; tr_fz_lleno = 0;" in pr, "y la lista se vacia en cada volcado")
ck("!tr_forzar && c == tr_last" in fb, "lo recien pintado no se salta aunque coincida con lo ya mezclado")
tb = funcion(fb, "void fb_tr_begin(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha)\n{")
ck("tr_fz_pon(zx0, zy0, zx1, zy1)" in tb, "la zona del 807 usa la misma lista")
g = lee("src/ui/gui.c")
ck("(void)fb_tr_fuerza((int32_t)wx, (int32_t)wy, (int32_t)ww, (int32_t)wh); hz_lq_arriba_pintada" in g, "la ventana de arriba pintada entera, toda apuntada")
ck(g.count("her_md_pinto();") >= 2, "los trozos y el cuadro del juego de Consolas, apuntados")
md = lee("src/apps/md_app.c")
ck("g_npinto = nd;" in md and "g_pinto[g_npinto++] = (struct pp_r){ g_rap_dx, g_rap_dy, dw, dh };" in md, "Consolas dice lo que pinto")
ck("!pp_esq(x, y, w, h, x0, y0, x1, y1)" in md, "los trozos no se juntan hasta tocar una esquina (si no, se pintaba entera)")
lat = funcion(lee("src/ui/gui_latido.c"), "static void hz_lq_arriba_pintada(uint64_t now)\n{")
ck("!fb_tr_fuerza_ok()" in lat, "la regla del 803 solo si no cupo")
print("test_mezcla_808: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
