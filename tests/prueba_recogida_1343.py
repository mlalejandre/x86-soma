#!/usr/bin/env python3
"""SOMA_1343_A_LA_VEZ: en QEMU, el navegador de verdad recogiendo la memoria de JavaScript sin parar la pagina (tests/web/1343/vivo.html): las paginas escritas las dice el procesador (vmm_as_sucias).
Al acabar tiene que estar todo en su sitio, y haber habido recogidas a la vez. Con el navegador compilado para comprobarse, cada recogida se repite parada y se cuenta lo que falte (tiene que ser nada):
    rm -f build/x86_64/user/websvc/web_js_*.o; make ARCH=x86_64 EXTRA_CFLAGS=-DSOMA_GC_PRUEBA=1 && python3 tests/prueba_recogida_1343.py prueba
    make ARCH=x86_64 && python3 tests/prueba_recogida_1343.py [cosas [nucleos]]"""
import os, re, sys, time
import nav_qemu as q
A = [a for a in sys.argv[1:] if a != "prueba"]; PR = "prueba" in sys.argv; N = A[0] if A else "12000" if PR else "150000"; NU = A[1] if len(A) > 1 else "4"
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "web", "1343")
def pag(r, b):
    r = r.split("?")[0]
    if r == "/vivo.html": return ("text/html", open(D + "/vivo.html").read().replace("parseInt(location.hash.slice(1)) || 60000", N).replace("VUELTAS = 400", "VUELTAS = 2000") + q.MANDO)
    if r == "/marco.html": return ("text/html", open(D + "/marco.html").read())
n = q.Nav(pag, mem="3G", ordenes=["@9000", "navegador fluidez", "navegador BASE/vivo.html"] + ["@20000", "navegador fluidez"] * 40, extra=["-smp", NU]); mal = 0
def falla(*a):
    global mal; mal += 1; print("  FALLO", *a, flush=True)
try:
    if not n.espera("vivo.html", "lista", s=200): print("no arranca"); n.foto("/tmp/recogida.ppm"); sys.exit(1)
    t0 = time.time(); r = None
    while time.time() - t0 < 400 and not r: r = n.js("vivo.html", "window.R && window.M ? R + ' ' + M + '; ' + document.getElementById('o').textContent : ''", 60); time.sleep(3)
    print("  la pagina:", r)
    if not r or not r.startswith("bien bien"): falla("la pagina", r)
    time.sleep(45)
finally:
    t = n.consola(); n.fin(); open("/tmp/recogida.txt", "w").write(t)
m = re.findall(r"recoger memoria: (\d+) veces, (\d+) ms en total, la peor (\d+) ms.*?sin parar la p[^:]*: (\d+)(?:; FALTA (\d+))?", t)
vez = sum(int(x[3]) for x in m); falta = sum(int(x[4] or 0) for x in m); print("  paradas %d, %d ms en total, la peor %d ms; recogidas a la vez %d, falta %d" % (sum(int(x[0]) for x in m), sum(int(x[1]) for x in m), max([int(x[2]) for x in m] or [0]), vez, falta))
if not vez: falla("ninguna recogida a la vez")
if falta: falla("se habrian soltado", falta, "bloques en uso")
c = [x for x in re.findall(r"\[WEB-R3\] el proceso del navegador ha terminado \(codigo (-?\d+)\)", t) if x != "-4000"]
if c or "PANIC" in t: falla("se ha caido", c, "PANIC" in t)
print("recogida 1343:", "bien" if not mal else "%d fallos" % mal); sys.exit(1 if mal else 0)
