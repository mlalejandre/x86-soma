#!/usr/bin/env python3
"""SOMA_1603_VIRTIO_GPU: en QEMU, SOMA llevando la pantalla con su controlador de virtio-gpu.
Tres arranques con las mismas ordenes y el mismo reloj: con la tarjeta de siempre (-vga std, la referencia), con virtio-vga y con
virtio-gpu-pci sin ninguna tarjeta VGA. En los dos ultimos:
  - el arranque encuentra el dispositivo, `pantalla controlador` dice que la salida es de virtio-gpu y cuenta envios, sin ninguna
    orden rechazada;
  - la foto de la pantalla de QEMU es IGUAL punto a punto que la de la tarjeta de siempre (con dos ventanas abiertas);
  - con la escala de Ajustes y al volver, la pantalla sigue al dia (`pantalla cambio comprueba` da 0) y la foto final tambien es igual;
  - el rescate del puntero (`pantalla rastro`) da bien.
Y un cuarto, con virtio-vga y soma.virtiogpu=off (aqui su igual de QEMU, opt/soma/sin_virtiogpu): no se usa y SOMA va por la tarjeta.
    make ARCH=x86_64 && python3 tests/prueba_virtio_gpu_1603.py [archivo donde dejar el registro [carpeta donde dejar las fotos]]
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

FIN = "VGPU_PRUEBA_FIN"
ORDENES = ["@9000", "pantalla controlador", "calculadora", "@3000", "terminal", "@3000", "pantalla cambio comprueba", "echo FOTO_A", "@7000",
           "pantalla rastro", "escritorio tamano 1280x720", "@4000", "pantalla cambio comprueba", "escritorio tamano 1920x1080", "@4000",
           "cerrar todo", "@2500", "pantalla cambio comprueba", "echo FOTO_B", "@7000", "pantalla controlador", "echo " + FIN]

def arranca(td, nombre, pantalla, extra=()):
    disco, log, cf, mon = (os.path.join(td, nombre + e) for e in (".img", ".log", ".cmds", ".qmp"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-rtc", "base=2026-01-01T10:00:00", "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
                          "-serial", "file:%s" % log, "-qmp", "unix:%s,server=on,wait=off" % mon, "-display", "none"] + list(pantalla) + list(extra),
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, fotos = "", {}
    try:
        tope = time.time() + 300
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in ("FOTO_A", "FOTO_B"):
                if m not in fotos and "\n" + m + "\n" in t:
                    time.sleep(2.5)
                    f = os.path.join(td, nombre + "_" + m + ".ppm")
                    qmp(mon, "screendump", {"filename": f})
                    fotos[m] = open(f, "rb").read() if os.path.exists(f) else b""
            if "\n" + FIN + "\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.5)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
    return t, fotos

LOGO = (0, 0, 64, 48)                                                 # el logotipo de la barra gira siempre: esa esquina no se compara
def distintos(a, b):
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
            if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3] and not (LOGO[0] <= i < LOGO[2] and LOGO[1] <= f < LOGO[3]): n += 1
    return n
def bloques(t, orden):
    return [m.group(1) for m in re.finditer(r"\[CMD\] " + re.escape(orden) + r"\n(.*?)\[CMD-FIN\]", t, re.S)]

mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)

# SOMA_1604_PUNTERO: aqui el puntero lo pinta SOMA (opt/soma/sin_puntero, como soma.puntero=off), para comparar la pantalla entera con la
# de referencia; el puntero por hardware tiene su prueba (tests/prueba_puntero_1604.py)
SIN_PUNTERO = ("-fw_cfg", "name=opt/soma/sin_puntero,string=1")
MAQUINAS = (("std", ("-vga", "std"), ()), ("virtio-vga", ("-vga", "none", "-device", "virtio-vga"), SIN_PUNTERO),
            ("virtio-gpu-pci", ("-vga", "none", "-device", "virtio-gpu-pci"), SIN_PUNTERO),
            ("apagado", ("-vga", "none", "-device", "virtio-vga"), ("-fw_cfg", "name=opt/soma/sin_virtiogpu,string=1")))
res = {}
with tempfile.TemporaryDirectory(prefix="soma_vgpu1603_") as td:
    for nombre, pantalla, extra in MAQUINAS: res[nombre] = arranca(td, nombre.replace("-", "_"), pantalla, extra)
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write("".join("\n======== %s ========\n%s" % (n, res[n][0]) for n, _, _ in MAQUINAS))
if len(sys.argv) > 2:
    os.makedirs(sys.argv[2], exist_ok=True)
    for n, (_, fotos) in res.items():
        for m, d in fotos.items(): open(os.path.join(sys.argv[2], n + "_" + m + ".ppm"), "wb").write(d)

ref_t, ref_f = res["std"]
ck("\n" + FIN + "\n" in ref_t and len(ref_f.get("FOTO_A", b"")) > 1000000 and len(ref_f.get("FOTO_B", b"")) > 1000000, "la referencia (-vga std) no acaba o no da fotos")
ck("Pantalla: virtio-gpu" not in ref_t and "Bochs VBE (BGA)" in ref_t, "la referencia no va por la tarjeta Bochs")
ck(distintos(ref_f.get("FOTO_A", b""), ref_f.get("FOTO_B", b"")) > 20000, "las dos fotos de la referencia son iguales: no se esta fotografiando el escritorio")
for nombre in ("virtio-vga", "virtio-gpu-pci"):
    t, f = res[nombre]
    ck("KERNEL PANIC" not in t, nombre + ": panico")
    ck("\n" + FIN + "\n" in t, nombre + ": las ordenes no acabaron")
    ck("Pantalla: virtio-gpu, salida 0 de" in t, nombre + ": el arranque no encuentra virtio-gpu")
    ctl = bloques(t, "pantalla controlador")
    ck(len(ctl) == 2 and all("pantalla controlador: virtio-gpu 2D, 1920x1080" in c and "salida propia con envio por zonas: si (virtio-gpu 2D)" in c and "cambio de bufer: no" in c for c in ctl),
       nombre + ": pantalla controlador no dice que la salida es de virtio-gpu")
    cu = [m.groups() for c in ctl for m in [re.search(r"virtio-gpu: en marcha; imagen 1920x1080, (\d+) ordenes, (\d+) zonas enviadas, (\d+) pantallas enteras, (?:\d+ del puntero, )?(\d+) rechazadas", c)] if m]
    ck(len(cu) == 2 and int(cu[0][1]) > 0 and int(cu[1][1]) > int(cu[0][1]) + 100 and int(cu[1][2]) > 0 and cu[1][3] == "0",
       nombre + ": las cuentas no cuadran (zonas que crecen, pantallas enteras con la escala, ninguna orden rechazada): %s" % cu)
    comp = [m.group(1) for c in bloques(t, "pantalla cambio comprueba") for m in [re.search(r"comprueba: (\d+) puntos distintos", c)] if m]
    ck(comp == ["0", "0", "0"], nombre + ": la memoria de la pantalla no es el bufer de dibujo: %s" % comp)
    ck(any("BIEN: sin rastro" in c for c in bloques(t, "pantalla rastro")), nombre + ": pantalla rastro (el rescate del puntero) no da bien")
    for m in ("FOTO_A", "FOTO_B"):
        d = distintos(f.get(m, b""), ref_f.get(m, b""))
        print("  %s, %s: %d puntos distintos de la tarjeta de siempre" % (nombre, m, d))
        ck(d == 0, "%s, %s: la pantalla no es igual que con la tarjeta de siempre (%d puntos)" % (nombre, m, d))
t, f = res["apagado"]
ck("\n" + FIN + "\n" in t and "Pantalla: virtio-gpu" not in t and "pantalla controlador: Bochs VBE (BGA)" in t, "con el interruptor, se usa igual o SOMA se queda sin pantalla")
print("prueba_virtio_gpu_1603:", "bien" if not mal else "%d fallos" % mal)
if mal: print(res["virtio-gpu-pci"][0][-4000:])
sys.exit(1 if mal else 0)
