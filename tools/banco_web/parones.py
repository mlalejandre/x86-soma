#!/usr/bin/env python3
"""SOMA_1302: los parones de una web mientras se carga y de que son: cada turno del navegador de mas de 50 ms, con lo que hay dentro (un script, los estilos, analizar...).
  python3 tools/banco_web/parones.py https://www.ejemplo.es/ [cuantos] [--hondo=N]        con la web grabada (velocidad.py graba) o en directo"""
import bisect, collections, os, re, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent; sys.path.insert(0, str(R / "tools/banco_web")); import velocidad
os.chdir(R); subprocess.run(["sh", "tools/banco_web/motor.sh"], env=dict(os.environ, PILAS="1", ENTEROS="1"), check=True); M = R / "build/banco_pila/motor"
A = [a for a in sys.argv[1:] if not a.startswith("--")]; u = A[0]; cuantos = int(A[1]) if len(A) > 1 else 6; hondo = next((int(a[8:]) for a in sys.argv if a.startswith("--hondo=")), 5)
c = velocidad.carpeta(u); f = tempfile.mktemp(); e = dict(os.environ, BANCO_PAUSAS="50", BANCO_VENTANA="1", BANCO_PILAS=f)
if Path(c).is_dir(): e["BANCO_REPITE"] = str(c)
r = subprocess.run([str(M), u, "-w", "1900", "-h", "940", "-t", "8000", "-q"], env=e, capture_output=True); s = (r.stdout + r.stderr).decode("utf-8", "replace")
P = [(int(a), int(b)) for a, b in re.findall(r"PAUSA\s+(\d+) \+\s+(\d+)", s)]; S = []; base = 0
for l in subprocess.run(["nm", "-n", str(M)], capture_output=True, text=True).stdout.split("\n"):
    p = l.split()
    if len(p) == 3 and p[1] in "tTwW": S.append((int(p[0], 16), p[2].split(".")[0]))
    if len(p) == 3 and p[2] == "__executable_start": base = int(p[0], 16)
D = [x[0] - base for x in S]; de = lambda x: S[bisect.bisect(D, x) - 1][1] if 0 < x < 1 << 30 else ""
Q = []
for l in open(f, errors="replace"):
    a, _, w = l.rstrip("\n").partition("\t"); n = a.split(); Q.append((int(n[0]), [de(int(x, 16)) for x in n[2:]], w, int(n[1], 16)))
print("%s: %d parones, %d ms en total, el peor %d ms" % (u, len(P), sum(b for a, b in P), max([b for a, b in P] or [0])))
SALTA = {"hilo", "real", "corre", "wp_tick", "wp_tick0", "", "start_thread", "carga", "ventana"}
for t, d in sorted(P, key=lambda x: -x[1])[:cuantos]:
    q = [x for x in Q if t <= x[0] <= t + d]; print("\n%d ms, en el %d (%d muestras)" % (d, t, len(q))); T = collections.Counter()
    for _, fs, w, _ in q:
        k = [y for y in fs if y not in SALTA][:hondo]
        for i in range(1, len(k) + 1): T[tuple(k[:i])] += 1
    def saca(pre):
        for k, n in sorted(((k, n) for k, n in T.items() if len(k) == len(pre) + 1 and k[:len(pre)] == pre), key=lambda x: -x[1]):
            if n >= max(2, len(q) * .06): print("%5.0f %%  %s%s" % (100 * n / max(1, len(q)), "  " * len(pre), k[-1])); saca(k)
    saca(())
    J = collections.Counter(x[2] for x in q if x[2]); print("        en el script: " + "; ".join("%d %% %s" % (100 * n / max(1, len(q)), w) for w, n in J.most_common(4)))
    H = collections.Counter(de(x[3]) if x[3] < 1 << 30 else "(sistema)" for x in q); print("        en el motor: " + "; ".join("%d %% %s" % (100 * n / max(1, len(q)), w) for w, n in H.most_common(14)))
os.unlink(f)
