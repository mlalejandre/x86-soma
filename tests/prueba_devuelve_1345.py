#!/usr/bin/env python3
"""SOMA_1345_DEVUELVE: en QEMU, el navegador de verdad: una pestana que ocupa cientos de MB, se cierra, y el proceso los devuelve al sistema; tres veces seguidas. Entre medias, una pagina que
mueve sus objetos sin parar (tests/web/1343/vivo.html) comprueba que no se ha llevado nada de nadie, y se vuelve a llenar lo devuelto.
    make ARCH=x86_64 && python3 tests/prueba_devuelve_1345.py [nucleos]"""
import os, re, sys, time
import nav_qemu as q
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "web", "1343"); NU = sys.argv[1] if len(sys.argv) > 1 else "4"
GORDA = "<!doctype html><title>gorda</title><h1>gorda</h1><script>var L=[];for(var i=0;i<900000;i++)L.push({i:i,t:'x'+i});var B=[];for(i=0;i<60;i++){var u=new Uint8Array(1<<20);u.fill(i+1);B.push(u)}</script>" + q.MANDO
def pag(r, b):
    r = r.split("?")[0]
    if r == "/vivo": return ("text/html", open(D + "/vivo.html").read().replace("parseInt(location.hash.slice(1)) || 60000", "30000").replace("VUELTAS = 400", "VUELTAS = 1e9").replace("if (++v < VUELTAS) return setTimeout(vuelta, 0);", "++v; if (!window.YA) return setTimeout(vuelta, 5);").replace("var n = 0, s = 0, ve", "window.YA = 0; setTimeout(vuelta, 5); var n = 0, s = 0, ve") + q.MANDO)
    if r == "/marco.html": return ("text/html", open(D + "/marco.html").read())
    if r.startswith("/gorda"): return ("text/html", GORDA)
n = q.Nav(pag, mem="3G", ordenes=["@9000", "navegador BASE/vivo"] + ["@6000", "navegador-aislado"] * 80, extra=["-smp", NU]); mal = 0; M = []
def falla(*a):
    global mal; mal += 1; print("  FALLO", *a, flush=True)
def monton():
    k = len(re.findall(r"memoria: +monton (\d+) KiB", n.consola())); t = time.time()
    while time.time() - t < 60:
        m = re.findall(r"memoria: +monton (\d+) KiB", n.consola())
        if len(m) > k: return int(m[-1]) // 1024
        time.sleep(0.5)
    return -1
try:
    if not n.espera("vivo", "lista", s=200): print("no arranca"); sys.exit(1)
    time.sleep(6); base = monton(); print("  al empezar: %d MB" % base, flush=True)
    for v in range(3):
        n.tecla("ctrl-t"); time.sleep(2); n.tecla("ctrl-l"); time.sleep(0.4); n.escribe("10.0.2.2:%d/gorda%d" % (n.puerto, v)); n.tecla("ret")
        if not n.espera("gorda%d" % v, "lista", s=150): falla("no carga la gorda"); n.foto("/tmp/dev.ppm"); break
        if n.js("gorda%d" % v, "L.length+' '+L[899999].t+' '+B.every((u,i)=>u[0]==i+1&&u[1048575]==i+1)", 40) != "900000 x899999 true": falla("la gorda no esta entera")
        lleno = monton(); n.tecla("ctrl-w"); time.sleep(14); vacio = monton(); M.append((lleno, vacio)); print("  con la gorda %d MB; al cerrarla %d MB" % (lleno, vacio), flush=True)
        if lleno < base + 80: falla("la prueba no llena")
        if vacio > base + (lleno - base) * 0.4 + 20: falla("no devuelve lo de la pestana cerrada")
        n.js("vivo", "window.R = 0; window.YA = 1", 30); r = None; t = time.time()
        while not r and time.time() - t < 40: r = n.js("vivo", "window.R || ''", 30); time.sleep(0.5)
        if r != "bien": falla("la otra pagina ha perdido algo:", r)
finally:
    t = n.consola(); n.fin(); open("/tmp/devuelve.txt", "w").write(t)
c = [x for x in re.findall(r"\[WEB-R3\] el proceso del navegador ha terminado \(codigo (-?\d+)\)", t) if x != "-4000"]
if c or "PANIC" in t or "no vacio su TLB" in t: falla("se ha caido", c, "PANIC" in t, "no vacio su TLB" in t)
print("devuelve 1345:", "bien" if not mal and len(M) == 3 else "%d fallos" % mal); sys.exit(1 if mal or len(M) < 3 else 0)
