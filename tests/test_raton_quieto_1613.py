#!/usr/bin/env python3
"""SOMA_1613_RATON_QUIETO: pasear el puntero por una aplicacion no sube su version (y no la repinta) si no cambia nada, y un clic, soltar el
boton o la rueda la siguen subiendo. Mira el codigo de las ocho aplicaciones y ejecuta la cuenta de raton_quieto.h."""
import os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mal = n = 0
def ck(c, que):
    global mal, n
    n += 1
    if not c: mal += 1; print("  FALLO:", que)
APPS = {"coder_app.c": ("coder_app_mouse", "cd_ver"), "fm.c": ("fm_mouse", "fm_ver"), "imgview.c": ("imgview_mouse", "iv_ver"), "layout.c": ("layout_mouse", "ly_ver"),
        "notepad.c": ("notepad_mouse", "np_ver"), "pdfview.c": ("pdfview_mouse", "pv_ver"), "settings.c": ("settings_mouse", "st_ver"), "youtube.c": ("youtube_mouse", "yt_ver")}
for f, (fn, ver) in APPS.items():
    s = open(os.path.join(R, "src", "apps", f), encoding="utf-8").read()
    m = re.search(r"^int %s\([^{]*\)\n\{(.*?)^\}" % fn, s, re.M | re.S)
    ck(m and re.search(r"if \(raton_cambia\(r, .*\)\) \+\+%s;" % ver, m.group(1)) and "return r;" in m.group(1), "%s: %s no pasa por raton_cambia" % (f, fn))
    d = re.search(r"^static int %s_de\([^{]*\)\n\{(.*?)^\}" % fn, s, re.M | re.S)
    ck(d and not re.search(r"^    (\+\+%s|%s\+\+);" % (ver, ver), d.group(1).split("\n")[1] if d else "", re.M), "%s: sube la version nada mas entrar" % f)
# SOMA_1615_TERMINAL_QUIETA: la Terminal y Dibujar, que no pasan por raton_cambia
s = open(os.path.join(R, "src", "apps", "term_ui.c"), encoding="utf-8").read()
ck("int redraw = tu_resalta(mx, my) != tu_resalta(hover_x, hover_y);" in s and "if (redraw || left_held || drag) ++tu_ver;" in s, "la Terminal: cualquier movimiento sube la version")
ck("if (was) ++tu_ver;" in s, "la Terminal: el boton suelto sube la version en cada movimiento")
ck(s.count("in_rect(hover_x, hover_y") == 10, "la Terminal resalta algo mas (%d sitios): hay que anadirlo a tu_resalta" % s.count("in_rect(hover_x, hover_y"))
s = open(os.path.join(R, "src", "apps", "paint.c"), encoding="utf-8").read()
ck("if (is_down || drag != D_NONE || (in && (cur_x != x || cur_y != y))) ++pt_ver;" in s, "Dibujar: cualquier movimiento sube la version")
C = r'''
#include <stdio.h>
#include "raton_quieto.h"
int main(void) { int a = 0, m = 0;
  if (raton_cambia(0, 0, 0, &a)) m |= 1;                 /* un paseo */
  if (!raton_cambia(1, 0, 0, &a)) m |= 2;                /* resalta otra fila */
  if (!raton_cambia(0, 1, 0, &a)) m |= 4;                /* boton pulsado */
  if (!raton_cambia(0, 0, 0, &a)) m |= 8;                /* recien soltado */
  if (raton_cambia(0, 0, 0, &a)) m |= 16;                /* y otra vez de paseo */
  if (!raton_cambia(0, 0, -1, &a)) m |= 32;              /* rueda */
  return m; }
'''
with tempfile.TemporaryDirectory() as td:
    c, e = os.path.join(td, "p.c"), os.path.join(td, "p")
    open(c, "w").write(C)
    cc = os.environ.get("HOST_CC", "cc")
    ck(subprocess.run([*cc.split(), "-Wall", "-Werror", "-I" + os.path.join(R, "src", "apps"), c, "-o", e]).returncode == 0, "no compila")
    ck(os.path.exists(e) and subprocess.run([e]).returncode == 0, "la cuenta de raton_cambia")
print("test_raton_quieto_1613: %d comprobaciones, %d fallos" % (n, mal)); sys.exit(1 if mal else 0)
