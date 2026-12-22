#!/usr/bin/env python3
"""SOMA_955_SOMA_VIVA: tools/soma_viva.py con un QEMU de mentira: que cada paso de `hace` manda lo que tiene que mandar (el teclado espanol
con sus tildes, el raton que llega justo donde se pide, los arrastres), sin arrancar nada."""
import os, sys, tempfile
from pathlib import Path
os.environ["SOMA_VIVA"] = tempfile.mkdtemp()
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import soma_viva as v
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
v.time.sleep = lambda s: None
class Falso:
    def __init__(self): self.ev = []
    def eventos(self, e): self.ev += e
v.QMP = Falso
(v.D / "pos.json").write_text("[0, 0]")
s = v.Sesion()
def teclas(guion):
    s.q.ev.clear(); s.hace(guion)
    return " ".join(e["data"]["key"]["data"] for e in s.q.ev if e["type"] == "key" and e["data"]["down"])
ck(teclas("escribe a1.") == "a 1 dot", "letras")
ck(teclas("escribe \u00d3\u00f1") == "apostrophe shift o semicolon", "tildes y enes")
ck(teclas("escribe a; tecla ret") == "a ret", "los pasos van separados por ;")
ck(teclas("tecla ctrl-alt-f4") == "ctrl alt f4", "combinaciones")
s.q.ev.clear(); s.hace("raton 300 120; raton 17 903 200")
mx = sum(e["data"]["value"] for e in s.q.ev if e["type"] == "rel" and e["data"]["axis"] == "x"); my = sum(e["data"]["value"] for e in s.q.ev if e["type"] == "rel" and e["data"]["axis"] == "y")
ck((mx, my) == (17, 903) and max(abs(e["data"]["value"]) for e in s.q.ev) <= 40, f"el raton llega justo y a pasos cortos: {mx},{my}")
s.q.ev.clear(); s.hace("arrastra 10 10 60 60 50"); b = [i for i, e in enumerate(s.q.ev) if e["type"] == "btn"]
ck(len(b) == 2 and s.q.ev[b[0]]["data"]["down"] and not s.q.ev[b[1]]["data"]["down"] and b[1] - b[0] > 2, "arrastrar: pulsa, mueve y suelta")
ck(v.MAL.search("KERNEL PANIC en x") and not v.MAL.search("[USER] proceso terminado"), "que cuenta como fallo")
try: s.hace("baila"); ck(False, "un paso desconocido se dice")
except SystemExit: ck(True, "")
print(f"test_soma_viva_955.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
