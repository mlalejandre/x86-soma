#!/usr/bin/env python3
"""SOMA_949_MONTAJE_AGIL: Montaje pinta solo lo que se mueve y el latido del escritorio no rehace lo que no ha cambiado.
dock_pisa (gui_dock.c) se saca del fuente y se ejecuta con ventanas al lado del dock; lo demas, que las piezas esten en su sitio."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
lee = lambda p: (R / p).read_text(encoding="utf-8")
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
def fun(s, cab):
    i = s.find(cab + "\n{"); return s[i:s.find("\n}\n", i) + 3] if i >= 0 else ""
d, h, l, g, m = (lee(p) for p in ("src/ui/gui_dock.c", "src/ui/gui_horizonte.c", "src/ui/gui_latido.c", "src/apps/montaje_gui.c", "src/apps/montaje.c"))
pisa = fun(d, "static int dock_pisa(const struct her_win_node *w)")
ck(pisa, "dock_pisa")
C = r"""
#include <stdint.h>
#include <stdio.h>
struct her_win_node { uint32_t x, y, w, h; }; struct dock_g { int32_t x, y, w, h; int abajo; };
enum { DOCK_FUERA = -1, HZ_CJ_F = 14 };
static int gui_bloqueo_activo, gui_pp_activo, dock_hover = DOCK_FUERA, dock_menu_abierto, frac = 1024; static uint64_t dock_anim_t;
static uint32_t fb_get_width(void) { return 1920; } static uint32_t fb_get_height(void) { return 1080; }
static int arr_activo(void) { return 0; } static int dock_fraccion(void) { return frac; }
static void dock_g_actual(struct dock_g *g) { g->x = 1690; g->y = 1020; g->w = 230; g->h = 60; g->abajo = 1; }
static void dock_pestana(const struct dock_g *g, int32_t H, int32_t *x, int32_t *y, int32_t *w, int32_t *h) { (void)g; *x = 1780; *y = H - 8; *w = 60; *h = 8; }
""" + pisa + r"""
#define CK(c, t) do { n++; if (!(c)) { f++; printf("  FALLO: %s\n", t); } } while (0)
int main(void) { int f = 0, n = 0; struct her_win_node a = { 20, 100, 1632, 960 }, b = { 20, 100, 1660, 960 }, c = { 1400, 700, 500, 300 }, e = { 20, 100, 1800, 975 };
    CK(!dock_pisa(&a), "al lado del dock, sin tocarlo (Montaje recien abierto): no esta tapada");
    CK(dock_pisa(&b), "bajo la curva de la union: si");
    CK(!dock_pisa(&c), "acaba 20 puntos por encima: no");
    dock_hover = 1; CK(dock_pisa(&c), "con un icono senalado, la etiqueta cae encima: si"); dock_hover = DOCK_FUERA;
    dock_menu_abierto = 1; CK(dock_pisa(&c), "con su menu abierto: si"); dock_menu_abierto = 0;
    frac = 0; CK(!dock_pisa(&b), "escondido, la pestana queda lejos: no"); CK(dock_pisa(&e), "escondido, encima de la pestana: si");
    printf("dock_pisa: %d comprobaciones, %d fallos\n", n, f); return f; }
"""
cc = os.environ.get("HOST_CC", "cc").split()
if shutil.which(cc[0]):
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / "a.c").write_text(C)
        r = subprocess.run(cc + ["-O1", "-w", "-o", t + "/a", t + "/a.c"], capture_output=True, text=True)
        ck(r.returncode == 0, "dock_pisa compila suelta: " + r.stderr[:300])
        if r.returncode == 0:
            r = subprocess.run([t + "/a"], capture_output=True, text=True); print(r.stdout, end=""); ck(r.returncode == 0, "dock_pisa")
la = fun(h, "static void hz_barra_late(uint32_t W, uint32_t H)")
ck(0 <= la.find("hz_tip_on || hz_tip_borra || hz_pv_abierta || hz_dh.tipo") < la.find("f != hz_late_firma") < la.find("her_refresh_zona(b.x - F"), "barra: con un rotulo o una vista previa, entera; con la misma firma, solo el boton de SOMA")
ck("montaje_gui_arrastrando()" in l, "latido: arrastrar dentro de Montaje no obliga a recomponer")
rn = fun(g, "void montaje_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)")
ck("base_firma == f" in rn and "repon(&R_TL)" in rn and "repon(&W)" in rn, "Montaje: lo que no cambia sale de la copia")
ck("montaje_miniatura_cerca(" in g and "V.hecho_p == V.pedido_t" in m, "Montaje: la miniatura mientras llega el fotograma")
print(f"test_montaje_agil_949.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
