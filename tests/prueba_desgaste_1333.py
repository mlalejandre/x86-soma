#!/usr/bin/env python3
"""SOMA_1333_DESGASTE: en QEMU, el navegador de verdad con webs grabadas (tools/banco_web/pasarela_grabada.py las sirve) y uso al azar durante un rato largo: ir a otra web a
medias, pestanas, atras, recargar, clics, rueda y teclas. Cada pocos pasos se abre una pagina de control y se mira que el navegador contesta; al acabar se cuentan las veces
que su proceso se ha caido o se ha tenido que terminar, y lo que dice 'navegador medidas'.
    make ARCH=x86_64 && python3 tests/prueba_desgaste_1333.py [semilla [pasos]]          (SOMA_VELOCIDAD=carpeta de las webs grabadas; por defecto /tmp/velocidad; SOMA_WEBS=archivo: otras direcciones que las de siempre)"""
import os, random, re, subprocess, sys, time
import nav_qemu as q
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sem = int(sys.argv[1]) if len(sys.argv) > 1 else 1; N = int(sys.argv[2]) if len(sys.argv) > 2 else 60; random.seed(sem)
WEBS = ["es.wikipedia.org/wiki/Lince_ib%C3%A9rico", "www.rtve.es/", "www.elmundo.es/", "www.xataka.com/", "www.marca.com/", "www.filmaffinity.com/es/main.html", "developer.mozilla.org/es/docs/Web/JavaScript", "www.booking.com/", "www.rtve.es/noticias/"]
D = os.environ.get("SOMA_VELOCIDAD", "/tmp/velocidad")
if os.environ.get("SOMA_WEBS"): WEBS = [x.split()[0].split("://")[-1] for x in open(os.environ["SOMA_WEBS"]) if x.strip()]      # SOMA_1341: otra lista: un renglon por direccion
if not os.path.isdir(D): print("faltan las webs grabadas en", D, "(tools/banco_web/velocidad.py)"); sys.exit(2)
pas = subprocess.Popen([sys.executable, os.path.join(R, "tools/banco_web/pasarela_grabada.py")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
SALUD = "<!doctype html><title>salud</title><body><h1>salud</h1>" + q.MANDO
n = q.Nav(lambda r, b: ("text/html", SALUD) if r.startswith("/salud") else None, mem="3G", ordenes=["@9000", "navegador turnos", "navegador BASE/salud0"] + ["@45000", "navegador medidas"] * 60)
mal = 0; pest = 1; salud = 0; lentas = []
def falla(*a):
    global mal; mal += 1; print("  FALLO", *a, flush=True); n.foto("/tmp/desgaste_%d_%d.ppm" % (sem, mal))
def va(u): n.tecla("ctrl-l"); time.sleep(0.2); n.escribe(u); n.tecla("ret")
def mira(que):
    """una pagina de control en la pestana que se ve: si en 60 s no contesta, el navegador esta atascado"""
    global salud; salud += 1; nom = "salud%d" % salud; t = time.time(); va("10.0.2.2:%d/%s" % (n.puerto, nom))
    if not n.espera(nom, "lista", s=60): falla("no contesta tras", que); return
    d = time.time() - t; lentas.append(d)
    if n.js(nom, "1+1", 20) != 2: falla("la pagina de control no ejecuta nada tras", que)
try:
    if not n.espera("salud0", "lista", s=150): print("no arranca"); sys.exit(1)
    time.sleep(2)
    for i in range(N):
        op = random.choices(["web", "nueva", "cambia", "cierra", "atras", "recarga", "clic", "rueda", "tecla"], [6, 2 if pest < 6 else 0, 3 if pest > 1 else 0, 1 if pest > 2 else 0, 2, 1, 5, 4, 2])[0]; w = random.choice(WEBS)
        print("%3d %s %s" % (i, op, w if op in ("web", "nueva") else ""), flush=True)
        if op == "web": va(w)
        elif op == "nueva": n.tecla("ctrl-t"); time.sleep(0.5); va(w); pest += 1
        elif op == "cambia": [n.tecla("ctrl-tab") for _ in range(random.randint(1, 3))]
        elif op == "cierra": n.tecla("ctrl-w"); pest -= 1
        elif op == "atras": n.tecla("alt-left")
        elif op == "recarga": n.tecla("f5")
        elif op == "clic": n.clic(640 + random.randrange(1200), 270 + random.randrange(700))
        elif op == "rueda": n.ir(1100, 600); n.rueda(random.choice([-1, -1, -1, 1]), random.randint(2, 12))
        elif op == "tecla": n.tecla(random.choice(["pgdn", "pgup", "tab", "end", "home", "spc", "esc"]))
        time.sleep(random.choice([0.2, 0.5, 1, 3, 6, 12]))
        if i % 8 == 7: mira("el paso %d (%s)" % (i, op))
    mira("el final"); time.sleep(50)
finally:
    t = n.consola(); n.fin(); pas.kill()
cod = re.findall(r"\[WEB-R3\] el proceso del navegador ha terminado \(codigo (-?\d+)\)", t); caidas = len([c for c in cod if c != "-4000"]); echadas = len(re.findall(r"no se deja parar|no suelta el navegador|no responde \(bucle", t))
print("proceso del navegador: %d caidas y %d veces terminado por no soltar; paginas de control: %d, la mas lenta %.1f s" % (caidas, echadas, len(lentas), max(lentas or [0])))
if "navegador turnos: bien" not in t: mal += 1; print("  FALLO: navegador turnos")
for l in [x for x in t.split("\n") if "[WEB-R3]" in x or "PANIC" in x or "panic" in x][:12]: print("   ", l.strip()[:160])
m = [x.strip() for x in t.split("\n") if re.search(r"mont[oó]n|memoria del proceso|MiB", x)][-4:]
for l in m: print("   ", l[:200])
if "PANIC" in t: mal += 1; print("  FALLO: panico del nucleo")
if caidas: mal += 1; print("  FALLO: el proceso del navegador se ha caido %d veces (codigos %s)" % (caidas, " ".join(cod)))
print("desgaste %d: %s" % (sem, "bien" if not mal else "%d fallos" % mal)); sys.exit(1 if mal else 0)
