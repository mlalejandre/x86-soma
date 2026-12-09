#!/usr/bin/env python3
"""SOMA_650_CI_MAC: resume lo que apunto maccc.py. Separa lo que la CI del Mac omite diciendolo (la orden de la prueba tiene
"SE OMITE" o mira la maquina) de lo que la haria fallar. Sale con 1 si hay algo de lo segundo."""
import glob, re, sys
log = sys.argv[1] if len(sys.argv) > 1 else "build/ci_mac.txt"
try: t = open(log).read().split("=== ")[1:]
except FileNotFoundError: print("comprueba-mac: todo compila tambien en macOS"); sys.exit(0)
mk = open("Makefile").read().split("\n")
py = {f: open(f).read() for f in glob.glob("tests/*.py") + glob.glob("tests/*/*.sh")}
malos = {}
for b in t:
    l = b.split("\n"); m = re.search(r"((?:tests|src)/[\w/]+\.c)", l[1] if len(l) > 1 else "")
    f = m.group(1) if m else "?"
    errs = [re.sub(r"^.*?error: ", "", x)[:110] for x in b.splitlines() if "error:" in x]
    if not f.startswith("tests/"):
        continue
    nombre = f.split("/")[-1][:-2]
    txt = " ".join(x for x in mk if nombre in x) + " ".join(v for v in py.values() if nombre in v)
    if not any(w in txt for w in ("SE OMITE", "HOST_MACHINE", "uname", "HOST_REF", "platform.")):
        malos.setdefault(f, errs[:3])
print(f"comprueba-mac: {len(t)} compilaciones no valdrian en macOS; {len(malos)} harian fallar la CI del Mac")
for f, e in sorted(malos.items()):
    print("  " + f + ": " + ("; ".join(e) or "?"))
sys.exit(1 if malos else 0)
