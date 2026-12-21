#!/usr/bin/env python3
"""SOMA_944_PICOS_BARRA: los "piquitos" (las curvas de fuera de la solapa de SOMA, a la izquierda, y de la del reloj, a la derecha)
quedan debajo de la franja de la barra y la barra guardada (480) no los lleva. Se mira que se pinten tambien cuando sale la barra
guardada, con los mismos numeros que hz_solapa, y que sobre el fondo se reponga antes lo de debajo. Visto en QEMU: antes faltaban
justo despues de arrancar y aparecian al cambiar la hora."""
import re, sys
from pathlib import Path
s = (Path(__file__).resolve().parent.parent / "src/ui/gui_horizonte.c").read_text(encoding="utf-8")
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
i_def = s.find("static void hz_solapa_picos(const struct hz_barra_g *g, uint32_t H)\n{")
cuerpo = s[i_def:s.find("\n}\n", i_def)]
ck(i_def > 0, "hz_solapa_picos existe")
ck("hz_cj_curva(x, yo, k ? -1 : 1, arriba, F, HZ_BARRA_FONDO);" in cuerpo, "la misma curva que hz_solapa (ei: +1 en x; ed: -1 en x + w)")
ck("int32_t F = hv < HZ_CJ_F ? hv : HZ_CJ_F;" in cuerpo and "yo = arriba ? hv : (int32_t)H - hv" in cuerpo, "mismo F y mismo lado de fuera que hz_solapa")
ck("g->estado.x + g->estado.w : g->soma.x" in cuerpo, "SOMA por su izquierda y el estado por su derecha")
ck("if (fondo) fb_fondo_rect(bx, by, F, F, 0x00000000u);" in cuerpo and "fondo = hz_barra_auto && her_num_windows == 0" in cuerpo,
   "solo sobre el fondo del escritorio se repone lo de debajo")
hz = s[s.find("static void hz_solapa(int32_t x, int32_t w, int32_t h, int32_t hv, uint32_t H, int ei, int ed)\n{"):]
hz = hz[:hz.find("\n}\n")]
ck("if (ei) hz_cj_curva(x, yo, 1, arriba, F, HZ_BARRA_FONDO);" in hz and "if (ed) hz_cj_curva(x + w, yo, -1, arriba, F, HZ_BARRA_FONDO);" in hz,
   "hz_solapa sigue pintandolas igual (si cambia, hay que cambiar hz_solapa_picos)")
blit = s.find("fb_blit(g.barra.x, g.barra.y, hz_bc, g.barra.w, g.barra.h, g.barra.w);")
ck(blit > 0 and s.find("hz_solapa_picos(&g, H);", blit) < s.find("return;", blit), "la barra guardada pinta los piquitos antes de volver")
ck("if (hz_barra_auto && her_num_windows == 0) hz_solapa_picos(&g, H);" in s, "la barra entera, sobre el fondo repuesto")
print(f"test_picos_barra_944: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
