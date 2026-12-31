#!/usr/bin/env python3
"""SOMA_1602_CAMBIO_BUFER: en QEMU, el cambio de bufer de la tarjeta Bochs de principio a fin.
  - el arranque lo ofrece, `pantalla controlador` lo da por usado y cuenta cuadros;
  - lo que QEMU ensena (foto de su pantalla) es IGUAL punto a punto con el cambio y sin el;
  - con ventanas, arrastres y transparencias (las escenas de `escritorio banco`) la memoria que se ve es siempre el bufer de dibujo
    (`pantalla cambio comprueba` da 0 treinta veces por el camino), y tambien tras pasar por la escala de Ajustes y volver;
  - `pantalla cambio off` lo deja y `on` lo recupera; con el interruptor del arranque (soma.cambio=off; aqui su igual de QEMU, opt/soma/sin_cambio) ni se ofrece.
    make ARCH=x86_64 && python3 tests/prueba_cambio_1602.py [archivo donde dejar el registro [carpeta donde dejar las fotos]]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos cinco minutos."""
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

def arranca(td, nombre, ordenes, fin, fotos=(), extra=()):
    """Arranca SOMA con esas ordenes; al ver cada marca de `fotos` en la serie, espera y saca una foto de la pantalla de QEMU."""
    disco, log, cf, mon = (os.path.join(td, nombre + e) for e in (".img", ".log", ".cmds", ".qmp"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ordenes) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log,
                          "-qmp", "unix:%s,server=on,wait=off" % mon, "-vga", "std", "-display", "none"] + list(extra),
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, hechas = "", {}
    try:
        tope = time.time() + 900
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in fotos:
                if m not in hechas and "\n" + m + "\n" in t:
                    time.sleep(2.5)
                    f = os.path.join(td, nombre + "_" + m + ".ppm")
                    qmp(mon, "screendump", {"filename": f})
                    hechas[m] = open(f, "rb").read() if os.path.exists(f) else b""
            if "\n" + fin + "\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.5)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
    return t, hechas

AVISO = (600, 940, 1320, 1040)                                         # SOMA_1614: el aviso de "Medida acabada" del banco (1608), que sigue en las tres ultimas fotos: su borde suavizado se repinta sobre si mismo
LOGO = (0, 0, 64, 48)                                                 # el logotipo de la barra gira siempre: esa esquina no se compara
def distintos(a, b):
    """puntos distintos entre dos fotos PPM (P6) del mismo tamano, sin contar la esquina del logotipo; -1 si no se pueden comparar"""
    def cuerpo(d):
        c = d.split(b"\n", 3)
        return (c[1], c[3]) if len(c) == 4 and c[0] == b"P6" else None
    x, y = cuerpo(a), cuerpo(b)
    if not x or not y or x[0] != y[0] or len(x[1]) != len(y[1]): return -1
    w = int(x[0].split()[0]); n = 0
    for f in range(len(x[1]) // (3 * w)):
        u, v = x[1][f * 3 * w:(f + 1) * 3 * w], y[1][f * 3 * w:(f + 1) * 3 * w]
        if u == v: continue
        for i in range(w):
            if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3] and not any(z[0] <= i < z[2] and z[1] <= f < z[3] for z in (LOGO, AVISO)): n += 1
    return n

def bloques(t, orden):
    """lo que contesto cada vez esa orden (la serie lo trae dos veces: lo que se imprime y la respuesta)"""
    return [m.group(1) for m in re.finditer(r"\[CMD\] " + re.escape(orden) + r"\n(.*?)\[CMD-FIN\]", t, re.S)]

COMPRUEBA = ["pantalla cambio comprueba"]
ORDENES = (["@9000", "pantalla controlador", "calculadora", "@3000", "terminal", "@3000"] + COMPRUEBA +
           ["echo FOTO_A", "@7000", "pantalla cambio off", "@1500", "pantalla rastro", "@1000"] + COMPRUEBA + ["echo FOTO_B", "@7000", "pantalla cambio on", "@1500"] + COMPRUEBA +
           ["echo FOTO_C", "@7000", "pantalla controlador", "cerrar todo", "@2500", "escritorio banco"] +
           (["@4000"] + COMPRUEBA) * 26 +
           ["escritorio banco estado", "escritorio tamano 1280x720", "@4000", "pantalla controlador", "escritorio tamano 1920x1080", "@4000"] + COMPRUEBA +
           ["echo FOTO_D", "@7000", "pantalla cambio off", "@1500", "pantalla rastro", "@1000"] + COMPRUEBA + ["echo FOTO_E", "@7000", "pantalla cambio on", "@1500",
            "echo FOTO_F", "@7000", "pantalla controlador", "echo CAMBIO_PRUEBA_FIN"])
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)

with tempfile.TemporaryDirectory(prefix="soma_cambio1602_") as td:
    t, fotos = arranca(td, "uno", ORDENES, "CAMBIO_PRUEBA_FIN", fotos=("FOTO_A", "FOTO_B", "FOTO_C", "FOTO_D", "FOTO_E", "FOTO_F"))
    t2, _ = arranca(td, "dos", ["@9000", "pantalla controlador", "pantalla cambio on", "pantalla cambio", "echo CAMBIO_PRUEBA_FIN"], "CAMBIO_PRUEBA_FIN",
                    extra=("-fw_cfg", "name=opt/soma/sin_cambio,string=1"))
if len(sys.argv) > 2:                                                 # las fotos, para mirarlas
    os.makedirs(sys.argv[2], exist_ok=True)
    for m, d in fotos.items(): open(os.path.join(sys.argv[2], m + ".ppm"), "wb").write(d)
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t + "\n======== segundo arranque (sin cambio de bufer) ========\n" + t2)

ck("KERNEL PANIC" not in t and "KERNEL PANIC" not in t2, "panico")
ck("\nCAMBIO_PRUEBA_FIN\n" in t, "las ordenes no acabaron")
ck("Pantalla: cambio de bufer disponible (tarjeta Bochs" in t, "el arranque no lo ofrece")
ctl = [m.groups() for bl in bloques(t, "pantalla controlador") for m in [re.search(r"cambio de bufer: si \(tarjeta Bochs[^)]*\): ([^;]+); (\d+) cuadros cambiados, (\d+) directos", bl)] if m]
ck(len(ctl) == 4, "pantalla controlador no dice el cambio de bufer las cuatro veces (%d)" % len(ctl))
if len(ctl) == 4:
    ck(ctl[0][0] == "en uso" and int(ctl[0][1]) > 0 and ctl[0][2] == "0", "al arrancar no esta en uso: %s" % (ctl[0],))
    ck(ctl[1][0] == "en uso" and int(ctl[1][1]) > int(ctl[0][1]) and int(ctl[1][2]) > 0, "tras off y on no cuenta cuadros de las dos clases: %s" % (ctl[1],))
    ck(ctl[2][0].startswith("en espera") and int(ctl[2][1]) > int(ctl[1][1]) + 200 and int(ctl[2][2]) > int(ctl[1][2]), "con la escala de Ajustes no pasa a volcar en la que se ve, o el banco no conto cuadros: %s" % (ctl[2],))
    ck(ctl[3][0] == "en uso" and int(ctl[3][1]) > int(ctl[2][1]), "al volver a 1920x1080 no vuelve a usarse: %s" % (ctl[3],))
bl0 = (bloques(t, "pantalla controlador") or [""])[0]
ck("volcar zonas por CPU: si" in bl0 and "puntero por hardware: no" in bl0 and "Bochs VBE (BGA), 1920x1080" in bl0, "pantalla controlador no da el controlador y la lista de capacidades")
ck(any("pantalla cambio: apagado" in x for x in bloques(t, "pantalla cambio off")) and any("pantalla cambio: en uso" in x for x in bloques(t, "pantalla cambio on")), "pantalla cambio off / on no contestan")
ck(any("BIEN: sin rastro" in x for x in bloques(t, "pantalla rastro")), "pantalla rastro (el rescate del puntero) no da bien sin cambio de bufer")
comp = [m.groups() for bl in bloques(t, "pantalla cambio comprueba") for m in [re.search(r"pantalla cambio comprueba: (\d+) puntos distintos \((con|sin) cambio de bufer\)", bl)] if m]
ck(len(comp) == 31, "faltan comprobaciones (%d de 31)" % len(comp))
ck(all(c[0] == "0" for c in comp), "la memoria que se ve no es el bufer de dibujo: %s" % [c[0] for c in comp])
ck([i for i, c in enumerate(comp) if c[1] == "sin"] == [1, 30], "las comprobaciones sin cambio de bufer no son la segunda y la ultima: %s" % [c[1] for c in comp])
ck("[BANCO] fin: 7 escenas, quedan 0 ventanas abiertas" in t, "el banco no acaba con el cambio de bufer puesto")
arr = re.findall(r"\[BANCO\] arrastre: la ventana se alejo hasta (\d+) puntos de su sitio y ha acabado a (\d+)", t)
ck(len(arr) == 2 and all(int(a[0]) >= 60 and int(a[1]) <= 2 for a in arr), "el arrastre del banco no va: %s" % arr)
# las fotos: A, C, D y F con el cambio de bufer; B y E sin el. El reloj de la barra puede cambiar de minuto entre dos, no entre las tres.
# A-B-C con dos ventanas abiertas; D-E-F tras el banco y tras pasar por la escala de Ajustes y volver
NOMBRES = ("FOTO_A", "FOTO_B", "FOTO_C", "FOTO_D", "FOTO_E", "FOTO_F")
ck(all(len(fotos.get(m, b"")) > 1000000 for m in NOMBRES), "faltan fotos de la pantalla: %s" % {m: len(v) for m, v in fotos.items()})
if len(fotos) == 6:
    for x, y, z in (NOMBRES[:3], NOMBRES[3:]):
        xy, yz = distintos(fotos[x], fotos[y]), distintos(fotos[y], fotos[z])
        print("  fotos %s/%s/%s: con/sin %d puntos distintos, sin/con %d" % (x[-1], y[-1], z[-1], xy, yz))
        ck(xy == 0 or yz == 0, "lo que ensena QEMU no es igual con el cambio de bufer y sin el (%d y %d puntos)" % (xy, yz))
    ck(len(set(fotos["FOTO_A"][-3000000:])) > 8, "la foto no parece un escritorio")
    ck(distintos(fotos["FOTO_A"], fotos["FOTO_D"]) > 20000, "con dos ventanas y sin ninguna la foto es la misma: no se esta fotografiando el escritorio")
# segundo arranque: con el interruptor no se ofrece y `on` no lo puede encender
ck("\nCAMBIO_PRUEBA_FIN\n" in t2, "segundo arranque: las ordenes no acabaron")
ck("Pantalla: cambio de bufer disponible" not in t2, "con el interruptor del arranque se ofrece igual")
ck("cambio de bufer: no" in t2 and "pantalla cambio: no esta en uso" in t2, "con el interruptor del arranque, pantalla controlador o pantalla cambio no lo dicen")
print("prueba_cambio_1602:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-5000:])
sys.exit(1 if mal else 0)
