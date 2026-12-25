#!/usr/bin/env python3
"""SOMA_1007: lo que dejo BANCO_PERFIL=archivo: el tiempo por funcion (y, con un nombre detras, por linea de esa funcion).
  BANCO_PERFIL=/tmp/p ./build/banco/motor https://... -t 9000 -q ; python3 tools/banco_web/perfil.py /tmp/p [funcion]"""
import bisect, collections, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent; M = __import__("os").environ.get("SOMA_MOTOR", str(R / "build/banco/motor"))
a = [int(x, 16) for x in open(sys.argv[1])]; S = []
for l in subprocess.run(["nm", "-n", M], capture_output=True, text=True).stdout.split("\n"):
    p = l.split()
    if len(p) == 3 and p[1] in "tTwW": S.append((int(p[0], 16), p[2]))
    if len(p) == 3 and p[2] == "__executable_start": base = int(p[0], 16)
d = [x[0] - base for x in S]
def de(x): i = bisect.bisect(d, x) - 1; return S[i][1] if x and i >= 0 else "(sistema)"
if len(sys.argv) > 2:
    q = [x for x in a if de(x).split(".")[0] == sys.argv[2]]; c = collections.Counter(q); k = list(c)
    o = subprocess.run(["addr2line", "-e", M] + [hex(x + base) for x in k], capture_output=True, text=True).stdout.split("\n"); L = collections.Counter()
    for x, l in zip(k, o): L[l.split(" ")[0].replace(str(R) + "/", "")] += c[x]
    for l, n in L.most_common(30): print("%5.1f %%  %s" % (100 * n / len(a), l))
else:
    print("%d ms de CPU" % len(a))
    for f, n in collections.Counter(de(x).split(".")[0] for x in a).most_common(45): print("%5.1f %%  %s" % (100 * n / len(a), f))
