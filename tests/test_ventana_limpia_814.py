#!/usr/bin/env python3
# SOMA_814_VENTANA_LIMPIA: una ventana nueva nace sin las marcas de la que ocupo antes su hueco (cajon, maximizada, en columna).
# Antes, tras abrir Ajustes o el Calendario como cajon desde la barra, la siguiente ventana nacia como cajon y un clic en otro sitio
# del escritorio la cerraba ("recoger el cajon"). Prueba de fuente.
import os
import re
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


fot = lee("src/ui/gui_fotograma.c")
i = fot.find("int idx = her_num_windows++;")
j = fot.find("her_win_tam_inicial(cur_w, cur_h);", i)
ck(0 < i < j, "her_open_app crea la ventana en el hueco idx")
tramo = fot[i:j]
for c in ("cajon", "max", "col"):
    ck("her_windows[idx].%s = 0;" % c in tramo, "la ventana nueva nace sin '%s' de la anterior" % c)
# solo el cajon (gui_cajon.c) pone la marca, y despues de abrir la ventana
todos = ""
for d in ("src/ui",):
    for f in sorted(os.listdir(os.path.join(RAIZ, d))):
        if f.endswith(".c"):
            t = lee(os.path.join(d, f))
            for m in re.finditer(r"(->|\.)cajon\s*=\s*1", t):
                todos += f + " "
ck(todos.strip() == "gui_cajon.c", "solo gui_cajon.c marca una ventana como cajon (%s)" % todos.strip())
caj = lee("src/ui/gui_cajon.c")
ck("v->cajon = 1;" in caj, "hz_cajon_sitio la marca (despues de abrirla)")
# las ventanas se quitan compactando la lista: el hueco de la ultima se queda con lo que tenia
gui = lee("src/ui/gui.c")
ck("SOMA_814_VENTANA_LIMPIA" in fot, "marca del parche")
print("test_ventana_limpia_814: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
