#!/usr/bin/env python3
"""SOMA_1346_CIERRE: dos motores del banco con las mismas webs grabadas (velocidad.py graba): procesador, memoria, pausas al recoger y tarea mas larga. Para saber que ha cambiado un parche.
    cp build/banco/motor /tmp/antes ; (parche) ; sh tools/banco_web/motor.sh
    python3 tools/banco_web/dos_motores.py /tmp/antes build/banco/motor [ms por web (5000)] [una de cada n (1)]
Las webs, de webs_97.txt; las que no esten grabadas (SOMA_VELOCIDAD=carpeta) se saltan. Con la maquina libre: lo que corra a la vez se nota. Una carga de cada: menos de un 3 % es ruido."""
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import velocidad
if len(sys.argv) < 3: raise SystemExit(__doc__)
M = [os.path.abspath(x) for x in sys.argv[1:3]]; MS = sys.argv[3] if len(sys.argv) > 3 else "5000"; CADA = int(sys.argv[4]) if len(sys.argv) > 4 else 1; T = {}
L = [(u, str(velocidad.carpeta(u))) for u in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "webs_97.txt")).read().split()]; L = [x for x in L if os.path.isdir(x[1])][::CADA]
if not L: raise SystemExit("no hay ninguna web grabada en %s: python3 tools/banco_web/velocidad.py graba ..." % velocidad.D)
for u, d in L:
    for k, m in enumerate(M):
        p = subprocess.Popen([m, u, "-w", "1280", "-h", "900", "-t", MS, "-q"], env=dict(os.environ, BANCO_MIDE="1", BANCO_REPITE=d), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        s = p.stdout.read().decode("utf-8", "replace"); _, st, ru = os.wait4(p.pid, 0); p.returncode = st
        g = re.search(r"recoger memoria: (\d+) veces, (\d+) ms en total, la peor (\d+) ms; de 16 ms o m\S+: (\d+)", s); t = re.search(r"larga (\d+) ms", s); v = re.search(r"(\d+) KB vivos de JavaScript", s); q = re.search(r"medida: (\d+) ms", s)
        if not (g and v and q): print("FALLA", ("antes", "ahora")[k], u, "salida", st, flush=True); continue
        T[u, k] = [int(q[1]), ru.ru_maxrss // 1024, int(v[1]) // 1024] + [int(x) for x in g.groups()] + [int(t[1]) if t else 0]
b = [u for u, _ in L if (u, 0) in T and (u, 1) in T]
for k in (0, 1):
    X = [T[u, k] for u in b]; print("%s: %d webs; procesador %d ms; memoria maxima %d MB; JavaScript vivo %d MB; pausas %d (%d ms), la peor %d ms, de 16 o mas %d" % (("antes", "ahora")[k], len(b), *(sum(x[i] for x in X) for i in (0, 1, 2, 3, 4)), max([x[5] for x in X] or [0]), sum(x[6] for x in X)))
print("las que mas cambian: procesador ms, memoria MB, JavaScript MB, pausas, ms, la peor, de 16 o mas, tarea mas larga")
for u in sorted(b, key=lambda u: -abs(T[u, 1][0] - T[u, 0][0]) / max(T[u, 0][0], 1))[:10]: print("  %-46s %s -> %s" % (u[8:54], T[u, 0], T[u, 1]))
