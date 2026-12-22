#!/usr/bin/env python3
"""SOMA_960_FETCH: pasa los src/apps/web_js_*.js (JavaScript de verdad, que se edita) a su .h (una cadena de C que se compila).
  python3 tools/js_a_h.py            rehace los que han cambiado
  python3 tools/js_a_h.py --mira     sale con 1 si alguno no esta al dia (lo usa tests/test_motor_web_959.py)"""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
mal = 0
for f in sorted((R / "src/apps").glob("web_js_*.js")):
    n = f.stem.replace("web_js_", "WEB_").upper(); o = []
    for l in f.read_text(encoding="utf-8").split("\n"):
        t = l.strip()
        if not t or t.startswith("//"): o.append('"\\n"') if o else None; continue
        o.append('"' + l.replace("\\", "\\\\").replace('"', '\\"').replace("??", "?\\?") + '\\n"')
    while o and o[-1] == '"\\n"': o.pop()
    t = "/* generado desde src/apps/%s por tools/js_a_h.py: no se edita */\nstatic const char %s[] =\n%s;\n" % (f.name, n, "\n".join(o))
    h = f.with_suffix(".h")
    if h.exists() and h.read_text(encoding="utf-8") == t: continue
    if "--mira" in sys.argv: print("no esta al dia:", h.name); mal = 1
    else: h.write_text(t, encoding="utf-8"); print("hecho", h.name)
sys.exit(mal)
