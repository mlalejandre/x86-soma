#!/usr/bin/env python3
"""SOMA_1334_PINZA: en QEMU, el navegador de verdad y la pinza de dos dedos de la pantalla tactil, hecha con «tactil pinza» (los mismos
fotogramas que mandaria la pantalla, por el mismo camino). Se comprueba lo que ve la pagina (su ancho y su desplazamiento) y lo que
sale en la pantalla (una marca roja que tiene que quedarse bajo los dedos y crecer lo que toca).
    make ARCH=x86_64 && ISO=build/soma.iso python3 tests/prueba_pinza_1334.py"""
import os, re, sys, time
import nav_qemu as q

CX, CY = 1200, 600                                  # donde se ponen los dedos (pantalla)
PAG = """<!doctype html><title>pinza</title><style>body{margin:0;background:#fff;font:16px sans-serif}#m{position:absolute;width:20px;height:20px;background:#f00;left:0;top:0}
p{margin:0 20px;height:44px;color:#333}</style><body><div id=m></div>""" + "".join("<p>renglon %d de la pagina de la pinza, con texto para que haya algo que recolocar</p>" % i for i in range(90)) + q.MANDO
OTRA = "<!doctype html><title>otra</title><body><h1>otra</h1>" + q.MANDO
ordenes = ["@9000", "navegador BASE/p",
           "@100000", "tactil pinza %d %d 100 300 30" % (CX, CY),              # 1: al triple
           "@40000", "tactil pinza %d %d 300 100 30" % (CX, CY),               # 2: de vuelta
           "@40000", "tactil pinza %d %d 100 250 30 200 0" % (CX, CY),         # 3: ampliar y a la vez llevarsela 200 px a la derecha
           "@40000", "tactil dedo %d %d %d %d 20" % (CX, CY, CX - 300, CY),    # 4: ampliada, un dedo la recorre de lado
           "@40000", "tactil pinza %d %d 100 700 30" % (CX, CY),               # 5: mas de la cuenta: se queda en el 500 %
           "@40000", "navegador BASE/otra",                                    # 6: otra pagina: sin ampliar
           "@50000", "tactil pinza %d %d 100 200 30" % (CX, CY)]               # 7: y al doble, para quitarlo con Ctrl 0
n = q.Nav(lambda r, b: ("text/html", PAG) if r.startswith("/p") else ("text/html", OTRA) if r.startswith("/otra") else None, ordenes=ordenes)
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
def estado(nom="p"): return n.js(nom, "var v=visualViewport,z=v.scale;[Math.round(document.documentElement.scrollWidth*z),Math.round(v.pageLeft*z),Math.round(v.pageTop*z),innerWidth]", 30)      # el ancho de la pagina; la ventana que ve (no cambia)
def gesto(pc0, sep0, sep1, pasos=30, dx=0):
    """lo que tiene que salir de «tactil pinza», con las mismas cuentas que src/core/tactil.c y el navegador: (por ciento, lo que se habian movido los dedos al reconocerla)"""
    for k in range(pasos + 1):
        sp = sep0 + int((sep1 - sep0) * k / pasos); c = int(dx * k / pasos); ds = abs(sp - sep0)
        if (ds >= 16 and ds > abs(c)) or (ds >= 32 and ds * 2 > abs(c)):
            t = ((pc0 * 65536 // 100) * (sep1 * 65536 // sp)) >> 16; pc = (t * 100 + 32768) >> 16; return max(100, min(500, pc)), c
    return pc0, 0
def dicho(): return int(re.findall(r"el navegador queda al (\d+) %", n.consola())[-1])
def mira(nombre, pc, cx, cy, tol=5):
    """el navegador dice ese por ciento (2 arriba o abajo); la pagina es asi de ancha; y la marca, un cuadrado de 20 px ampliado, tiene el centro en (cx, cy) de la pantalla"""
    time.sleep(8); d = dicho(); e = estado(); m = marca(nombre); print("  %s: al %d %% (esperado %d), pagina %s, marca %s (esperada en %d, %d)" % (nombre, d, pc, e, m, cx, cy), flush=True)
    if abs(d - pc) > 2: falla(nombre, "el navegador queda al", d, "y se esperaba", pc)
    if not isinstance(e, list) or abs(e[0] - W * d / 100) > 2 or e[3] != W: falla(nombre, "el ancho de la pagina es", e, "y se esperaba", W * d / 100, "con la ventana de", W)
    if not m: falla(nombre, "no se ve la marca"); return e, (cx, cy), d
    c = ((m[0] + m[2]) / 2, (m[1] + m[3]) / 2)
    if abs(c[0] - cx) > tol or abs(c[1] - cy) > tol: falla(nombre, "la marca esta en", m, "y se esperaba centrada en", (cx, cy))
    if abs(m[2] - m[0] - 20 * d / 100) > 3 or abs(m[3] - m[1] - 20 * d / 100) > 3: falla(nombre, "la marca mide", (m[2] - m[0], m[3] - m[1]), "y se esperaba", 20 * d / 100)
    return e, c, d
try:
    if not n.espera("p", "lista", s=150): print("no arranca"); sys.exit(1)
    time.sleep(2); n.ir(CX, CY); i = len(n.ev); n.ir(CX + 3, CY + 2); n.ir(CX, CY)
    if not n.espera("p", "mousemove", desde=i, s=20): print("la pagina no ve el raton"); sys.exit(1)
    time.sleep(1); e = [x for x in n.ev if x["n"] == "p" and x["t"] == "mousemove"][-1]; vx, vy = e["x"], e["y"]      # el punto de los dedos, en la vista
    n.js("p", "scrollTo(0,400);0"); time.sleep(1)
    n.js("p", "var m=document.getElementById('m');m.style.left=(scrollX+%d-10)+'px';m.style.top=(scrollY+%d-10)+'px';0" % (vx, vy)); time.sleep(2)
    n.ir(CX + 400, CY + 250)                                                                                           # el puntero, fuera de la marca
    e0 = estado(); W = e0[0]; m0 = marca("antes"); print("  antes: pagina %s, marca %s, dedos en (%d, %d) de la vista" % (e0, m0, vx, vy), flush=True)
    if not m0 or abs((m0[0] + m0[2]) / 2 - CX) > 2 or abs((m0[1] + m0[3]) / 2 - CY) > 2: falla("la marca no esta bajo los dedos antes de empezar:", m0)
    # 1: ampliar con los dedos sobre la marca: se queda debajo
    if not consola("pinza hecha", 1): falla("no se hace la pinza 1")
    pc, _ = gesto(100, 100, 300); e1, c, d = mira("ampliar", pc, CX, CY)
    if isinstance(e1, list) and (abs(e1[1] - (vx * d // 100 - vx)) > 4 or abs(e1[2] - ((400 + vy) * d // 100 - vy)) > 4): falla("ampliar: el desplazamiento es", e1[1:3])
    # 2: juntarlos: de vuelta al 100 %, donde estaba
    if not consola("pinza hecha", 2): falla("no se hace la pinza 2")
    pc, _ = gesto(d, 300, 100); e2, c, d = mira("vuelta", pc, CX, CY)
    if isinstance(e2, list) and (e2[1] != 0 or abs(e2[2] - 400) > 3): falla("vuelta: el desplazamiento es", e2[1:3], "y se esperaba (0, 400)")
    # 3: ampliar llevandose la pagina 200 px a la derecha: lo que habia entre los dedos al reconocerla sigue entre ellos
    if not consola("pinza hecha", 3): falla("no se hace la pinza 3")
    pc, cr = gesto(d, 100, 250, dx=200); e3, c, d = mira("llevada", pc, CX + 200 - cr * pc // 100, CY, tol=8)
    # 4: ampliada, un dedo la recorre de lado
    if not consola("dedo hecho", 1): falla("no se arrastra el dedo")
    e4, c4, d = mira("de_lado", d, c[0] - 300, CY, tol=8)
    if isinstance(e4, list) and isinstance(e3, list) and abs(e4[1] - e3[1] - 300) > 8: falla("de_lado: la pagina se ha movido", e4[1] - e3[1], "y el dedo 300")
    # 5: mas de la cuenta: el tope es el 500 %
    if not consola("pinza hecha", 4): falla("no se hace la pinza 4")
    time.sleep(8); e5 = estado(); print("  tope: al %d %%, pagina %s" % (dicho(), e5), flush=True)
    if dicho() != 500 or not isinstance(e5, list) or abs(e5[0] - W * 5) > 2: falla("tope: queda al", dicho(), "con", e5)
    # 6: otra pagina: sin ampliar. 7: se amplia y Ctrl 0 lo quita
    if not n.espera("otra", "lista", s=120): falla("no se abre la otra pagina")
    else:
        time.sleep(3); w = estado("otra"); print("  otra pagina:", w, flush=True)
        if not isinstance(w, list) or w[0] != W: falla("la otra pagina se ve ampliada:", w)
        if not consola("pinza hecha", 5): falla("no se hace la pinza 5")
        time.sleep(8); pc, _ = gesto(100, 100, 200); w = estado("otra"); print("  otra pagina, ampliada: al %d %% (esperado %d), %s" % (dicho(), pc, w), flush=True)
        if abs(dicho() - pc) > 2 or not isinstance(w, list) or abs(w[0] - W * dicho() / 100) > 2: falla("la otra pagina no se amplia como toca:", dicho(), w)
        n.tecla("ctrl-0"); time.sleep(8); w = estado("otra"); print("  Ctrl 0:", w, flush=True)
        if not isinstance(w, list) or w[0] != W: falla("Ctrl 0 no quita la ampliacion:", w)
finally:
    t = n.consola(); n.fin()
for l in [x for x in t.split("\n") if "[WEB-R3]" in x or "PANIC" in x or "pinza hecha" in x][:14]: print("   ", l.strip()[:160])
if "PANIC" in t or re.search(r"ha terminado \(codigo -?\d+\)", t): mal += 1; print("  FALLO: el nucleo o el proceso del navegador se han caido")
print("pinza: %s" % ("bien" if not mal else "%d fallos" % mal)); sys.exit(1 if mal else 0)
