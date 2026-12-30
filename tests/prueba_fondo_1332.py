#!/usr/bin/env python3
"""SOMA_1332_FONDO: en QEMU, con raton y teclado: una pestana que se deja cargando sigue por detras, y un enlace abierto con Ctrl+clic se carga sin ir a el y sin parar a la que se ve.
    make ARCH=x86_64 && python3 tests/prueba_fondo_1332.py"""
import re, sys, time
import nav_qemu as q

SERVIDOR = 9.0                                                           # lo que tarda en contestar el servidor lento
CUERPO = """<!doctype html><meta charset=utf-8><title>Pest NN</title><link rel=stylesheet href="/hojaNN.css"><style>body{margin:0;font:16px sans-serif}a,button{position:absolute;top:5px;left:5px;width:180px;height:24px}</style>
<a id=enl href="/FondoNN">por detras</a><button id=bot style="left:200px">boton</button><div style="height:3000px"></div>
<script>window.t0=Date.now();window.visto=document.visibilityState;window.cuadros=0;(function f(){cuadros++;requestAnimationFrame(f)})();window.cargada=0;addEventListener('load',function(){cargada=1})</script>"""
malos = 0; llega = {}


def ck(ok, que, *mas):
    global malos
    malos += not ok; print("  ok   " if ok else "  FALLO", que, *([] if ok else mas), flush=True); return ok


def pag(r, b):
    n = r.strip("/").split("?")[0]; llega.setdefault(n, []).append(time.time())
    if n.startswith("hoja"): return "text/css", "body{color:#040}"
    if not n[:1].isupper(): return None
    if n.startswith("Lenta") or "Lento" in n: time.sleep(SERVIDOR)
    if n.startswith("Fallo"): return "text/html", "<title>no esta</title>no esta", 404
    return "text/html", CUERPO.replace("NN", n) + q.MANDO


def main():
    n = q.Nav(pag, ordenes=["@9000", "navegador BASE/A"]); P = lambda x, y: (621 + x, 250 + y); veces = lambda k: len(llega.get(k, []))

    def direccion(ruta): n.tecla("ctrl-l"); n.escribe("10.0.2.2:%d/%s" % (n.puerto, ruta)); n.tecla("ret")

    def ctrl_clic(pg, x, y):
        for _ in range(3):
            n.ir(*P(x, y)); n.mando("sendkey ctrl 700"); time.sleep(0.15); n.boton(1); n.boton(0); time.sleep(0.8)
            if n.hasta(lambda: "Fondo" + pg in llega, 5): return True
            n.raton = None
        return False
    try:
        if not n.espera("A", "lista", s=120): print("no arranca", n.consola()[-1500:]); return 1
        time.sleep(3)
        # --- Ctrl+clic: se carga por detras; sus scripts, al verla
        ck(ctrl_clic("A", 60, 15), "Ctrl+clic: el documento se pide sin ir a la pestana"); ck(n.hasta(lambda: "hojaFondoA.css" in llega, 8), "y sus estilos")
        time.sleep(2); ck(not any(e["n"] == "FondoA" for e in n.ev), "sus scripts esperan a que se vea"); ck(n.js("A", "document.visibilityState") == "visible", "se sigue viendo la de antes")
        d = len(n.ev); t = time.time(); n.tecla("ctrl-tab"); e = n.espera("FondoA", "lista", d, 10); ck(e, "al ir a ella, corren (%.1f s)" % (time.time() - t))
        ck(n.js("FondoA", "visto") == "visible" and n.hasta(lambda: n.js("FondoA", "cargada") == 1, 8), "se ha visto a si misma visible y ha dado su load"); ck(veces("FondoA") == 1, "se ha pedido una vez", veces("FondoA"))
        # --- una lenta que se deja: sigue por detras, y mientras la que se ve responde
        d = len(n.ev); n.tecla("ctrl-t"); time.sleep(2); direccion("Lenta1"); ck(n.hasta(lambda: "Lenta1" in llega, 10), "una pagina de un servidor que tarda %d s" % SERVIDOR); time.sleep(1)
        t = time.time(); d = len(n.ev); n.tecla("ctrl-shift-tab"); ck(n.hasta(lambda: n.js("FondoA", "document.visibilityState", 3) == "visible", 12), "volver a la de antes sin esperarla (%.1f s)" % (time.time() - t))
        c0 = n.js("FondoA", "cuadros"); time.sleep(3); c1 = n.js("FondoA", "cuadros"); ck(isinstance(c0, int) and c1 - c0 > 30, "y se mueve mientras la otra carga: %s cuadros en 3 s" % (c1 - c0 if isinstance(c0, int) else "?"))
        ck(n.hasta(lambda: "hojaLenta1.css" in llega, SERVIDOR + 8), "la lenta ha acabado de llegar sin mirarla"); time.sleep(1); v = veces("Lenta1")
        t = time.time(); d = len(n.ev); n.tecla("ctrl-tab"); ck(n.espera("Lenta1", "lista", d, SERVIDOR - 2), "al volver ya esta (%.1f s)" % (time.time() - t)); ck(veces("Lenta1") == v, "sin pedirla otra vez", veces("Lenta1"), v)
        # --- volver antes de que llegue: se sigue esperando a la misma
        n.tecla("ctrl-t"); time.sleep(2); direccion("Lenta2"); n.hasta(lambda: "Lenta2" in llega, 10); time.sleep(1); n.tecla("ctrl-shift-tab"); time.sleep(3); v = veces("Lenta2"); d = len(n.ev); n.tecla("ctrl-tab")
        ck(n.espera("Lenta2", "lista", d, SERVIDOR + 6), "volver a medias: se acaba de cargar a la vista"); ck(veces("Lenta2") == v, "sin empezar otra vez", veces("Lenta2"), v)
        # --- atras en una cargada asi, e ir a otra mientras se espera
        d = len(n.ev); direccion("B"); ck(n.espera("B", "lista", d, 15), "otra direccion en esa pestana"); d = len(n.ev); n.tecla("alt-left"); ck(n.espera("Lenta2", "lista", d, SERVIDOR + 12), "y atras, a la que se cargo por detras")
        direccion("Lenta3"); n.hasta(lambda: "Lenta3" in llega, 10); time.sleep(1); n.tecla("ctrl-shift-tab"); time.sleep(2); n.tecla("ctrl-tab"); time.sleep(1); d = len(n.ev); t = time.time(); direccion("C")
        ck(n.espera("C", "lista", d, 8), "ir a otra mientras carga la que se dejo (%.1f s)" % (time.time() - t)); time.sleep(SERVIDOR); ck(n.js("C", "document.visibilityState") == "visible" and not any(e["n"] == "Lenta3" for e in n.ev), "y la dejada no vuelve")
        t = n.consola(); ck("PANIC" not in t and not re.search(r"proceso del navegador ha terminado", t), "sin caidas", t[-900:])
    finally: n.fin()
    print("prueba_fondo_1332: %s" % ("TODO BIEN" if not malos else "%d MAL" % malos)); return 1 if malos else 0


sys.exit(main())
