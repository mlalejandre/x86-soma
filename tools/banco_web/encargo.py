#!/usr/bin/env python3
"""SOMA_1094_ENCARGOS: un encargo entero al navegador autonomo del banco (motor -G) con un guion en lugar del modelo. Las cosas se nombran por
lo que dicen, no por su numero: @{Rechazar todo} es la primera cosa de la lista cuyo renglon lo contiene, @{Ver#3} la tercera.
  python3 tools/banco_web/encargo.py http://127.0.0.1:8000/vuelos.html "busca un vuelo" < guion.txt
En el guion, un renglon por accion; "?" ensena lo que ve el modelo en ese turno; "si" y "no" contestan a un permiso (sin decir nada, no).
La usa tests/test_motor_web_959.py 1094."""
import os, re, subprocess, sys
from pathlib import Path
MOTOR = Path(__file__).resolve().parents[2] / ("build/banco_san/motor" if os.environ.get("SAN") else "build/banco/motor")


def corre(web, encargo, guion, motor=MOTOR, tope=240):
    """(lo que pasa, renglon a renglon; lo que vio el modelo en cada turno)"""
    e = dict(os.environ, BANCO_AGENTE_ES="", BANCO_HOY="2026-12-24", ASAN_OPTIONS="detect_leaks=0")
    m = subprocess.Popen([str(motor), web, "-q", "-G", encargo], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, errors="replace", env=e)
    g = [x.strip() for x in guion if x.strip()]; pasa = []; turnos = []; t = None
    def di(x): m.stdin.write(x + "\n.\n"); m.stdin.flush()
    def cosa(x):
        q, k = x[1], 1
        if re.search(r"#\d+$", q): q, k = q.rsplit("#", 1)
        lista = turnos[-1].split("LO QUE SE PUEDE PULSAR")[-1].split("\nTEXTO DE")[0]
        c = [n for n, z in re.findall(r"^\[(\d+)\] (.*)$", lista, re.M) if q in z]
        if len(c) < int(k): pasa.append("NO ESTA: " + x[1]); return "999"
        return c[int(k) - 1]
    try:
        for l in m.stdout:
            if re.match(r"=== TURNO \d+ ===", l): t = []
            elif l.startswith("=== FIN TURNO"):
                turnos.append("".join(t)); t = None
                if g and g[0] == "?": g.pop(0); print(turnos[-1]) if __name__ == "__main__" else None
                if not g: break
                a = g.pop(0); ap = ""
                if "||" in a: a, ap = [z.strip() for z in a.split("||", 1)]
                di(("APUNTA: " + ap + "\n" if ap else "") + "ACCION: " + re.sub(r"@\{(.*?)\}", cosa, a))
            elif t is not None: t.append(l)
            elif l.startswith("=== "):
                pasa.append(l.strip()[4:].removesuffix(" ==="))
                if l.startswith("=== PERMISO"): r = g.pop(0) if g and g[0] in ("si", "no") else "no"; di("s" if r == "si" else "n")
    finally:
        try: m.stdin.close()
        except OSError: pass
        try: m.wait(5)
        except subprocess.TimeoutExpired: m.kill()
    return pasa, turnos


if __name__ == "__main__":
    for x in corre(sys.argv[1], sys.argv[2], sys.stdin.read().split("\n"))[0]: print(x)
