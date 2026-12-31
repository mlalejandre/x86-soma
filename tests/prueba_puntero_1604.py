#!/usr/bin/env python3
"""SOMA_1604_PUNTERO: en QEMU, el puntero por hardware de virtio-gpu.
Dos arranques con las mismas ordenes y el mismo reloj: con la tarjeta de siempre (-vga std, la referencia, donde el puntero lo pinta
SOMA) y con virtio-gpu-pci sin VGA. En el segundo:
  - `pantalla controlador` dice que el puntero lo lleva el controlador;
  - en la foto de la pantalla de QEMU (que no incluye el puntero del anfitrion) NO esta el puntero: es igual que la de referencia salvo
    en el hueco del puntero, y la memoria de la pantalla es el bufer de dibujo entero (`pantalla cambio comprueba` da 0);
  - la forma que QEMU ha recibido (se lee como la veria un cliente VNC, con su alfa), mezclada sobre esa foto sin puntero, da punto a
    punto (con 3 tonos de margen por el redondeo) el puntero que SOMA pinta en la referencia;
  - QEMU no se queja de ninguna orden (-d guest_errors);
  - con `pantalla puntero off` vuelve a pintarlo SOMA y la foto es IGUAL que la de referencia; con `on`, vuelve el del controlador;
  - `escritorio banco` entero (el puntero dando vueltas, arrastrando) con el puntero por hardware: cuenta movimientos y acaba bien.
    make ARCH=x86_64 && python3 tests/prueba_puntero_1604.py [archivo donde dejar el registro]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos cuatro minutos."""
import json, os, re, shutil, socket, struct, subprocess, sys, tempfile, time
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

def puntero_vnc(camino):
    """La forma del puntero que QEMU tiene, como se la da a un cliente VNC que la pide (RFB 3.8; con alfa, pseudocodificacion -314, y si
    no la da, sin el, -239). Devuelve (ancho, alto, punta_x, punta_y, {(x, y): (r, g, b, alfa o None)} de los puntos no transparentes)."""
    s = socket.socket(socket.AF_UNIX); s.settimeout(8); s.connect(camino)
    def lee(n):
        b = b""
        while len(b) < n:
            c = s.recv(n - len(b))
            if not c: raise EOFError
            b += c
        return b
    try:
        lee(12); s.sendall(b"RFB 003.008\n")
        lee(lee(1)[0]); s.sendall(b"\x01")
        if struct.unpack(">I", lee(4))[0] != 0: return None
        s.sendall(b"\x01")
        ini = lee(24); bpp = ini[4] // 8; rs, gs, bs = ini[14], ini[15], ini[16]; lee(struct.unpack(">I", ini[20:24])[0])
        s.sendall(struct.pack(">BBHiii", 2, 0, 3, 0, -314, -239))
        s.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, 8, 8))
        for _ in range(40):
            tipo = lee(1)[0]
            if tipo != 0: return None
            lee(1)
            for _ in range(struct.unpack(">H", lee(2))[0]):
                x, y, w, h, cod = struct.unpack(">HHHHi", lee(12))
                if cod == 0: lee(w * h * bpp); continue
                pts = {}
                if cod == -314:                                        # con alfa: los puntos tal cual los tiene QEMU (B, G, R, A)
                    if struct.unpack(">i", lee(4))[0] != 0: return None
                    px = lee(w * h * 4)
                    for j in range(h):
                        for i in range(w):
                            b_, g_, r_, a_ = px[(j * w + i) * 4:(j * w + i) * 4 + 4]
                            if a_: pts[(i, j)] = (r_, g_, b_, a_)
                    return w, h, x, y, pts
                if cod != -239: return None
                px = lee(w * h * bpp); mk = lee(((w + 7) // 8) * h)
                for j in range(h):
                    for i in range(w):
                        if mk[j * ((w + 7) // 8) + i // 8] & (0x80 >> (i % 8)):
                            v = int.from_bytes(px[(j * w + i) * bpp:(j * w + i + 1) * bpp], "big" if ini[6] else "little")
                            pts[(i, j)] = ((v >> rs) & 255, (v >> gs) & 255, (v >> bs) & 255, None)
                return w, h, x, y, pts
    except (EOFError, OSError):
        return None
    finally:
        s.close()

FIN = "PUNTERO_PRUEBA_FIN"
COMUN = ["@9000", "pantalla controlador", "calculadora", "@3000", "terminal", "@3000", "pantalla cambio comprueba", "echo FOTO_A", "@7000",
         "pantalla puntero off", "@1500", "pantalla cambio comprueba", "echo FOTO_B", "@7000", "pantalla puntero on", "@1500", "pantalla rastro", "pantalla controlador"]
BANCO = ["cerrar todo", "@2500", "escritorio banco"] + ["@5000", "pantalla cambio comprueba"] * 21 + ["escritorio banco estado", "pantalla controlador"]

def arranca(td, nombre, ordenes, pantalla):
    disco, log, cf, mon, vnc, err = (os.path.join(td, nombre + e) for e in (".img", ".log", ".cmds", ".qmp", ".vnc", ".err"))
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ordenes + ["echo " + FIN]) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-rtc", "base=2026-01-01T10:00:00", "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
                          "-serial", "file:%s" % log, "-qmp", "unix:%s,server=on,wait=off" % mon, "-display", "none", "-vnc", "unix:%s" % vnc,
                          "-d", "guest_errors", "-D", err] + list(pantalla), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, fotos, forma = "", {}, None
    try:
        tope = time.time() + 420
        while time.time() < tope and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            for m in ("FOTO_A", "FOTO_B"):
                if m not in fotos and "\n" + m + "\n" in t:
                    time.sleep(2.5)
                    f = os.path.join(td, nombre + "_" + m + ".ppm")
                    qmp(mon, "screendump", {"filename": f})
                    fotos[m] = open(f, "rb").read() if os.path.exists(f) else b""
                    if m == "FOTO_A": forma = puntero_vnc(vnc)
            if "\n" + FIN + "\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.5)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
    quejas = open(err, encoding="utf-8", errors="replace").read() if os.path.exists(err) else ""
    return t, fotos, forma, quejas

def puntos(d):
    c = d.split(b"\n", 3)
    if len(c) != 4 or c[0] != b"P6": return None
    w, h = (int(v) for v in c[1].split())
    return w, h, c[3]
LOGO = (0, 0, 64, 48)                                                 # el logotipo de la barra gira siempre: esa esquina no se compara
def distintos(a, b):
    """los puntos (x, y) en que difieren dos fotos; None si no se pueden comparar"""
    x, y = puntos(a), puntos(b)
    if not x or not y or x[:2] != y[:2]: return None
    w, r = x[0], []
    for f in range(x[1]):
        u, v = x[2][f * 3 * w:(f + 1) * 3 * w], y[2][f * 3 * w:(f + 1) * 3 * w]
        if u == v: continue
        r += [(i, f) for i in range(w) if u[3 * i:3 * i + 3] != v[3 * i:3 * i + 3] and not (LOGO[0] <= i < LOGO[2] and LOGO[1] <= f < LOGO[3])]
    return r
def bloques(t, orden):
    return [m.group(1) for m in re.finditer(r"\[CMD\] " + re.escape(orden) + r"\n(.*?)\[CMD-FIN\]", t, re.S)]

mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)

with tempfile.TemporaryDirectory(prefix="soma_puntero1604_") as td:
    rt, rf, rforma, _ = arranca(td, "std", COMUN, ("-vga", "std"))
    t, f, forma, quejas = arranca(td, "gpu", COMUN + BANCO, ("-vga", "none", "-device", "virtio-gpu-pci"))
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write("======== -vga std ========\n" + rt + "\n======== virtio-gpu-pci ========\n" + t + "\n======== quejas de QEMU ========\n" + quejas)

ck("\n" + FIN + "\n" in rt and all(len(rf.get(m, b"")) > 1000000 for m in ("FOTO_A", "FOTO_B")), "la referencia (-vga std) no acaba o no da fotos")
ck("puntero por hardware: no" in rt, "la referencia dice tener puntero por hardware")
ck(distintos(rf.get("FOTO_A", b""), rf.get("FOTO_B", b"")) == [], "en la referencia, apagar un puntero por hardware que no hay cambia la pantalla")
ck("KERNEL PANIC" not in t and "\n" + FIN + "\n" in t, "virtio-gpu: panico o las ordenes no acabaron")
ctl = [m.groups() for c in bloques(t, "pantalla controlador") for m in [re.search(r"puntero por hardware: si \(virtio-gpu\): ([^;]+); (\d+) movimientos, (\d+) formas, (\d+) veces no pudo", c)] if m]
ck(len(ctl) == 3 and all(c[0] == "en uso" for c in ctl), "pantalla controlador no dice las tres veces que el puntero lo lleva el controlador: %s" % ctl)
if len(ctl) == 3:
    ck(int(ctl[0][1]) > 0 and int(ctl[0][2]) >= 1, "al arrancar no hay movimientos o forma: %s" % (ctl[0],))
    ck(int(ctl[2][1]) > int(ctl[1][1]) + 500, "el banco no mueve el puntero por hardware: %s -> %s" % (ctl[1], ctl[2]))
ck(any("lo pinta SOMA" in c or "apagado" in c for c in bloques(t, "pantalla puntero off")) and any("lo pinta el controlador" in c for c in bloques(t, "pantalla puntero on")), "pantalla puntero off / on no contestan lo que toca")
comp = [m.group(1) for c in bloques(t, "pantalla cambio comprueba") for m in [re.search(r"comprueba: (\d+) puntos distintos", c)] if m]
ck(len(comp) == 23 and all(c == "0" for c in comp), "la memoria de la pantalla no es el bufer de dibujo (%d comprobaciones): %s" % (len(comp), comp))
ck(any("BIEN" in c or "SE OMITE" in c for c in bloques(t, "pantalla rastro")), "pantalla rastro falla con el puntero por hardware")
ck("[BANCO] fin: 7 escenas, quedan 0 ventanas abiertas" in t, "el banco no acaba con el puntero por hardware")
arr = re.findall(r"\[BANCO\] arrastre: la ventana se alejo hasta (\d+) puntos de su sitio y ha acabado a (\d+)", t)
ck(len(arr) == 2 and all(int(a[0]) >= 60 and int(a[1]) <= 2 for a in arr), "el arrastre del banco no va: %s" % arr)
vg = re.findall(r"virtio-gpu: en marcha; .*?(\d+) del puntero, (\d+) rechazadas", t)
ck(len(vg) >= 3 and int(vg[-1][0]) > 500 and vg[-1][1] == "0", "virtio-gpu: sin ordenes del puntero o con ordenes rechazadas: %s" % vg[-1:])
ck("virtio" not in quejas.lower() and "gpu" not in quejas.lower(), "QEMU se queja de alguna orden: %s" % quejas[:400])
# con el puntero apagado, lo pinta SOMA: igual que la referencia
db = distintos(f.get("FOTO_B", b""), rf.get("FOTO_B", b""))
ck(db == [], "con pantalla puntero off la pantalla no es igual que la de referencia (%s puntos)" % (None if db is None else len(db)))
# con el puntero por hardware, la foto es la referencia sin el puntero: lo que cambia es el hueco del puntero y nada mas
da = distintos(f.get("FOTO_A", b""), rf.get("FOTO_A", b""))
ck(da is not None and 30 <= len(da) <= 4096, "la foto con puntero por hardware no difiere de la referencia justo en el puntero (%s puntos)" % (None if da is None else len(da)))
if da:
    x0, y0, x1, y1 = min(p[0] for p in da), min(p[1] for p in da), max(p[0] for p in da), max(p[1] for p in da)
    ck(x1 - x0 < 64 and y1 - y0 < 64, "lo que difiere no cabe en un puntero: %d,%d a %d,%d" % (x0, y0, x1, y1))
    ck(forma is not None, "QEMU no da la forma del puntero (VNC)")
    ck(rforma is None or not rforma[4], "en la referencia QEMU tiene un puntero por hardware")
    if forma:
        w, h, hx, hy, pts = forma
        ck((w, h) == (64, 64) and len(pts) >= 30, "la forma no es de 64x64 o esta vacia: %dx%d, %d puntos" % (w, h, len(pts)))
        if pts:
            # Donde esta la esquina de la forma en la pantalla: se prueba alrededor del hueco. En el sitio bueno, la forma mezclada sobre
            # la foto sin puntero (la de virtio-gpu) da la foto con el puntero que pinta SOMA (la de referencia), y el hueco queda dentro
            rw, rh, rp = puntos(rf["FOTO_A"]); _, _, sp = puntos(f["FOTO_A"])
            hueco = set(da); con_alfa = all(c[3] is not None for c in pts.values())
            def fallos_en(tx, ty):
                n = len([1 for (x, y) in hueco if (x - tx, y - ty) not in pts])
                for (i, j), (r_, g_, b_, a_) in pts.items():
                    x, y = tx + i, ty + j
                    if not (0 <= x < rw and 0 <= y < rh): n += 1; continue
                    if a_ is None: continue
                    o = (y * rw + x) * 3
                    for k, c in enumerate((r_, g_, b_)):
                        if abs((c * a_ + sp[o + k] * (255 - a_) + 127) // 255 - rp[o + k]) > 3: n += 1; break
                return n
            mejor = min(((fallos_en(tx, ty), tx, ty) for tx in range(x0 - 10, x0 + 1) for ty in range(y0 - 10, y0 + 1)), key=lambda v: v[0])
            print("  puntero: %d puntos en la forma (%s), %d en el hueco de la foto; con la esquina en %d,%d fallan %d; punta en %d,%d" %
                  (len(pts), "con alfa" if con_alfa else "sin alfa: solo se compara el sitio", len(hueco), mejor[1], mejor[2], mejor[0], hx, hy))
            ck(mejor[0] == 0, "la forma del controlador, puesta sobre la pantalla, no da el puntero que pinta SOMA (%d puntos fallan)" % mejor[0])
            ck(con_alfa, "QEMU no da la forma con su alfa: los colores no se han podido comparar")
            ck((mejor[1] + hx, mejor[2] + hy) == (rw // 2, rh // 2), "la punta no esta en el centro de la pantalla, donde SOMA deja el puntero al arrancar: %d,%d" % (mejor[1] + hx, mejor[2] + hy))
print("prueba_puntero_1604:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-3000:])
sys.exit(1 if mal else 0)
