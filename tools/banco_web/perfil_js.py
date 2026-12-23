#!/usr/bin/env python3
"""SOMA_1030: lo que dejo BANCO_PERFIL_JS=archivo: que funciones del JavaScript de una pagina se llevan el tiempo (perfil.py dice cuales del motor).
  BANCO_PERFIL=/tmp/p BANCO_PERFIL_JS=/tmp/pj ./build/banco/motor https://... -t 9000 -q ; python3 tools/banco_web/perfil_js.py /tmp/pj"""
import collections, sys
A = collections.Counter(); T = collections.Counter(); n = 0
for l in open(sys.argv[1], errors="replace"):
    q = [x.split(" ", 1) for x in l.rstrip("\n").split("\t")]
    if len(q) < 3: continue
    n += 1; A["(fuera de JavaScript)" if q[0][0] == "(nil)" else q[0][1][:110]] += 1; T[" <- ".join(x[1][:42] for x in q)] += 1
print(n, "muestras"); [print("%5.1f %%  %s" % (100 * v / n, k)) for k, v in A.most_common(25)]
print("quien las llama:"); [print("%5.1f %%  %s" % (100 * v / n, k)) for k, v in T.most_common(15)]
