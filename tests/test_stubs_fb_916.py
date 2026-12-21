#!/usr/bin/env python3
"""SOMA_916_STUBS_FB: las funciones del framebuffer que no pintan viven en tests/stubs_fb_nada.c, una sola vez.
Comprueba que ninguna prueba que lo enlaza las vuelve a definir (eso rompe al enlazar, y en el Mac de GitHub) y que todas las
funciones de stubs_fb_nada.c estan declaradas en src/drivers/fb.h con esa misma forma."""
import os
import re
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
stubs = open(os.path.join(RAIZ, "tests", "stubs_fb_nada.c"), encoding="utf-8").read()
fbh = open(os.path.join(RAIZ, "src", "drivers", "fb.h"), encoding="utf-8").read()
mk = open(os.path.join(RAIZ, "Makefile"), encoding="utf-8").read()
nombres = re.findall(r"^[a-z_0-9 ]+?\b(fb_[a-z_0-9]+)\(", stubs, re.M)
fallos = 0
for n in nombres:
    if not re.search(r"\b" + n + r"\(", fbh):
        print("  FALLO: " + n + " no esta en fb.h"); fallos += 1
# SOMA_927: la prueba de cada linea que enlaza el doble, este donde este en la linea (el 926 puso tests/stubs_selector.c en medio
# en 16 de ellas y la cuenta bajo de 29 a 13)
pruebas = sorted(set(m.group(1) for l in mk.split("\n") if "tests/stubs_fb_nada.c" in l for m in [re.search(r"(tests/test_[a-z0-9_]+\.c)", l)] if m))
for t in pruebas:
    s = open(os.path.join(RAIZ, t), encoding="utf-8").read()
    for n in nombres:
        if re.search(r"^[a-z_0-9 \*]+?\b" + n + r"\([^;]*\)\s*\{", s, re.M):
            print("  FALLO: %s define %s otra vez (ya esta en tests/stubs_fb_nada.c)" % (t, n)); fallos += 1
# SOMA_937_GITHUB_VERDE: los minimos tambien se dicen (en el 926 salia "0 fallos" y la prueba fallaba sin decir por que)
if len(nombres) < 8:
    print("  FALLO: solo %d funciones en stubs_fb_nada.c (minimo 8): la busqueda de nombres no las encuentra" % len(nombres)); fallos += 1
if len(pruebas) < 28:
    print("  FALLO: solo %d lineas del Makefile enlazan tests/stubs_fb_nada.c con su prueba (minimo 28): la busqueda no las encuentra"
          % len(pruebas)); fallos += 1
print("test_stubs_fb_916: %d funciones en stubs_fb_nada.c, %d pruebas lo enlazan, %d fallos" % (len(nombres), len(pruebas), fallos))
sys.exit(1 if fallos else 0)
