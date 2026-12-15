#!/usr/bin/env python3
# SOMA_830_BUSCAR: buscar en la pagina como Chrome. Prueba de fuente; la logica y el pintado en tests/test_web_buscar_830.c; de punta
# a punta: 'navegador buscar' en QEMU.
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
html = lee("src/apps/web_html.c")
ck("if (wd_al_liberar) wd_al_liberar(d);" in html and "wd_al_liberar = bus_olvida;" in lay, "al liberar un documento se olvidan sus coincidencias (sin punteros colgando)")
ck("bus_pinta(P, b, f, x + f->x, by);" in lay and lay.find("bus_pinta(P, b, f, x + f->x, by);") < lay.find("sel_pinta(P, b, f, x + f->x, by);"), "las coincidencias se pintan antes que la seleccion")
ck("0xFFFF9632u : 0xFFFFE066u" in lay, "la actual en naranja, las demas en amarillo")
ck("#define BUS_MAX 500" in lay, "como mucho 500")
m = re.search(r"static void find_key\(int k, const char \*u, int un\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck(c.count("q_push(J_BUSCA") >= 4, "se busca al escribir y al borrar; Intro y Esc tambien")
ck("keyboard_shift_held() ? -1 : 1" in c, "Mayus+Intro: la anterior")
ck('"Sin resultados"' in br and '" de "' in br, "'3 de 12' o 'Sin resultados'")
ck("if (!s_find_open) { s_find_len = 0;" in br, "Ctrl+F empieza vacia")
ck("MIX(s_find_gen);" in br, "entra en la huella del dibujo")
print("test_buscar_830: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
