#!/usr/bin/env python3
"""SOMA_1337_ANCLA: en QEMU, la pinza muy abajo en una pagina larga cuyas medidas no crecen exactas (letra de 15 px, renglones de 1,37): lo que hay bajo los dedos
tiene que seguir bajo los dedos. Con la cuenta de antes (multiplicar el desplazamiento) se iba decenas o cientos de puntos.
    make ARCH=x86_64 && ISO=build/soma.iso python3 tests/prueba_ancla_1337.py"""
import os, re, sys, time
import nav_qemu as q

CX, CY = 1200, 600                                  # donde se ponen los dedos (pantalla)
PAG = """<!doctype html><title>ancla</title><style>body{margin:0;background:#fff;font:15px/1.37 serif;color:#333}p{margin:11px 23px}#m{width:20px;height:20px;background:#f00}</style><body>""" + "".join("<p>parrafo %d: texto de relleno que se parte en varios renglones segun lo ancha que quede la letra, que al ampliar no crece exacta; %s</p>" % (i, "y mas palabras para que haya donde partir, " * (1 + i % 4)) for i in range(120)) + "<div id=m></div>" + "".join("<p>parrafo %d de despues, con su texto de relleno para que la pagina siga un buen trecho por debajo de la marca</p>" % i for i in range(120)) + q.MANDO
ordenes = ["@9000", "navegador BASE/p",
           "@100000", "tactil pinza %d %d 100 290 30" % (CX, CY),
           "@40000", "tactil pinza %d %d 300 214 30" % (CX, CY),
           "@40000", "tactil pinza %d %d 100 200 30 -60 30" % (CX, CY),
           "@40000", "tactil pinza %d %d 300 60 30" % (CX - 60, CY + 30)]
n = q.Nav(lambda r, b: ("text/html", PAG) if r.startswith("/p") else None, ordenes=ordenes)
mal = 0
def falla(*a):
    global mal; mal += 1; print("  FALLO", *a, flush=True)
def consola(patron, veces, s=200):
    return n.hasta(lambda: len(re.findall(patron, n.consola())) >= veces, s)
def marca(nombre):
    """el recuadro de los puntos rojos de la pantalla: (x0, y0, x1, y1) o None"""
    f = "/tmp/pinza_%s.ppm" % nombre; n.foto(f); time.sleep(0.5)
    d = open(f, "rb").read(); p = d.split(b"\n", 3); w, h = map(int, p[1].split()); px = p[3]
    x0 = y0 = 1 << 30; x1 = y1 = -1
    for y in range(0, h):
        fila = px[y * w * 3:(y + 1) * w * 3]
        if b"\xff\x00\x00" not in fila: continue
        for x in range(w):
            if fila[x * 3] > 200 and fila[x * 3 + 1] < 70 and fila[x * 3 + 2] < 70:
                x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y)
    return (x0, y0, x1 + 1, y1 + 1) if x1 >= 0 else None
def estado(): return n.js("p", "var v=visualViewport,z=v.scale,D=document.documentElement,r=document.getElementById('m').getBoundingClientRect();[Math.round(D.scrollWidth*z),Math.round(v.pageLeft*z),Math.round(v.pageTop*z),Math.round((r.top+scrollY)*z),Math.round(D.scrollHeight*z)]", 30)
def gesto(pc0, sep0, sep1, pasos=30, dx=0):
    for k in range(pasos + 1):
        sp = sep0 + int((sep1 - sep0) * k / pasos); c = int(dx * k / pasos); ds = abs(sp - sep0)
        if (ds >= 16 and ds > abs(c)) or (ds >= 32 and ds * 2 > abs(c)):
            t = ((pc0 * 65536 // 100) * (sep1 * 65536 // sp)) >> 16; pc = (t * 100 + 32768) >> 16; return max(100, min(500, pc)), k
    return pc0, 0
def dicho(): return int(re.findall(r"el navegador queda al (\d+) %", n.consola())[-1])
def mira(nombre, pc, cx, cy, tol=9):
    time.sleep(9); d = dicho(); e = estado(); m = marca(nombre); c = ((m[0] + m[2]) / 2, (m[1] + m[3]) / 2) if m else None
    cuenta = (e0[3] + 10) * d / 100 - (cy - (CY - vy)) if isinstance(e, list) else 0      # donde habria quedado multiplicando
    print("  %s: al %d %% (esperado %d), pagina %s, marca %s (esperada en %d, %d); multiplicando, el desplazamiento seria %d: %+d" % (nombre, d, pc, e, m, cx, cy, cuenta, (e[2] - cuenta) if isinstance(e, list) else 0), flush=True)
    if abs(d - pc) > 2: falla(nombre, "el navegador queda al", d, "y se esperaba", pc)
    if not c: falla(nombre, "no se ve la marca"); return d
    if abs(c[0] - cx) > tol or abs(c[1] - cy) > tol: falla(nombre, "la marca esta en", m, "y se esperaba centrada en", (cx, cy))
    if abs(m[2] - m[0] - 20 * d / 100) > 3: falla(nombre, "la marca mide", m[2] - m[0], "y se esperaba", 20 * d / 100)
    return d
try:
    if not n.espera("p", "lista", s=150): print("no arranca"); sys.exit(1)
    time.sleep(2); n.ir(CX, CY); i = len(n.ev); n.ir(CX + 3, CY + 2); n.ir(CX, CY)
    if not n.espera("p", "mousemove", desde=i, s=20): print("la pagina no ve el raton"); sys.exit(1)
    time.sleep(1); e = [x for x in n.ev if x["n"] == "p" and x["t"] == "mousemove"][-1]; vx, vy = e["x"], e["y"]
    n.js("p", "var m=document.getElementById('m');m.style.marginLeft=(%d-10)+'px';scrollTo(0,Math.round(m.getBoundingClientRect().top+scrollY)+10-%d);0" % (vx, vy)); time.sleep(3)
    n.ir(CX + 400, CY + 250)
    e0 = estado(); W = e0[0]; m0 = marca("antes"); print("  antes: pagina %s, marca %s" % (e0, m0), flush=True)
    if not m0 or abs((m0[0] + m0[2]) / 2 - CX) > 2 or abs((m0[1] + m0[3]) / 2 - CY) > 2: falla("la marca no esta bajo los dedos antes de empezar:", m0)
    if e0[2] < 3000: falla("la marca tendria que estar muy abajo:", e0)
    if not consola("pinza hecha", 1): falla("no se hace la pinza 1")
    pc, _ = gesto(100, 100, 290); d = mira("ampliar", pc, CX, CY)
    if not consola("pinza hecha", 2): falla("no se hace la pinza 2")
    pc, _ = gesto(d, 300, 214); d = mira("reducir", pc, CX, CY)
    if not consola("pinza hecha", 3): falla("no se hace la pinza 3")
    pc, k = gesto(d, 100, 200, dx=-60); f = pc / d; d = mira("llevada", pc, CX - 60 + int(60 * k / 30 * f), CY + 30 - int(30 * k / 30 * f), tol=12)
    time.sleep(4); m = marca("antes4"); c4 = ((m[0] + m[2]) / 2, (m[1] + m[3]) / 2) if m else (0, 0)
    if not consola("pinza hecha", 4): falla("no se hace la pinza 4")
    time.sleep(9); e = estado(); m = marca("vuelta"); print("  vuelta: al %d %%, pagina %s, marca %s" % (dicho(), e, m), flush=True)
    if dicho() != 100 or not isinstance(e, list) or e[0] != W or e[4] != e0[4]: falla("vuelta: no queda como al principio:", dicho(), e)
    if not m or abs((m[1] + m[3]) / 2 - (CY + 30 + (c4[1] - (CY + 30)) / d * 100)) > 14: falla("vuelta: la marca esta en", m)
finally:
    t = n.consola(); n.fin()
for l in [x for x in t.split("\n") if "[WEB-R3]" in x or "PANIC" in x or "pinza hecha" in x][:14]: print("   ", l.strip()[:160])
if "PANIC" in t or re.search(r"ha terminado \(codigo -?\d+\)", t): mal += 1; print("  FALLO: el nucleo o el proceso del navegador se han caido")
print("ancla: %s" % ("bien" if not mal else "%d fallos" % mal)); sys.exit(1 if mal else 0)
