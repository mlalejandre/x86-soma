#!/usr/bin/env python3
"""SOMA_1310_MEDIDORES: cuanto tarda cada cosa del JavaScript en SOMA y, si se pide, en Chrome sin compilador (--jitless, que es con quien se compara) y en Chrome entero.
Las pruebas son las de ritmo.html, ritmo2.html y ritmo_dom.html. Los numeros son ms: menos es mejor. Con la maquina libre.

  python3 tools/banco_web/ritmos.py [filtro] [--chrome] [--veces 3] [--guarda antes.json] [--compara antes.json]

SOMA_MOTOR=/otro/motor lo pasa con otro ejecutable; BANCO_JS=arbol, sin las instrucciones."""
import argparse, json, math, os, subprocess, sys
from pathlib import Path
A = Path(__file__).resolve().parent; M = os.environ.get("SOMA_MOTOR", str(A.parent.parent / "build/banco/motor"))
PAG = [("ritmo.html", "")] + [("ritmo2.html", "")] + [("ritmo_dom.html", "?%d" % i) for i in range(6)]
def pares(t):
    d = {}
    for l in t.split("\n"):
        k, _, v = l.rpartition(" ")
        try: d.setdefault(k.strip(), float(v))
        except ValueError: pass
    return d
def soma(f, q):
    o = subprocess.run([M, "file://%s%s" % (A / f, q), "-t", "100", "-q", "-e", "window.R.map(function(x){return 'R:'+x}).join(String.fromCharCode(10))"], capture_output=True, text=True, errors="replace").stdout
    return pares("\n".join(l[2:] for l in o.split("\n") if l.startswith("R:")))
def chrome(f, q, fl):
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox"] + fl); g = b.new_page(viewport={"width": 1000, "height": 700}); g.goto("file://%s%s" % (A / f, q)); g.wait_for_timeout(300)
        r = g.evaluate("window.R"); b.close(); return pares("\n".join(r))
def main():
    a = argparse.ArgumentParser(); a.add_argument("filtro", nargs="?", default=""); a.add_argument("--chrome", action="store_true"); a.add_argument("--veces", type=int, default=3); a.add_argument("--guarda"); a.add_argument("--compara"); a = a.parse_args()
    res = {}
    for q, fn in [("soma", soma)] + ([("sinjit", lambda f, q: chrome(f, q, ["--js-flags=--jitless"])), ("chrome", lambda f, q: chrome(f, q, []))] if a.chrome else []):
        D = res[q] = {}
        for _ in range(a.veces):
            for f, x in PAG:
                for k, v in fn(f, x).items():
                    if f == "ritmo2.html" and (k.startswith("DOM") or k.startswith("JSON") or k.startswith("new Function") or k.startswith("regex")): continue
                    D[k] = min(v, D.get(k, 1e9))      # la mejor de las veces: lo demas es ruido
    if a.guarda: json.dump(res, open(a.guarda, "w"), ensure_ascii=False, indent=1)
    antes = json.load(open(a.compara)) if a.compara else {}; res = {**{k: v for k, v in antes.items() if k != "soma"}, **res}; viejo = antes.get("soma", {})
    print("%-52s %8s" % ("ms por vuelta", "SOMA") + (" %8s %6s" % ("antes", "veces") if viejo else "") + (" %8s %6s %8s %6s" % ("sin JIT", "veces", "Chrome", "veces") if "sinjit" in res else "")); G = {"a": [], "s": [], "c": []}
    for k, v in res["soma"].items():
        if a.filtro and a.filtro not in k: continue
        l = "%-52s %8.3f" % (k[:52], v); v = max(v, 1e-4)
        if viejo: l += " %8.3f %6.2f" % (viejo.get(k, 0), viejo.get(k, 0) / v); G["a"] += [viejo[k] / v] if viejo.get(k) else []
        if "sinjit" in res:
            s, c = max(res["sinjit"].get(k, 0), 1e-4), max(res["chrome"].get(k, 0), 1e-4); l += " %8.3f %6.2f %8.3f %6.1f" % (s, v / s, c, v / c); G["s"].append(v / s); G["c"].append(v / c)
        print(l)
    m = lambda x: math.exp(sum(math.log(max(y, 1e-6)) for y in x) / len(x)) if x else 0
    if G["a"]: print("media geometrica: %.2f veces mas rapido que antes" % m(G["a"]))
    if G["s"]: print("media geometrica: %.2f veces lo que tarda Chrome sin compilador, %.1f lo que tarda Chrome" % (m(G["s"]), m(G["c"])))
if __name__ == "__main__": main()
