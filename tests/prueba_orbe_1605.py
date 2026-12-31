#!/usr/bin/env python3
"""SOMA_1605_LATIDO_TRANSLUCIDO: en QEMU, con tres ventanas translucidas (opacidad 85), la de delante tocando el boton de SOMA, y todo quieto.
  - el latido que solo mueve el orbe de la barra recompone su boton y no el escritorio entero: `escritorio zona` lo cuenta, y el
    escritorio ocupa el nucleo menos de la mitad que con `escritorio zona orbe off` (lo de antes);
  - lo que deja en pantalla es lo mismo que recomponiendo entero: `escritorio zona comprueba` compara cada latido, en la franja del
    boton (sin el orbe, que gira solo) y en el resto del escritorio, y no encuentra ningun punto distinto;
  - la foto de la pantalla de QEMU es IGUAL punto a punto con el camino nuevo y con el de antes (fuera del orbe);
  - con las ventanas opacas no cambia nada: sigue yendo por zona, como desde el 949.
    make ARCH=x86_64 && python3 tests/prueba_orbe_1605.py [archivo donde dejar el registro]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda minuto y medio."""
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

FIN = "ORBE_PRUEBA_FIN"
MIDE = ["@1500", "escritorio medir", "@6000", "escritorio medir"]
# La ventana de delante (Archivos) se lleva justo debajo del boton de SOMA, a y = 42: la franja que se recompone (56 puntos de alto
# a 1080) tiene dentro el borde de arriba de una ventana activa translucida, que es el caso dificil (su mezcla se hace al volcar).
# Mas arriba no vale: con una ventana debajo, el boton se esconde y no hay nada que recomponer
ORDENES = (["@9000", "calculadora", "@3000", "ajustes", "@3000", "archivos", "@3000", "escritorio banco lleva 10 42", "@1500", "escritorio zona reinicia"] + MIDE +        # opacas
           ["escritorio zona", "escritorio opacidad 85", "@2500", "escritorio zona reinicia", "echo FOTO_A", "@6000"] + MIDE +     # translucidas, camino nuevo
           ["escritorio zona", "escritorio zona orbe off", "@1500", "echo FOTO_B", "@6000"] + MIDE +                              # lo de antes
           ["escritorio zona orbe on", "@1500", "echo FOTO_C", "@6000", "escritorio zona reinicia", "escritorio zona comprueba", "@12000",
            "escritorio zona comprueba off", "escritorio zona", "escritorio opacidad 100", "echo " + FIN])
with tempfile.TemporaryDirectory(prefix="soma_orbe1605_") as td:
    disco, log, cf, mon = (os.path.join(td, e) for e in ("hdd.img", "serie.log", "cmds.txt", "qmp"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-rtc", "base=2026-01-01T10:00:00", "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
                          "-serial", "file:%s" % log, "-qmp", "unix:%s,server=on,wait=off" % mon, "-vga", "std", "-display", "none"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, fotos = "", {}
    try:
        tope = time.time() + 400
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in ("FOTO_A", "FOTO_B", "FOTO_C"):
                if m not in fotos and "\n" + m + "\n" in t:
                    time.sleep(2.5)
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

ORBE = (0, 0, 64, 48)                                                 # el orbe de la barra gira siempre: esa esquina no se compara
def distintos(a, b):
    """cuantos puntos difieren entre dos fotos (fuera del orbe) y la caja que los contiene; (-1, None) si no se pueden comparar"""
    def cuerpo(d):
        c = d.split(b"\n", 3)
        return (c[1], c[3]) if len(c) == 4 and c[0] == b"P6" else None
    x, y = cuerpo(a), cuerpo(b)
    if not x or not y or x[0] != y[0] or len(x[1]) != len(y[1]): return -1, None
    w = int(x[0].split()[0]); n = 0; caja = [1 << 30, 1 << 30, -1, -1]
    for f in range(len(x[1]) // (3 * w)):
        u, v = x[1][f * 3 * w:(f + 1) * 3 * w], y[1][f * 3 * w:(f + 1) * 3 * w]
        if u == v: continue
        for i in range(w):
            if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3] and not (ORBE[0] <= i < ORBE[2] and ORBE[1] <= f < ORBE[3]):
                n += 1; caja = [min(caja[0], i), min(caja[1], f), max(caja[2], i), max(caja[3], f)]
    return n, (caja if n else None)
def bloques(orden):
    return [m.group(1) for m in re.finditer(r"\[CMD\] " + re.escape(orden) + r"\n(.*?)\[CMD-FIN\]", t, re.S)]

mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\n" + FIN + "\n" in t, "panico o las ordenes no acabaron")
lle = re.search(r"escritorio banco lleva: la ventana de delante queda en (\d+),(\d+) (\d+)x(\d+)", t)
ck(lle is not None and int(lle.group(1)) < 100 and 40 <= int(lle.group(2)) <= 52, "la ventana de delante no ha quedado tocando la franja del boton de SOMA: %s" % (lle.groups() if lle else "no lo dice",))
if lle: print("  la ventana de delante, en %s,%s (%sx%s): su borde de arriba cae en la franja del boton de SOMA" % lle.groups())
med = [(float(m.group(1).replace(",", ".")), b) for b in bloques("escritorio medir") for m in [re.search(r"ocupado por el escritorio: ([\d,]+) % del tiempo", b)] if m]
ck(len(med) == 3, "faltan medidas del escritorio (%d de 3)" % len(med))
zon = bloques("escritorio zona")
ck(len(zon) == 3, "faltan respuestas de escritorio zona (%d de 3)" % len(zon))
def veces(b):
    m = re.search(r"el latido que solo mueve el orbe recompone su boton: (\d+) veces", b)
    return int(m.group(1)) if m else -1
if len(med) == 3 and len(zon) == 3:
    opaca, nueva, antes = med[0][0], med[1][0], med[2][0]
    print("  el escritorio ocupa el nucleo 0: ventanas opacas %.1f %%; translucidas %.1f %% (antes: %.1f %%)" % (opaca, nueva, antes))
    ck(veces(zon[0]) == 0, "con las ventanas opacas cuenta latidos con transparencia: %d" % veces(zon[0]))
    ck(veces(zon[1]) >= 100, "con las ventanas translucidas el latido del orbe no va por zona (%d veces en 8 s)" % veces(zon[1]))
    ck("enteras porque la zona no bastaba: 0" in zon[1], "alguna zona no basto y se recompuso entero")
    ck(nueva * 2 < antes, "el camino nuevo no ocupa menos de la mitad que el de antes: %.1f %% y %.1f %%" % (nueva, antes))
    ck(nueva < opaca * 3 + 3, "con transparencia el escritorio quieto ocupa mucho mas que con ventanas opacas: %.1f %% y %.1f %%" % (nueva, opaca))
    c = re.search(r"recompone su boton: (\d+) veces; comprobadas (\d+), distintas (\d+) \((\d+) puntos\), sin comparar (\d+)", zon[2])
    ck(c is not None and int(c.group(2)) >= 100 and c.group(3) == "0" and c.group(4) == "0", "la franja del boton no queda igual que recomponiendo entero: %s" % (str(c.groups()) if c else zon[2][:300]))
    g = re.search(r"comprobadas contra recomponer entero: (\d+), distintas (\d+) \((\d+) puntos\)", zon[2])
    ck(g is not None and int(g.group(1)) >= 100 and g.group(2) == "0", "el resto del escritorio no queda igual que recomponiendo entero: %s" % (str(g.groups()) if g else "no lo dice"))
    if c and g: print("  comprobados %s latidos: %s distintos en la franja del boton, %s en el resto (sin comparar %s)" % (c.group(2), c.group(3), g.group(2), c.group(5)))
ck(all(len(fotos.get(m, b"")) > 1000000 for m in ("FOTO_A", "FOTO_B", "FOTO_C")), "faltan fotos de la pantalla")
if len(fotos) == 3:
    (ab, cab), (bc, cbc) = distintos(fotos["FOTO_A"], fotos["FOTO_B"]), distintos(fotos["FOTO_B"], fotos["FOTO_C"])
    print("  fotos: nuevo/antes %d puntos distintos%s, antes/nuevo %d%s" % (ab, " en %s" % cab if cab else "", bc, " en %s" % cbc if cbc else ""))
    # El reloj de la barra cambia de minuto una vez durante la prueba (dura minuto y medio): una de las dos parejas tiene que ser
    # igual del todo, y en la otra lo unico distinto puede ser la hora (pocos puntos, arriba a la derecha, dentro de la barra)
    ck(ab == 0 or bc == 0, "la pantalla no es igual con el camino nuevo y con el de antes en ninguna de las dos parejas (%d y %d puntos)" % (ab, bc))
    for n, c in ((ab, cab), (bc, cbc)):
        ck(n == 0 or (n > 0 and n <= 400 and c[3] < 48 and c[0] > 1500 and c[2] - c[0] < 80), "lo que cambia entre dos fotos no es la hora de la barra: %d puntos en %s" % (n, c))
print("prueba_orbe_1605:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-3500:])
sys.exit(1 if mal else 0)
