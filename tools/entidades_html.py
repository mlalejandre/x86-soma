#!/usr/bin/env python3
"""SOMA_993: saca src/apps/web_entidades.inc (los nombres de caracter de HTML: &hellip; &rarr; ...) de la tabla que trae Python (html.entities)."""
import html.entities as h, pathlib
T = h.html5; con = sorted(k[:-1] for k in T if k.endswith(";")); sin = sorted(k for k in T if not k.endswith(";"))
def c(s): return "".join(ch if 32 <= ord(ch) < 127 and ch not in '"\\?' else "".join("\\%03o" % b for b in ch.encode()) for ch in s)
def lineas(L, n=200):
    o, a = [], ""
    for x in L:
        a += x
        if len(a) > n: o.append('    "%s"' % a); a = ""
    if a: o.append('    "%s"' % a)
    return "\n".join(o)
r = "/* Hecho por tools/entidades_html.py: no lo edites. nombre=caracteres;... Los viejos valen tambien sin punto y coma */\n"
r += "static const char ENT_TODAS[] =\n" + lineas("%s=%s\\001" % (k, c(T[k + ";"])) for k in con) + ";\n"
r += "static const char ENT_VIEJAS[] =\n" + lineas(k + " " for k in sorted(sin, key=lambda k: (-len(k), k))) + ";\n"
pathlib.Path(__file__).resolve().parent.parent.joinpath("src/apps/web_entidades.inc").write_text(r)
