#!/usr/bin/env python3
"""SOMA_1339: muchas webs grabadas de una vez: que errores salen en mas de una. Un fallo que se repite en diez webs es del motor; uno que sale en una, casi siempre de la web.

    SOMA_VELOCIDAD=/tmp/otra python3 tools/banco_web/velocidad.py graba https://... https://...
    python3 tools/banco_web/repetidos.py /tmp/otra [--todo] [--solo texto] [--espera 6000]

Por cada web: segundos, alto de la pagina, fallos y si se ha caido o no ha acabado. Al final, los mensajes por el numero de webs en que salen, con las direcciones y los numeros
quitados para que casen. --todo: tambien los avisos y las que solo salen en una."""
import argparse, collections, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); M = os.environ.get("MOTOR") or os.path.join(R, "build", "banco", "motor")
ap = argparse.ArgumentParser(); ap.add_argument("carpeta"); ap.add_argument("lista"); ap.add_argument("--todo", action="store_true"); ap.add_argument("--solo"); ap.add_argument("--espera", type=int, default=6000); ap.add_argument("--hilos", type=int, default=2)
a = ap.parse_args(); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); os.environ["SOMA_VELOCIDAD"] = a.carpeta; import velocidad
def limpia(s):
    s = re.sub(r"https?://[^\s'\")]+", "URL", s); s = re.sub(r"\b[0-9a-f]{8,}\b", "#", s); s = re.sub(r"\d+", "N", s); return s[:150]
def una(u):
    c = velocidad.carpeta(u); t = time.time()
    if not c.is_dir() or not any(c.iterdir()): return u, None, [], 0, 0
    try: p = subprocess.run([M, u, "-w", "1280", "-h", "900", "-t", str(a.espera)], capture_output=True, timeout=180, env=dict(os.environ, BANCO_REPITE=str(c))); s = (p.stdout + p.stderr).decode("utf-8", "replace"); rc = p.returncode
    except subprocess.TimeoutExpired as e: s = ((e.stdout or b"") + (e.stderr or b"")).decode("utf-8", "replace"); rc = 999
    m = re.search(r"alto (\d+)\s*$", s); return u, rc, re.findall(r"^([12])\t(.*)$", s, re.M), time.time() - t, int(m.group(1)) if m else -1
webs = [l.split()[0] for l in open(a.lista) if l.strip() and l[0] != "#" and (not a.solo or a.solo in l)]; C = collections.defaultdict(set); E = {}; mal = 0
with ThreadPoolExecutor(a.hilos) as ex:
    for u, rc, ls, t, alto in ex.map(una, webs):
        if rc is None: print("%-60s sin grabar" % u[:60]); continue
        er = [m for n, m in ls if n == "2"]; raro = "  NO ACABA" if rc == 999 else "  SE CAE (%d)" % rc if rc else "  VACIA" if alto < 300 else ""; mal += bool(raro)
        print("%-60s %5.1f s  alto %6d  %3d errores%s" % (u[:60], t, alto, len(er), raro), flush=True)
        for n, m in ls:
            if n == "2" or a.todo: k = n + " " + limpia(m); C[k].add(u); E.setdefault(k, (u, m))
print("\n== lo que se repite")
for k, v in sorted(C.items(), key=lambda x: -len(x[1])):
    if len(v) > 1 or a.todo: print("%3d webs  %s\n            %s: %s" % (len(v), k, E[k][0][:50], E[k][1][:220]))
print("%d webs, %d raras" % (len(webs), mal))
