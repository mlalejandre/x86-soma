#!/usr/bin/env python3
"""SOMA_1607_RITMO: en QEMU, la barra y el ritmo del escritorio, con ventanas opacas y translucidas.
  - pasar el raton por la barra (resaltados y rotulos) y taparla y destaparla con una ventana recompone solo su franja, y queda igual que
    recomponiendo entero (`escritorio zona comprueba`: ningun punto distinto, ni en la franja ni en el resto);
  - las fotos de la pantalla con un rotulo puesto, con las solapas escondidas y otra vez a la vista son las mismas que con
    `escritorio zona off` (todo entero, como antes);
  - una solapa que sale o se esconde pinta a ritmo de fotograma, no en cada vuelta del bucle;
  - pasar el raton por la barra con ventanas translucidas ocupa el nucleo menos de la mitad que recomponiendo entero;
  - con todo quieto, el orbe va igual de rapido con ventanas translucidas que con opacas.
    make ARCH=x86_64 && python3 tests/prueba_ritmo_1607.py [archivo donde dejar el registro [carpeta donde dejar las fotos]]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos dos minutos."""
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

FIN = "RITMO_PRUEBA_FIN"
def pasa(veces): return [o for _ in range(veces) for x in (20, 60, 140, 900, 930, 960, 990, 1020, 1700, 1740, 1780, 1820, 1860, 1890) for o in ("escritorio raton %d 20" % x, "@70")]
TAPA = ["escritorio banco lleva 600 0", "@900", "escritorio banco lleva 700 300", "@900"]
MARCAS = []
def fotos_de(caso):
    r = []
    r += ["escritorio banco lleva 700 300", "@500", "escritorio banco lleva 700 300", "@500"]   # dos veces: al salir de una columna queda corrida
    for m, o in (("ROTULO", ["escritorio raton 1700 20", "@1500"]), ("TAPADA", ["escritorio raton 900 700", "escritorio banco lleva 600 0", "@1500"]),
                 ("VUELTA", ["escritorio banco lleva 700 300", "@500", "escritorio banco lleva 700 300", "escritorio raton 900 900", "@1500"])):
        MARCAS.append("F_%s_%s" % (caso, m)); r += o + ["echo " + MARCAS[-1], "@4500"]
    return r
ORDENES = ["@9000", "calculadora", "@2500", "paint", "@2500", "ajustes", "@2500", "archivos", "@3000", "escritorio banco lleva 700 300", "@800"]
for op in ("100", "85"):
    ORDENES += ["escritorio opacidad " + op, "escritorio raton 900 700", "@1500", "escritorio zona reinicia", "escritorio medir", "@6000", "escritorio medir", "escritorio zona", "escritorio latido"]   # quieto
    ORDENES += ["escritorio medir"] + pasa(2) + ["escritorio medir", "escritorio raton 900 700", "@800", "escritorio zona reinicia"] + TAPA * 2 + ["escritorio zona"]
    ORDENES += ["escritorio zona reinicia", "escritorio zona comprueba"] + pasa(1) + TAPA + ["@800", "escritorio zona comprueba off", "escritorio zona"] + fotos_de(op + "_ZONA")
    ORDENES += ["escritorio zona off", "escritorio raton 900 700", "@800", "escritorio medir"] + pasa(2) + ["escritorio medir"] + fotos_de(op + "_ENTERO") + ["escritorio zona on"]
ORDENES += ["echo " + FIN]
with tempfile.TemporaryDirectory(prefix="soma_ritmo1607_") as td:
    disco, log, cf, mon = (os.path.join(td, e) for e in ("hdd.img", "serie.log", "cmds.txt", "qmp"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-rtc", "base=2026-01-01T10:00:05", "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
                          "-serial", "file:%s" % log, "-qmp", "unix:%s,server=on,wait=off" % mon, "-vga", "std", "-display", "none"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, fotos = "", {}
    try:
        tope = time.time() + 420
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in MARCAS:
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

# en las fotos no se comparan el orbe (gira) ni la hora (corre)
FUERA = ((0, 0, 64, 48), (1800, 0, 1862, 40))
def distintos(a, b):
    def cuerpo(d):
        c = d.split(b"\n", 3)
        return (c[1], c[3]) if len(c) == 4 and c[0] == b"P6" else None
    x, y = cuerpo(a), cuerpo(b)
    if not x or not y or x[0] != y[0] or len(x[1]) != len(y[1]): return -1, None
    w = int(x[0].split()[0]); n = 0; c = [1 << 30, 1 << 30, -1, -1]
    for f in range(len(x[1]) // (3 * w)):
        u, v = x[1][f * 3 * w:(f + 1) * 3 * w], y[1][f * 3 * w:(f + 1) * 3 * w]
        if u == v: continue
        for i in range(w):
            if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3] and not any(a <= i < c1 and b1 <= f < d for a, b1, c1, d in FUERA): n += 1; c = [min(c[0], i), min(c[1], f), max(c[2], i), max(c[3], f)]
    return n, (c if n else None)
def bloques(orden): return [m.group(1) for m in re.finditer(r"\[CMD\] " + re.escape(orden) + r"\n(.*?)\[CMD-FIN\]", t, re.S)]
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\n" + FIN + "\n" in t, "panico o las ordenes no acabaron")
med = [(float(m.group(1).replace(",", ".")), int(m.group(2))) for b in bloques("escritorio medir") for m in [re.search(r"ocupado por el escritorio: ([\d,]+) % del tiempo.*?latidos: \d+ completos y (\d+) solo de la barra", b, re.S)] if m]
zon = bloques("escritorio zona")
ck(len(med) == 6 and len(zon) == 6, "faltan medidas (%d de 6) o respuestas de escritorio zona (%d de 6)" % (len(med), len(zon)))
if len(med) == 6 and len(zon) == 6:
    print("  latidos del orbe con todo quieto (6 s): %d con ventanas opacas, %d translucidas" % (med[0][1], med[3][1]))
    ck(med[0][1] >= 150 and med[3][1] >= 150, "con todo quieto el orbe no va a 25 fotogramas por segundo o mas: %d y %d en 6 s" % (med[0][1], med[3][1]))
    for k, op in ((0, "opacas"), (3, "translucidas")):
        print("  pasar el raton por la barra, ventanas %s: %.0f %% del nucleo (recomponiendo entero: %.0f %%)" % (op, med[k + 1][0], med[k + 2][0]))
        ck(med[k + 1][0] < med[k + 2][0], "ventanas %s: por zonas no ocupa menos" % op)
    ck(med[4][0] * 2 < med[5][0], "translucidas: pasar el raton por la barra no baja a menos de la mitad: %.0f y %.0f %%" % (med[4][0], med[5][0]))
    for q, op in ((1, "opacas"), (4, "translucidas")):
        a = re.search(r"barra saliendo o escondiendose: (\d+) franjas y (\d+) enteras", zon[q])
        n = [int(v) for v in a.groups()] if a else [-1, -1]
        print("  tapar y destapar la barra dos veces, ventanas %s: %d franjas y %d enteras" % (op, n[0], n[1]))
        ck(a is not None and 0 < sum(n) <= 4 * 3 * 16, "ventanas %s: la animacion de las solapas no va a ritmo de fotograma: %s" % (op, n))
        c = re.search(r"comprobadas (\d+), distintas (\d+) \((\d+) puntos\), sin comparar (\d+)", zon[q + 1]); g = re.search(r"comprobadas contra recomponer entero: (\d+), distintas (\d+) \((\d+) puntos\)([^\n]*)", zon[q + 1])
        ck(c is not None and g is not None, "ventanas %s: no hay comprobacion: %s" % (op, zon[q + 1][:400]))
        if c and g:
            print("    comprobadas %s franjas de la barra (%s distintas) y %s recomposiciones (%s distintas)" % (c.group(1), c.group(2), g.group(1), g.group(2)))
            ck(int(c.group(1)) >= 20 and c.group(2) == "0", "ventanas %s: la franja de la barra no queda igual que recomponiendo entero: %s" % (op, c.groups()))
            ck(int(g.group(1)) >= 40 and g.group(2) == "0", "ventanas %s: el resto no queda igual: %s" % (op, g.groups()))
ck(len(fotos) == len(MARCAS) and all(len(v) > 1000000 for v in fotos.values()), "faltan fotos (%d de %d)" % (len(fotos), len(MARCAS)))
for op in ("100", "85"):
    for m in ("ROTULO", "TAPADA", "VUELTA"):
        n, c = distintos(fotos.get("F_%s_ZONA_%s" % (op, m), b""), fotos.get("F_%s_ENTERO_%s" % (op, m), b""))
        ck(n == 0, "opacidad %s, foto %s: por zonas y entero no son iguales (%d puntos en %s)" % (op, m, n, c))
    n, _ = distintos(fotos.get("F_%s_ZONA_TAPADA" % op, b""), fotos.get("F_%s_ZONA_VUELTA" % op, b"")); ck(n > 5000, "opacidad %s: tapar la barra no cambia la pantalla" % op)
print("prueba_ritmo_1607:", "bien" if not mal else "%d fallos" % mal)
sys.exit(1 if mal else 0)
