#!/usr/bin/env python3
"""SOMA_1607_RITMO: el ritmo del latido y la barra por franjas. La prueba de verdad es tests/prueba_ritmo_1607.py (en QEMU).
  - con todo quieto, el latido no espera lo que costo la ultima recomposicion entera; arrastrando o cambiando algo, como siempre;
  - la animacion de las solapas pinta su franja a ritmo de fotograma, y siempre un cuadro mas tras el ultimo;
  - la franja cuenta con el rotulo si el raton esta en la barra; lo que sale de ella (vista previa, Deshacer), entera;
  - el raton dentro de la barra no cambia la firma del latido (el resaltado va en la de la barra)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
n = fallos = 0
def ck(c, que):
    global n, fallos
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
def funcion(s, cab):
    i = s.find(cab); return s[i:s.find("\n}\n", i)] if i >= 0 else ""
gui = (R / "src/ui/gui.c").read_text(); hz = (R / "src/ui/gui_horizonte.c").read_text(); la = (R / "src/ui/gui_latido.c").read_text()
ck("if (hz_lq_quieto && !her_dragging && !her_resizing) p = 33u;\n                her152_period = (uint32_t)p;" in gui, "quieto: el latido a su ritmo")
ck("uint64_t p = h155_cost * (multi ? 2u : 4u);" in gui, "si cambia algo, el plazo sigue siendo el de lo que cuesta")
ck("if (hz_barra_anima(fb_get_width(), fb_get_height())) { HER_SYNC_WIN(); fb_present(); }" in gui and "if (hz_barra_tick())" not in gui, "el bucle pasa por hz_barra_anima")
a = funcion(hz, "static int hz_barra_anima(uint32_t W, uint32_t H)\n{")
ck("if (hz_barra_tick()) debe = 1;" in a and "if (t - ult < 15u) return 0;" in a, "a ritmo de fotograma")
ck("debe = hz_barra_en_marcha();" in a and a.index("debe = hz_barra_en_marcha();") < a.index("hz_barra_franja("), "se mira si sigue en marcha antes de pintar: siempre hay un cuadro final")
for q in ("her_dragging || her_resizing", "!hz_barra_sobre()", "hz_tip_on || hz_tip_borra", "hz_pv_abierta", "hz_dh_hay()"): ck(q in a, "entera con " + q)
ck("hz_barra_franja(0, hz_barra_arriba ? 0 : (int32_t)H - alto, (int32_t)W, alto)" in a, "de lado a lado: la solapa escondida deja su pestana")
r = funcion(hz, "static void hz_barra_repinta(uint32_t W, uint32_t H)\n{")
ck("const int tip = hz_tip_on || hz_raton_barra(g_mouse_x_s, g_mouse_y_s, 0);" in r and "(tip ? 72 : 0)" in r, "la franja cuenta con el rotulo que va a salir")
ck("hz_barra_franja(" in r and "her_refresh_zona(" not in r, "la franja se puede comprobar")
f = funcion(hz, "static int hz_barra_franja(int32_t x, int32_t y, int32_t w, int32_t h)\n{")
ck("!hz_barra_en_marcha()" in f and "hz_late_comp = 0;" in f, "con una solapa en marcha no se compara")
m = funcion(la, "static uint64_t hz_lq_raton(void)\n{")
ck("!hz_dh_vivo() && hz_barra_sobre() && !hz_pv_abierta && hz_raton_barra(mx, my, 0)" in m, "el raton en la barra")
ck(re.search(r"hz_tip_borra = 0;\n\s+const int32_t alto = hz_barra_alto\(H\) \+ HZ_SOLAPA_F \+ 2 \+ 72;", hz) is not None, "borrar el rotulo: su franja")
print(f"{'FALLO' if fallos else 'ok '} test_ritmo_1607: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
