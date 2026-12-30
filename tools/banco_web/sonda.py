#!/usr/bin/env python3
"""SOMA_1310_MEDIDORES: lo que tiene Chrome y SOMA no (globales, metodos, sintaxis, propiedades de CSS, medios), con sonda.html.   python3 tools/banco_web/sonda.py"""
import collections, os, subprocess, sys
from pathlib import Path
A = Path(__file__).resolve().parent; M = os.environ.get("SOMA_MOTOR", str(A.parent.parent / "build/banco/motor")); U = "file://%s" % (A / "sonda.html")
def pares(L):
    d = {}
    for l in L:
        if l: k, v = l.split(" => ", 1) if " => " in l else l.rsplit(" ", 1) if " " in l else (l, ""); d[k] = v
    return d
def main():
    e = []
    for i in range(0, 1600, 40): e += ["-e", "o.slice(%d,%d).map(function(x){return 'S:'+x}).join(String.fromCharCode(10))" % (i, i + 40)]
    s = pares(l[2:] for l in subprocess.run([M, U, "-t", "1500", "-q"] + e, capture_output=True, text=True, errors="replace").stdout.split("\n") if l.startswith("S:"))
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p: b = p.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox"]); g = b.new_page(); g.goto(U); g.wait_for_timeout(1500); c = pares(g.evaluate("o")); b.close()
    F = collections.defaultdict(list); n = collections.Counter(); t = collections.Counter()
    for k, v in c.items():
        g, _, x = k.partition(" "); t[g] += 1
        if g in ("sintaxis", "media", "medios"):
            if s.get(k) == v: n[g] += 1
            else: F[g].append("%s  => SOMA: %s | Chrome: %s" % (x, s.get(k), v))
        elif v != "1": t[g] -= 1
        elif s.get(k) == "1": n[g] += 1
        else: F[g].append(x)
    print("SOMA / Chrome: " + ", ".join("%s %d / %d" % (k, n[k], t[k]) for k in t if t[k]))
    for g, l in F.items(): print("\n== falta o difiere: %s (%d)" % (g, len(l))); print(*l, sep="\n" if g in ("sintaxis", "media", "medios") else " ; ")
if __name__ == "__main__": main()
