#!/usr/bin/env python3
"""SOMA_1606_CAPA_ARRASTRE: en QEMU, arrastrar y estirar ventanas con lo de detras guardado.
  - `escritorio capa comprueba` compara CADA fotograma hecho con la capa con pintarlo todo, punto a punto: ninguno distinto, con ventanas
    opacas y translucidas, imagen de fondo, tema claro, la barra fija arriba y abajo, y una sola ventana;
  - tras arrastrar la Calculadora, sus teclas responden donde estan ahora: se pulsan 7 y 8 y la foto de la pantalla es la misma que
    haciendolo todo con `escritorio capa off`;
  - un arrastre pinta lo de detras pocas veces y lo reutiliza muchas; con la capa apagada, ninguna;
  - al soltar no queda memoria cogida por la capa (`escritorio capa` lo dice).
    make ARCH=x86_64 && python3 tests/prueba_capa_1606.py [archivo donde dejar el registro [carpeta donde dejar las fotos]]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos tres minutos."""
import json, os, re, shutil, socket, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)

def qmp(sock_path, orden, args=None):
    s = socket.socket(socket.AF_UNIX); s.settimeout(20); s.connect(sock_path)
    f = s.makefile("rw", encoding="utf-8")
    f.readline()
    for o in ({"execute": "qmp_capabilities"}, {"execute": orden, "arguments": args or {}}):
        f.write(json.dumps(o) + "\n"); f.flush()
        while True:
            r = json.loads(f.readline())
            if "return" in r or "error" in r: break
    s.close()
    return r

FIN = "CAPA_PRUEBA_FIN"
MUEVE = ["escritorio banco lleva 300 200", "escritorio banco lleva 1100 80", "escritorio banco estira 760 520", "escritorio banco lleva 40 380", "escritorio banco estira 560 640",
         "escritorio banco lleva 0 0", "escritorio banco lleva 700 260"]
CASOS = (("ventanas opacas", [], []), ("ventanas translucidas", ["escritorio opacidad 85"], []), ("muy translucidas (60 %)", ["escritorio opacidad 60"], ["escritorio opacidad 100"]),
         ("imagen de fondo", ["escritorio fondo aurora", "@1500"], ["escritorio fondo ninguno"]), ("tema claro", ["escritorio tema claro", "@1500"], ["escritorio tema oscuro", "@1000"]),
         ("barra fija arriba", ["escritorio barra fija", "@1000"], []), ("barra fija abajo", ["escritorio barra abajo", "@1500"], ["escritorio barra arriba", "escritorio barra auto", "@1000"]))
SOLA = ("una sola ventana", ["cerrar todo", "@1500", "archivos", "@3000"], [])
def caso(antes, despues): return antes + ["@800", "escritorio capa reinicia", "escritorio capa comprueba"] + MUEVE + ["escritorio capa", "escritorio capa comprueba off"] + despues
CALC = ["escritorio banco lleva 900 300", "escritorio banco lleva 400 250", "escritorio banco clic 376 384", "escritorio banco clic 440 384", "@800"]
ORDENES = ["@9000", "calculadora", "@2500", "paint", "@2500", "ajustes", "@2500", "terminal", "@2500", "archivos", "@3000"]
for _, a, d in CASOS + (SOLA,): ORDENES += caso(a, d)
ORDENES += (["cerrar todo", "@1500", "ajustes", "@2500", "calculadora", "@2500", "escritorio banco lleva 400 250", "@500", "echo FOTO_ANTES", "@5000", "escritorio capa reinicia"] + CALC +
            ["escritorio capa", "echo FOTO_CON", "@5000", "cerrar todo", "@1500", "ajustes", "@2500", "calculadora", "@2500", "escritorio capa off", "escritorio capa reinicia"] + CALC +
            ["escritorio capa", "echo FOTO_SIN", "@5000", "escritorio capa on", "echo " + FIN])
with tempfile.TemporaryDirectory(prefix="soma_capa1606_") as td:
    disco, log, cf, mon = (os.path.join(td, e) for e in ("hdd.img", "serie.log", "cmds.txt", "qmp"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
                          "-serial", "file:%s" % log, "-qmp", "unix:%s,server=on,wait=off" % mon, "-vga", "std", "-display", "none"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, fotos = "", {}
    try:
        tope = time.time() + 540
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in ("FOTO_ANTES", "FOTO_CON", "FOTO_SIN"):
                if m not in fotos and "\n" + m + "\n" in t:
                    time.sleep(2)
                    f = os.path.join(td, m + ".ppm")
                    qmp(mon, "screendump", {"filename": f})
                    fotos[m] = open(f, "rb").read() if os.path.exists(f) else b""
            if "\n" + FIN + "\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.5)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t)
if len(sys.argv) > 2:
    os.makedirs(sys.argv[2], exist_ok=True)
    for m, d in fotos.items(): open(os.path.join(sys.argv[2], m + ".ppm"), "wb").write(d)

BARRA = 60                                                            # la barra (el orbe gira, el reloj corre) no se compara en las fotos
def distintos(a, b):
    def cuerpo(d):
        c = d.split(b"\n", 3)
        return (c[1], c[3]) if len(c) == 4 and c[0] == b"P6" else None
    x, y = cuerpo(a), cuerpo(b)
    if not x or not y or x[0] != y[0] or len(x[1]) != len(y[1]): return -1, None
    w = int(x[0].split()[0]); n = 0; c = [1 << 30, 1 << 30, -1, -1]
    for f in range(BARRA, len(x[1]) // (3 * w)):
        u, v = x[1][f * 3 * w:(f + 1) * 3 * w], y[1][f * 3 * w:(f + 1) * 3 * w]
        if u == v: continue
        for i in range(w):
            if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3]: n += 1; c = [min(c[0], i), min(c[1], f), max(c[2], i), max(c[3], f)]
    return n, (c if n else None)
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\n" + FIN + "\n" in t, "panico o las ordenes no acabaron")
res = [m.group(1) for m in re.finditer(r"\[CMD\] escritorio capa\n(.*?)\[CMD-FIN\]", t, re.S)]
ck(len(res) == len(CASOS) + 3, "faltan respuestas de escritorio capa (%d de %d)" % (len(res), len(CASOS) + 3))
def cuentas(b):
    a = re.search(r"guardado: (\d+); veces que se ha pintado: (\d+); interiores reutilizados: (\d+); sin memoria: (\d+); memoria cogida ahora: (\d+) KiB", b)
    c = re.search(r"comprobados contra pintarlo todo: (\d+), distintos (\d+) \((\d+) puntos\), sin comparar (\d+)([^\n]*)", b)
    return ([int(v) for v in a.groups()] if a else None), ([int(v) for v in c.groups()[:4]] + [c.group(5)] if c else None)
for (nombre, _, _), b in zip(CASOS + (SOLA,), res):
    a, c = cuentas(b)
    ck(a is not None and c is not None, nombre + ": no da las cuentas: " + b[:300])
    if a is None or c is None: continue
    print("  %-34s %4d fotogramas comprobados, %d distintos; lo de detras se pinto %d veces" % (nombre + ":", c[0], c[1], a[1]))
    ck(c[0] >= 100, "%s: pocos fotogramas con la capa (%d)" % (nombre, c[0]))
    ck(c[1] == 0, "%s: %d fotogramas no son iguales que pintandolo todo (%d puntos)%s" % (nombre, c[1], c[2], c[4]))
    ck(a[0] > 3 * a[1], "%s: la capa se rehace demasiado (%d veces para %d fotogramas)" % (nombre, a[1], a[0]))
    ck(a[2] > 40, "%s: el interior de la ventana no se reutiliza (%d)" % (nombre, a[2]))
    ck(a[3] == 0 and a[4] == 0, "%s: sin memoria %d veces, o quedan %d KiB cogidos al soltar" % (nombre, a[3], a[4]))
if len(res) == len(CASOS) + 3:
    con, sin = cuentas(res[-2])[0], cuentas(res[-1])[0]
    ck(con is not None and con[0] > 30 and sin is not None and sin[0] == 0 and sin[1] == 0, "la capa no se enciende o no se apaga: %s y %s" % (con, sin))
med = re.findall(r"escritorio banco estira: la ventana de delante mide (\d+)x(\d+)", t)
ck(len(med) == 2 * (len(CASOS) + 1) and len(set(med)) >= 2, "estirar no cambia el tamano: %s" % sorted(set(med)))
ck(all(len(fotos.get(m, b"")) > 1000000 for m in ("FOTO_ANTES", "FOTO_CON", "FOTO_SIN")), "faltan fotos de la pantalla")
if len(fotos) == 3:
    n, c = distintos(fotos["FOTO_CON"], fotos["FOTO_SIN"]); k, kc = distintos(fotos["FOTO_ANTES"], fotos["FOTO_CON"])
    print("  teclas de la Calculadora tras arrastrarla: con la capa y sin ella %d puntos distintos%s; pulsarlas cambia %d" % (n, " en %s" % c if c else "", k))
    ck(n == 0, "tras arrastrar y pulsar 7 y 8, la pantalla no es la misma con la capa y sin ella (%d puntos en %s)" % (n, c))
    ck(k > 50, "pulsar 7 y 8 en la Calculadora no cambia nada: los clics no llegan a sus teclas")
print("prueba_capa_1606:", "bien" if not mal else "%d fallos" % mal)
sys.exit(1 if mal else 0)
