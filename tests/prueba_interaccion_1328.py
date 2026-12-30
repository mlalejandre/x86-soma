#!/usr/bin/env python3
"""SOMA_1328_INTERACCION: en QEMU, con raton y teclado: usar las paginas de varias pestanas y que cada una responda a lo suyo (clics donde se pulsa, lo escrito en su campo,
su desplazamiento, sus desplegables), tambien al cambiar mientras carga, con enlaces que abren pestana y despues de cerrar otras.
    make ARCH=x86_64 && python3 tests/prueba_interaccion_1328.py [carpeta de capturas]"""
import sys, time
import nav_qemu as q

CUERPO = """<!doctype html><meta charset=utf-8><title>Pest NN</title><style>body{margin:0;font:16px sans-serif}#r{display:grid;grid-template-columns:repeat(6,1fr)}#r div{height:60px;border:1px solid #888;box-sizing:border-box}
#c7:hover{background:#fc8}#caja{position:absolute;left:300px;top:640px;width:300px;height:120px;overflow:auto;background:#eef}#caja p{margin:0;height:30px}</style>
<p style="margin:0;height:40px;white-space:nowrap"><input id=campo style="width:170px;height:20px;box-sizing:border-box;margin:0;position:absolute;left:5px;top:5px"><select id=sel style="position:absolute;left:200px;top:5px;width:80px;height:22px"><option>uno<option>dos<option>tres</select>
<button id=bot style="position:absolute;left:300px;top:5px;width:80px;height:24px">boton</button><a id=enl target=_blank href="/HijaNN" style="position:absolute;left:400px;top:5px">hija</a><a id=mismo href="/OtraNN" style="position:absolute;left:460px;top:5px">otra</a>
<button id=abre onclick="window.V=window.open('/VentNN')" style="position:absolute;left:520px;top:5px;width:80px;height:24px">abre</button><textarea id=area style="position:absolute;left:620px;top:2px;width:120px;height:34px;box-sizing:border-box"></textarea></p>
<div id=r></div><div id=caja></div><script>for(var i=0;i<300;i++){var d=document.createElement("div");d.id="c"+i;d.textContent="NN "+i;document.getElementById("r").appendChild(d)}
for(i=0;i<40;i++){d=document.createElement("p");d.id="q"+i;d.textContent="linea "+i;document.getElementById("caja").appendChild(d)}</script>"""
malos = 0


def ck(ok, que, *mas):
    global malos
    malos += not ok; print("  ok   " if ok else "  FALLO", que, *([] if ok else mas), flush=True); return ok


def pag(r, b):
    n = r.strip("/").split("?")[0]
    if n.startswith("lenta"): time.sleep(6); return "text/css", "body{color:#040}"
    if not n[:1].isupper(): return None
    c = CUERPO.replace("NN", n)
    if n.startswith("Lenta"): c = c.replace("<div id=r>", '<link rel=stylesheet href="/lenta.css"><div id=r>', 1)
    return "text/html", c + q.MANDO


def main():
    fotos = sys.argv[1] if len(sys.argv) > 1 else "/tmp"; n = q.Nav(pag, ordenes=["@9000", "navegador BASE/A"])
    OX, OY = 621, 250                                                    # donde empieza la pagina con la ventana que se abre sola
    PY = 191; pest = lambda i, k: 631 + int((min(206, (k and 1130 // k))) * (i + 0.4))
    P = lambda x, y: (OX + x, OY + y); foto = lambda x: n.foto("%s/%s.ppm" % (fotos, x))

    def clic_en(pg, x, y, quien, que, **k):
        for _ in range(2):
            d = len(n.ev); n.clic(*P(x, y)); e = n.espera(pg, "click", d, 6)
            if not e or abs(e["x"] - x) <= 1 and abs(e["y"] - y) <= 1: break
            n.raton = None                                               # a QEMU se le pierde algun movimiento con la maquina cargada: otra vez desde la esquina
        return ck(e and e["id"] == quien and abs(e["x"] - x) <= 1 and abs(e["y"] - y) <= 1, que, "llega", e, [z for z in n.ev[d:] if z["t"] != "mousemove"][:6])

    def escribe_en(pg, t, quien, vale, que):
        d = len(n.ev); n.escribe(t); e = n.espera(pg, "input", d, 6, v=vale)
        return ck(e and e["id"] == quien, que, [(z["n"], z["t"], z["id"], z.get("v")) for z in n.ev[d:] if z["t"] in ("input", "keydown")][-6:])

    def ve(pg, d, que, s=12):
        t = time.time(); e = n.hasta(lambda: n.js(pg, "document.visibilityState", 4) == "visible", s); return ck(e, "%s (%.1f s)" % (que, time.time() - t))

    def abre(ruta):
        d = len(n.ev); n.tecla("ctrl-t"); time.sleep(1.5); n.tecla("ctrl-l"); n.escribe("10.0.2.2:%d/%s" % (n.puerto, ruta)); n.tecla("ret")
        return ck(n.espera(ruta, "lista", d, 25), "pestana nueva con la pagina " + ruta)
    corta = lambda x: len(sys.argv) > 2 and sys.argv[2] == x             # para mirar solo el principio
    try:
        if not n.espera("A", "lista", s=120): print("no arranca", n.consola()[-1500:]); return 1
        time.sleep(3); n.ir(700, 700)
        # --- una pestana
        clic_en("A", 340, 17, "bot", "A: clic en el boton"); clic_en("A", 60, 15, "campo", "A: clic en el campo"); escribe_en("A", "hola", "campo", "hola", "A: escribir")
        clic_en("A", 320, 70, "c1", "A: clic en una casilla")
        n.ir(*P(800, 400)); d = len(n.ev); n.rueda(-1, 3); time.sleep(1.5); sy = n.js("A", "Math.round(scrollY)"); ck(sy > 50, "A: la rueda desplaza", sy)
        ck(n.espera("A", "wheel", d, 3), "A: la pagina ve la rueda")
        q0 = n.js("A", "document.elementFromPoint(200,300).id"); clic_en("A", 200, 300, q0, "A: clic desplazada: " + str(q0))
        # --- otra
        abre("B"); time.sleep(1.5); ck(n.js("B", "Math.round(scrollY)") == 0, "B empieza arriba")
        clic_en("B", 60, 15, "campo", "B: clic en el campo"); escribe_en("B", "bee", "campo", "bee", "B: escribir")
        ck(n.js("A", "document.visibilityState") == "hidden", "A sabe que no se ve"); foto("1_b")
        # --- volver
        d = len(n.ev); n.tecla("ctrl-tab"); ve("A", d, "Ctrl+Tab vuelve a A"); time.sleep(0.6)
        ck(n.js("A", "Math.round(scrollY)") == sy, "A sigue por donde iba", n.js("A", "scrollY"), sy); foto("2_a")
        clic_en("A", 200, 300, q0, "A: clic en el mismo sitio, desplazada")
        d = len(n.ev); n.ir(*P(500, 420)); e = n.espera("A", "mousemove", d, 4); ck(e, "A: el raton se mueve sobre ella"); ck(not [z for z in n.ev[d:] if z["n"] == "B" and z["t"] != "res"], "y B no se entera", [z for z in n.ev[d:] if z["n"] == "B"][:3])
        n.js("A", "scrollTo(0,0)"); time.sleep(0.6); clic_en("A", 100, 15, "campo", "A: clic en su campo"); escribe_en("A", "x", "campo", "holax", "A: sigue escribiendo donde estaba")
        # --- ir y volver sin tocar nada: el foco es de cada una
        d = len(n.ev); n.clic(pest(1, 2), PY); ve("B", d, "clic en la pestana B"); escribe_en("B", "z", "campo", "beez", "B: el campo conserva el foco")
        d = len(n.ev); n.clic(pest(0, 2), PY); ve("A", d, "clic en la pestana A"); escribe_en("A", "y", "campo", "holaxy", "A: el campo conserva el foco")
        # --- desplegable abierto y cambiar de pestana
        n.clic(*P(240, 16)); time.sleep(1); foto("3_desplegable"); d = len(n.ev); n.tecla("ctrl-tab"); ve("B", d, "Ctrl+Tab con un desplegable abierto"); time.sleep(0.5); foto("4_sin_desplegable"); clic_en("B", 230, 70, "c1", "B: con el desplegable de A abierto, el clic es de B")
        n.tecla("ctrl-tab"); ve("A", d, "y de vuelta"); time.sleep(0.5); clic_en("A", 230, 70, "c1", "A: al volver, el clic es de la pagina")
        d = len(n.ev); n.clic(*P(240, 16)); time.sleep(1); n.tecla("down"); n.tecla("ret"); e = n.espera("A", "change", d, 5); ck(e and e["v"] == "dos", "A: el desplegable con el teclado", e, n.js("A", "sel.value"))
        d = len(n.ev); n.clic(*P(240, 16)); time.sleep(1); foto("5_desplegable"); n.clic(*P(230, 16 + 14 + 22 * 2 + 10)); e = n.espera("A", "change", d, 5); ck(e and e["v"] == "tres", "A: el desplegable con el raton", e, n.js("A", "sel.value"))
        if corta("desplegable"): return 0
        # --- enlaces que abren pestana y window.open
        d = len(n.ev); n.clic(*P(412, 14)); ck(n.espera("HijaA", "lista", d, 15), "un enlace con target=_blank abre otra pestana"); ve("HijaA", d, "y se ve"); time.sleep(1); clic_en("HijaA", 340, 17, "bot", "Hija: clic en el boton"); clic_en("HijaA", 60, 15, "campo", "Hija: clic en el campo"); escribe_en("HijaA", "uno", "campo", "uno", "Hija: escribir")
        d = len(n.ev); n.tecla("ctrl-w"); r = n.hasta(lambda: [x for x in ("A", "B") if n.js(x, "document.visibilityState", 3) == "visible"], 10); ck(r, "cerrar la hija deja ver otra", r); pg = (r or ["A"])[0]
        clic_en(pg, 340, 17, "bot", pg + ": clic en el boton tras cerrar"); clic_en(pg, 100, 15, "campo", pg + ": clic en el campo"); v = n.js(pg, "campo.value"); escribe_en(pg, "w", "campo", v + "w", pg + ": escribir")
        d = len(n.ev); n.clic(*P(560, 17)); ck(n.espera("Vent" + pg, "lista", d, 15), "window.open abre otra pestana"); ve("Vent" + pg, d, "y se ve"); time.sleep(1); clic_en("Vent" + pg, 340, 17, "bot", "Ventana: clic"); foto("6_ventana")
        d = len(n.ev); n.js("Vent" + pg, "setTimeout(function(){close()},100)"); r = n.hasta(lambda: [x for x in ("A", "B") if n.js(x, "document.visibilityState", 3) == "visible"], 10); ck(r, "close() la cierra", r); pg = (r or ["A"])[0]; time.sleep(0.5); clic_en(pg, 340, 17, "bot", pg + ": clic tras cerrarse la otra")
        # --- cambiar mientras carga
        n.tecla("ctrl-t"); time.sleep(1.5); n.tecla("ctrl-l"); n.escribe("10.0.2.2:%d/Lenta" % n.puerto); d = len(n.ev); n.tecla("ret"); time.sleep(2); n.clic(pest(0, 3), PY); ve("A", d, "irse mientras otra carga"); clic_en("A", 340, 17, "bot", "A: clic mientras otra carga"); clic_en("A", 60, 15, "campo", "A: clic en el campo"); v = n.js("A", "campo.value"); escribe_en("A", "k", "campo", v[:0] + "k" if not v else None or n.js("A", "campo.value") + "k", "A: escribir")
        d = len(n.ev); n.clic(pest(2, 3), PY); ck(n.espera("Lenta", "lista", 0, 25), "la que se dejo cargando acaba de cargar"); ve("Lenta", d, "y se ve"); time.sleep(1); clic_en("Lenta", 340, 17, "bot", "Lenta: clic en el boton"); foto("7_lenta")
        # --- dentro de una caja que se desplaza
        n.ir(*P(400, 700)); n.rueda(-1, 2); time.sleep(1); c = n.js("Lenta", "caja.scrollTop"); ck(c > 0 and n.js("Lenta", "scrollY") == 0, "la rueda mueve la caja, no la pagina", c, n.js("Lenta", "scrollY")); q1 = n.js("Lenta", "document.elementFromPoint(340,700).id"); clic_en("Lenta", 340, 700, q1, "clic dentro de la caja: " + str(q1))
        # --- atras y adelante, cada una con su historia
        n.clic(*P(470, 14)); ck(n.espera("OtraLenta", "lista", 0, 15), "seguir un enlace"); time.sleep(1); n.tecla("ctrl-tab"); time.sleep(2); n.tecla("ctrl-shift-tab"); time.sleep(2); d = len(n.ev); n.tecla("alt-left"); ck(n.espera("Lenta", "lista", d, 20) or n.js("Lenta", "document.visibilityState") == "visible", "atras, tras ir a otra pestana y volver"); time.sleep(1); clic_en("Lenta", 340, 17, "bot", "Lenta: clic tras volver atras"); foto("8_atras")
        # --- muchas, y cambios rapidos
        for i in range(4): abre("M%d" % i)
        for _ in range(9): n.tecla("ctrl-tab")
        r = n.hasta(lambda: [x for x in ("A", "B", "Lenta", "M0", "M1", "M2", "M3") if n.js(x, "document.visibilityState", 4) == "visible"], 20) or []; ck(len(r) == 1, "nueve cambios seguidos: se ve una y solo una", r)
        if r: time.sleep(1); clic_en(r[0], 340, 17, "bot", r[0] + ": clic"); clic_en(r[0], 100, 15, "campo", r[0] + ": campo"); v = n.js(r[0], "campo.value"); escribe_en(r[0], "q", "campo", v + "q", r[0] + ": escribir"); foto("9_muchas")
        ck("PANIC" not in n.consola() and "ha terminado" not in n.consola(), "sin caidas", n.consola()[-600:])
    finally: n.fin()
    print("prueba_interaccion_1328: %s" % ("TODO BIEN" if not malos else "%d mal" % malos)); return 1 if malos else 0


if __name__ == "__main__": sys.exit(main())
