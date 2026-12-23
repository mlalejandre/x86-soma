#!/usr/bin/env python3
"""SOMA_1028_AMBITOS: cuanto cuesta cargar una web, medido igual todas las veces. Se graba una vez lo que contesta la red y despues se
carga de la grabacion, sin red y sin esperas, hasta que la pagina da su aviso de "cargada" (load): lo que se mide es solo el trabajo del
motor (analizar, ejecutar el JavaScript, colocar), que es lo que cambia un parche.

  sh tools/banco_web/motor.sh
  python3 tools/banco_web/velocidad.py graba [webs]       una carpeta por web en /tmp/velocidad (SOMA_VELOCIDAD=otra)
  python3 tools/banco_web/velocidad.py mide [n] [webs]    n cargas de cada una (3): la mejor y la mediana, en ms de procesador
  python3 tools/banco_web/velocidad.py mide 3 > antes.txt ; (parche) ; python3 tools/banco_web/velocidad.py mide 3 > despues.txt
  python3 tools/banco_web/velocidad.py compara antes.txt despues.txt
  python3 tools/banco_web/velocidad.py lejos 40 [n] [webs]   SOMA_1030: como si los servidores estuvieran a 40 ms: lo que tarda por el reloj hasta
                                                          DOMContentLoaded y hasta load, sin adelantar lo que pide el HTML y adelantandolo

Las grabaciones llevan paginas de otros: no se guardan en el repositorio. Lo que una web pide con una direccion distinta en cada carga (un
numero al azar, la hora) no esta en la grabacion y falla como un corte de red: BANCO_RED=1 dice cuales."""
import os, re, statistics, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent; M = str(R / "build/banco/motor"); D = Path(os.environ.get("SOMA_VELOCIDAD", "/tmp/velocidad"))
WEBS = ["https://www.bbc.com/", "https://www.elmundo.es/", "https://www.marca.com/", "https://www.rtve.es/", "https://www.booking.com/",
        "https://www.aemet.es/es/portada", "https://github.com/", "https://es.wikipedia.org/wiki/Lince_ib%C3%A9rico", "https://www.elcorteingles.es/",
        "https://www.youtube.com/"]
CARGADA = "performance.timing.loadEventEnd>0"

def carpeta(u): return D / re.sub(r"[^a-z0-9.]+", "_", u.split("://", 1)[1].lower()).strip("_")

def corre(u, entorno, args, plazo=150):
    try: p = subprocess.run([M, u] + args + ["-q"], capture_output=True, timeout=plazo, env=dict(os.environ, **entorno)); return (p.stdout + p.stderr).decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e: return ((e.stdout or b"") + (e.stderr or b"")).decode("utf-8", "replace") + "\nPLAZO"

def graba(webs):
    for u in webs:
        c = carpeta(u); c.mkdir(parents=True, exist_ok=True)
        for f in c.iterdir(): f.unlink()
        s = corre(u, {"BANCO_GRABA": str(c)}, ["-t", "9000"]); m = re.search(r"^carga (\d+) ms", s, re.M)
        print("%-58s %4d respuestas, %6d KB%s" % (u[:58], len(list(c.iterdir())), sum(f.stat().st_size for f in c.iterdir()) >> 10, "" if m else "   NO HA CARGADO"), flush=True)

def mide(n, webs):
    print("%-50s %8s %8s %6s %9s" % ("web (ms de procesador hasta load)", "mejor", "mediana", "recog.", "vivo KB")); tot = 0
    for u in webs:
        c = carpeta(u)
        if not c.is_dir(): print("%-50s sin grabar" % u[:50]); continue
        v = []; g = k = 0
        for _ in range(n):
            s = corre(u, {"BANCO_REPITE": str(c), "BANCO_MIDE": "1"}, ["-f", CARGADA]); m = re.search(r"^medida: (\d+) ms de procesador, (\d+) recogidas de memoria, (\d+) KB", s, re.M)
            if m and "PLAZO" not in s: v.append(int(m.group(1))); g = int(m.group(2)); k = int(m.group(3))
        if not v: print("%-50s no ha terminado" % u[:50]); continue
        tot += min(v); print("%-50s %8d %8d %6d %9d" % (u.split("://", 1)[1][:50], min(v), int(statistics.median(v)), g, k), flush=True)
    print("%-50s %8d" % ("TOTAL (suma de las mejores)", tot))

def lejos(rtt, n, webs):
    print("%-26s %27s   %27s" % ("web (ms de reloj)", "DOMContentLoaded", "load"))
    for u in webs:
        R = {"0": [], "1": []}
        for _ in range(n):
            for k in "01":                                     # alternando: lo que haga la maquina a la vez les toca a los dos
                s = corre(u, {"BANCO_RTT": str(rtt), "BANCO_REPITE": str(carpeta(u)), "BANCO_BOMBEO": k, "BANCO_PRECARGA": k},
                          ["-f", CARGADA, "-e", "var t=performance.timing;'@'+(t.domContentLoadedEventEnd-t.navigationStart)+' '+(t.loadEventEnd-t.navigationStart)"]); m = re.search(r"@(\d+) (\d+)", s)
                if m: R[k].append((int(m.group(1)), int(m.group(2))))
        if not R["0"] or not R["1"]: print("%-26s no ha terminado" % u.split("://", 1)[1][:26]); continue
        d = [[int(statistics.median(x[i] for x in R[k])) for k in "01"] for i in (0, 1)]
        print("%-26s" % u.split("://", 1)[1][:26] + "   ".join(" %7d -> %7d (%+4.0f %%)" % (a, b, 100.0 * (b - a) / max(1, a)) for a, b in d), flush=True)

def compara(a, b):
    def lee(f): return {l[:50].strip(): int(l[50:].split()[0]) for l in open(f) if l[50:].split() and l[50:].split()[0].isdigit()}
    x, y = lee(a), lee(b)
    for k in x:
        if k in y: print("%-50s %8d -> %8d   %+6.1f %%" % (k, x[k], y[k], 100.0 * (y[k] - x[k]) / max(1, x[k])))

if __name__ == "__main__":
    a = sys.argv[1:]
    if not a or a[0] not in ("graba", "mide", "compara", "lejos") or not os.path.exists(M): print(__doc__); sys.exit(2)
    if a[0] == "graba": graba(a[1:] or WEBS)
    elif a[0] == "compara": compara(a[1], a[2])
    elif a[0] == "lejos": r = a[1:]; ms = int(r.pop(0)) if r and r[0].isdigit() else 40; n = int(r.pop(0)) if r and r[0].isdigit() else 3; lejos(ms, n, r or WEBS)
    else:
        hay = len(a) > 1 and a[1].isdigit(); mide(int(a[1]) if hay else 3, a[2 if hay else 1:] or WEBS)
