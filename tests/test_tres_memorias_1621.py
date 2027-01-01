#!/usr/bin/env python3
"""SOMA_1621_TRES_MEMORIAS: tres cosas del volcado con cambio de bufer (src/drivers/fb.c) que no deben volver. Lo que cuestan se mide en QEMU con
tests/prueba_banco_intel_1619.py; aqui, deprisa y sin QEMU, que siguen en su sitio.
    python3 tests/test_tres_memorias_1621.py"""
import os, re, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
s = open(os.path.join(R, "src", "drivers", "fb.c"), encoding="utf-8").read()
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
def fn(cab):
    i = s.index(cab); j = s.index("\n}\n", i); return s[i:j]
d = fn("static void cb_dano(")
ck("fb_damage" not in d and "drawn_rects" not in d and "rect_add(dirty_rects" in d, "lo que le falta a una memoria se vuelca, pero no se apunta como dibujado (se sumaria otra vez a las demas)")
t = fn("static void vram_toma(")
ck("thread_yield()" in t, "quien espera la llave de la pantalla cede: la puede tener un hilo de su mismo nucleo")
p = s[s.index("static void fb_present_real(void)\n{"):]; p = p[:p.index("\n}\n")]
ck(p.index("cb_atras = cb_elige();") < p.index("struct cb_rect suyos[") < p.index("cb_empieza_en("), "lo que cambia en el cuadro se apunta despues de elegir memoria, que puede ceder")
m = re.search(r"if \(pun && !dirty_count && (.*?)\) \{", p); ck(m and all(x in m.group(1) for x in ("!cb_fin", "al_dia", "lleno", "nsobre", "fb_halo_activos()", "cb_puede()")), "el cuadro sin nada que copiar solo se salta si lo que se ve ya es el dibujo")
print("test_tres_memorias_1621:", "bien" if not mal else "%d fallos" % mal); sys.exit(1 if mal else 0)
