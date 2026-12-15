#!/usr/bin/env python3
# SOMA_829_LECTURA: el modo lectura del navegador. Prueba de fuente; de punta a punta: 'navegador lectura' en QEMU.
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


br = lee("src/apps/browser.c")
lay = lee("src/apps/web_layout.c")
m = re.search(r"static int sw_fuera_lectura\(.*?\n\}\n", lay, re.S)
c = m.group(0) if m else ""
ck(all(t in c for t in ("WT_NAV", "WT_HEADER", "WT_FOOTER", "WT_ASIDE", "WT_FORM", "WT_BUTTON")), "fuera: menus, cabeceras, pies, laterales, formularios y botones")
ck("navigation" in c and "complementary" in c, "y sus roles ARIA")
ck("t.dentro = art ? art : mai;" in lay, "con <article> (o <main>), solo lo de dentro")
ck("lec_html" in br and "&lt;" in br, "el texto se escapa (no se cuela HTML de la pagina)")
ck("if (l == wu_strlen(p->title) && wu_strneq(q, p->title, l))" in br, "el titulo no se repite")
ck("(k == 12 || k == 'l' || k == 'L') && keyboard_ctrl_held() && keyboard_shift_held()" in br, "Ctrl+Mayus+L")
ck("if (k == 12 && !keyboard_shift_held())" in br, "Ctrl+L (la barra) no se lo come")
ck('wu_find(s_pg->url, "lectura_web.html")) { if (wp_can_back(s_pg)) q_push(J_BACK' in br, "otra vez: vuelve a la pagina")
ck("CM_LEC" in br and '"Modo lectura"' in br, "en el menu del boton derecho")
print("test_lectura_829: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
