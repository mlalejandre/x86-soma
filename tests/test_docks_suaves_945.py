#!/usr/bin/env python3
"""SOMA_945_DOCKS_SUAVES: que la barra (gui_horizonte.c) y el dock (gui_dock.c) usan la animacion y la espera de horizonte_geom.h
(probadas en test_docks_suaves_945.c) y miran el raton tambien cuando esta quieto."""
import sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
b = (R / "src/ui/gui_horizonte.c").read_text(encoding="utf-8"); d = (R / "src/ui/gui_dock.c").read_text(encoding="utf-8")
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
def fun(s, cab):
    i = s.find(cab + "\n{"); return s[i:s.find("\n}\n", i)] if i >= 0 else ""
act = fun(b, "static int hzb_actualiza(void)")
ck(0 <= act.find("int de = hzb_fraccion(p);") < act.find("hzb_obj[p] = v;"), "barra: la fraccion de ahora se mira antes de cambiar el destino")
act = fun(d, "static int dock_actualiza(void)")
ck(0 <= act.find("int de = dock_fraccion();") < act.find("dock_vis_obj = v;"), "dock: la fraccion de ahora se mira antes de cambiar el destino")
ck("hz_anim_frac(hzb_desde[p]" in b and "hz_anim_frac(dock_desde" in d, "los dos siguen desde donde estaban")
ck("hz_espera_borde(&hzb_borde[p], llama && !mouse_left_held()" in b, "barra: espera en el borde y nada agarrado")
ck("hz_espera_borde(&dock_borde, llama && !boton" in d, "dock: espera en el borde y nada agarrado")
t = fun(b, "static int hz_barra_tick(void)")
ck("hz_barra_mueve(g_mouse_x_s, g_mouse_y_s" in t and "!her_dragging && !her_resizing && !arr_activo()" in t, "barra: tambien con el raton quieto")
t = fun(d, "static int dock_tick(void)")
ck("dock_mueve(g_mouse_x_s, g_mouse_y_s, mouse_left_held()" in t and "dock_pulsa == DOCK_FUERA" in t, "dock: tambien con el raton quieto")
ck("dock_fraccion() > 0 && dock_hit(" in d, "dock escondido: pasar por su sitio no lo saca")
ck("if (!hzb_dedo()" in fun(d, "static int dock_toque(int32_t mx, int32_t my, uint32_t W, uint32_t H)"), "dock: el toque cerca del borde, solo con el dedo")
print(f"test_docks_suaves_945.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
