#!/usr/bin/env python3
"""SOMA_955_SOMA_VIVA: un SOMA en QEMU que se queda abierto y se usa desde aqui como lo usaria una persona: mover el raton, hacer clic,
arrastrar, escribir y mirar la pantalla, sin volver a arrancar para cada cosa. Para recorrer el sistema al probar un parche.

    python3 tools/soma_viva.py arranca [--iso X] [--disco img] [--cpu C] [--nucleos N] [--memoria 2G] [--cmds "@9000;calculadora"]
    python3 tools/soma_viva.py hace "raton 960 500; clic; espera 500; foto a; escribe hola; tecla ret; arrastra 100 100 400 300"
    python3 tools/soma_viva.py pendrive CARPETA pen.img     un pendrive de SOMA con esos archivos en Mi unidad (arranca --pendrive pen.img)
    python3 tools/soma_viva.py serie [N]        las ultimas N lineas de la consola serie
    python3 tools/soma_viva.py mono [--semilla 1] [--segundos 200]      un mono: clics, teclas, arrastres y aplicaciones al azar, vigilando fallos
    python3 tools/soma_viva.py suelta | conecta | boton        quitar y volver a poner el pendrive; el boton de encendido
    python3 tools/soma_viva.py para

Pasos de `hace` (separados por ;):
  raton X Y           lleva el puntero alli (en pasos, como una mano)       clic [X Y]   doble [X Y]   derecho [X Y]
  arrastra X0 Y0 X1 Y1 [ms]   pulsa, mueve y suelta                          rueda N (positivo: hacia abajo)
  baja | sube         pulsar o soltar el boton izquierdo, para fotos a medio arrastrar
  escribe TEXTO       con el teclado espanol (tambien tildes y enes)         tecla NOMBRE (de QEMU: ret, esc, ctrl-s, alt-f4, meta_l...)
  espera MS           foto NOMBRE [X Y W H]   captura (o un recorte) en la carpeta de la sesion, en PNG

Las capturas necesitan Pillow. El puntero es un raton PS/2 relativo: al empezar se lleva a la esquina y desde ahi se sabe donde esta. Estado en $SOMA_VIVA
(por defecto /tmp/soma_viva): qmp.sock, serie.txt, pos.json y las capturas."""
import argparse, json, os, random, re, signal, socket, subprocess, sys, time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
D = Path(os.environ.get("SOMA_VIVA", "/tmp/soma_viva"))
ES = {" ": "spc", ".": "dot", ",": "comma", "-": "slash", "\n": "ret", "/": "shift-7", ":": "shift-dot", ";": "shift-comma", "_": "shift-slash",
      "=": "shift-0", "(": "shift-8", ")": "shift-9", '"': "shift-2", "!": "shift-1", "?": "shift-minus", "'": "minus", "+": "bracket_right",
      "*": "shift-bracket_right", "%": "shift-5", "&": "shift-6", "@": "alt_r-2", "#": "alt_r-3", "\t": "tab", "\u00f1": "semicolon", "\u00d1": "shift-semicolon", "\u00bf": "shift-equal", "\u00a1": "equal", "|": "alt_r-1", "$": "shift-4", "<": "less", ">": "shift-less",
      "[": "alt_r-bracket_left", "]": "alt_r-bracket_right", "{": "alt_r-apostrophe", "}": "alt_r-backslash", "\\": "alt_r-grave_accent"}      # SOMA_1099: para escribir codigo (con "teclado es")
TILDE = dict(zip("\u00e1\u00e9\u00ed\u00f3\u00fa\u00c1\u00c9\u00cd\u00d3\u00da", "aeiouAEIOU"))      # con la tecla de la tilde delante
APPS = """textos hoja presentaciones notas paint archivos imagenes musica montaje calculadora agenda contactos noticias correo navegador terminal
discos red ssh consolas monitor ajustes memoria agentes partituras modelado compresor descargas captura grabadora camara programador pdf wikipedia
youtube vpn minero""".split()
TECLAS = """ret esc tab spc up down left right pgup pgdn home end delete backspace f1 f5 ctrl-a ctrl-c ctrl-v ctrl-x ctrl-z ctrl-y ctrl-s ctrl-f ctrl-n
ctrl-o alt-tab alt-f4 meta_l shift-tab""".split()
MAL = re.compile(r".*(?:PANIC|RESCATE|Ningun hilo cedio|desbordamiento de pila).*")


class QMP:
    def __init__(self):
        self.s = socket.socket(socket.AF_UNIX); self.s.connect(str(D / "qmp.sock")); self.f = self.s.makefile("rw")
        self.f.readline(); self.pide("qmp_capabilities")
    def pide(self, orden, **a):
        self.f.write(json.dumps({"execute": orden, "arguments": a}) + "\n"); self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if "return" in r: return r["return"]
            if "error" in r: raise RuntimeError(r["error"]["desc"])
    def eventos(self, ev): self.pide("input-send-event", events=ev)


def tecla_ev(q, combo, bajo=True, alto=True):
    ks = [{"type": "qcode", "data": k} for k in combo.split("-")]
    if bajo:
        for k in ks: q.eventos([{"type": "key", "data": {"down": True, "key": k}}]); time.sleep(0.012)
    if alto:
        for k in reversed(ks): q.eventos([{"type": "key", "data": {"down": False, "key": k}}]); time.sleep(0.012)


class Sesion:
    def __init__(self):
        self.q = QMP(); p = D / "pos.json"
        self.pos = json.loads(p.read_text()) if p.exists() else None
        if self.pos is None: self.casa()
    def guarda(self): (D / "pos.json").write_text(json.dumps(self.pos))
    def rel(self, dx, dy):
        ev = [{"type": "rel", "data": {"axis": a, "value": v}} for a, v in (("x", dx), ("y", dy)) if v]
        if ev: self.q.eventos(ev)
    def casa(self):
        for _ in range(60): self.rel(-100, -100); time.sleep(0.008)
        time.sleep(0.2); self.pos = [0, 0]; self.guarda()
    def raton(self, x, y, ms=0):
        dx, dy = x - self.pos[0], y - self.pos[1]
        n = max(1, (max(abs(dx), abs(dy)) + 39) // 40)
        if ms: n = max(n, ms // 16)
        hx = hy = 0
        for i in range(1, n + 1):
            tx, ty = dx * i // n if dx >= 0 else -(-dx * i // n), dy * i // n if dy >= 0 else -(-dy * i // n)
            self.rel(tx - hx, ty - hy); hx, hy = tx, ty
            time.sleep(max(0.016, ms / 1000 / n if ms else 0.016))
        self.pos = [x, y]; self.guarda(); time.sleep(0.05)
    def boton(self, abajo, cual="left"): self.q.eventos([{"type": "btn", "data": {"down": abajo, "button": cual}}])
    def clic(self, cual="left"): self.boton(True, cual); time.sleep(0.06); self.boton(False, cual); time.sleep(0.06)
    def foto(self, nombre, recorte=None):
        ppm = D / (nombre + ".ppm"); self.q.pide("screendump", filename=str(ppm))
        from PIL import Image
        im = Image.open(ppm).convert("RGB")
        if recorte: x, y, w, h = recorte; im = im.crop((x, y, x + w, y + h))
        im.save(D / (nombre + ".png"), compress_level=1); ppm.unlink()
    def hace(self, guion):
        for paso in guion.split(";"):
            paso = paso.strip(" ") if not paso.lstrip().startswith("escribe ") else paso.lstrip()
            if not paso: continue
            k, _, v = paso.partition(" "); n = [int(z) for z in v.split() if z.lstrip("-").isdigit()] if k != "escribe" else []
            if k == "raton": self.raton(*n[:3])
            elif k in ("clic", "doble", "derecho"):
                if len(n) >= 2: self.raton(n[0], n[1])
                self.clic("right" if k == "derecho" else "left")
                if k == "doble": self.clic()
            elif k == "arrastra":
                self.raton(n[0], n[1]); self.boton(True); time.sleep(0.1); self.raton(n[2], n[3], n[4] if len(n) > 4 else 400); time.sleep(0.15); self.boton(False); time.sleep(0.1)
            elif k == "baja": self.boton(True)
            elif k == "sube": self.boton(False)
            elif k == "rueda":
                for _ in range(abs(n[0])): self.clic("wheel-down" if n[0] > 0 else "wheel-up")
            elif k == "escribe":
                for c in v.replace("\\n", "\n"):
                    if c in TILDE: tecla_ev(self.q, "apostrophe"); time.sleep(0.02); c = TILDE[c]
                    t = ES.get(c) or (("shift-" + c.lower()) if c.isupper() else c)
                    tecla_ev(self.q, t); time.sleep(0.02)
            elif k == "tecla": tecla_ev(self.q, v.strip())
            elif k == "espera": time.sleep(n[0] / 1000)
            elif k == "foto": self.foto(v.split()[0], n[-4:] if len(n) >= 4 else None)
            else: raise SystemExit("no conozco el paso: " + paso)


def serie():
    p = D / "serie.txt"
    return p.read_bytes().decode("utf-8", "replace") if p.exists() else ""


def para():
    p = D / "pid"
    if p.exists():
        try: os.kill(int(p.read_text()), signal.SIGKILL)
        except OSError: pass
        p.unlink()


def mono(semilla, segundos):
    """usa SOMA al azar. Con la misma semilla hace lo mismo (los tiempos no); si algo falla, dice las ultimas acciones"""
    r = random.Random(semilla); fin = time.time() + segundos; s = Sesion(); hist = []; n = 0; base = len(MAL.findall(serie()))
    while time.time() < fin:
        k = r.random(); x, y, x2, y2 = r.randrange(4, 1916), r.randrange(4, 1076), r.randrange(4, 1916), r.randrange(4, 1076)
        if k < .12: g = "tecla meta_l; espera 350; escribe %s; espera 350; tecla ret; espera 700" % r.choice(APPS)
        elif k < .45: g = "raton %d %d; %s" % (x, y, r.choice(["clic", "clic", "clic", "doble", "derecho"]))
        elif k < .60: g = "raton %d %d; baja; raton %d %d %d; sube" % (x, y, x2, y2, r.randrange(60, 500))
        elif k < .68: g = "raton %d %d; rueda %d" % (x, y, r.choice([-4, -2, 2, 4]))
        elif k < .88: g = "; ".join("tecla " + r.choice(TECLAS) for _ in range(r.randrange(1, 5)))
        else: g = "escribe " + "".join(r.choice("abcdefghi 0123456789.,") for _ in range(r.randrange(1, 20)))
        hist.append(g)
        try: s.hace(g)
        except (OSError, ValueError) as e: print("mono: QEMU se ha cerrado (%s) tras:\n  " % e + "\n  ".join(hist[-18:])); return 1
        n += 1
        if n % 15 == 0 and len(MAL.findall(serie())) > base: break
    m = MAL.findall(serie())[base:]
    print(f"mono (semilla {semilla}): {n} acciones, {len(m)} fallos")
    if m: print("\n".join(m[:6]) + "\nultimas acciones:\n  " + "\n  ".join(hist[-18:]))
    return 1 if m else 0


def llave(que):
    q = QMP()
    if que == "boton": q.pide("system_powerdown"); return 0
    if que == "suelta": q.pide("device_del", id=(D / "llave").read_text()); return 0
    n = "llave%d" % int(time.time()); img = (D / "pendrive").read_text()
    q.pide("human-monitor-command", **{"command-line": f"drive_add 0 if=none,id=d{n},file={img},format=raw"})
    q.pide("device_add", driver="usb-storage", bus="x.0", drive="d" + n, id=n); (D / "llave").write_text(n); return 0


def pendrive(carpeta, img):
    """una imagen de pendrive de SOMA (tools/soma_disco.py) con el contenido de carpeta en Mi unidad (exFAT)"""
    sys.path.insert(0, str(RAIZ / "tools")); import soma_disco as sd
    with open(img, "wb") as f: f.truncate(sd.IMAGEN_SECT * 512)
    with open(img, "r+b") as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b"E" * 1000, b"", b"\n" * 1024, log=lambda *x: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i["parts"][3].lba, i["parts"][3].n)
        for r in sorted(Path(carpeta).rglob("*")):
            d = "/" + str(r.relative_to(carpeta))
            if r.is_dir(): u.mkdirs(d)
            else: u.escribir(d, r.read_bytes())
    print("pendrive:", img); return 0


def arranca(a):
    para(); D.mkdir(parents=True, exist_ok=True)
    for f in ("qmp.sock", "serie.txt", "pos.json"): (D / f).unlink(missing_ok=True)
    disco = Path(a.disco) if a.disco else D / "hdd.img"
    if not a.disco and not a.sigue and not a.pendrive:
        with open(disco, "wb") as f: f.truncate(512 << 20)
        subprocess.run([sys.executable, str(RAIZ / "tools/bigfs.py"), str(disco), "--offset-lba", "16384", "format"], check=True, stdout=subprocess.DEVNULL)
    (D / "cmds.txt").write_text(a.cmds); (D / "llave").write_text("llave"); (D / "pendrive").write_text(str(a.pendrive or ""))
    q = ["qemu-system-x86_64", "-machine", "q35", "-accel", "kvm", "-accel", "tcg", "-m", a.memoria, "-smp", str(a.nucleos), "-cpu", a.cpu, "-cdrom", a.iso, "-boot", "d", "-no-reboot",
         "-vga", "none", "-device", "VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16",
         "-netdev", a.netdev + ",id=n0" if a.netdev else "user,id=n0" + (",net=" + a.red if a.red else ""), "-device", "virtio-net-pci,netdev=n0", "-fw_cfg", "name=opt/soma/sin_asistente,string=1",
         "-fw_cfg", f"name=opt/soma/cmds,file={D / 'cmds.txt'}", "-serial", f"file:{D / 'serie.txt'}", "-display", "none",
         "-qmp", f"unix:{D / 'qmp.sock'},server,nowait"] + (["-drive", f"file={disco},format=raw,if=virtio"] if not a.pendrive else []) + (["-device", "qemu-xhci,id=x", "-drive", f"if=none,id=pen,file={a.pendrive},format=raw", "-device", "usb-storage,bus=x.0,drive=pen,id=llave"] if a.pendrive else []) + a.extra.split()
    p = subprocess.Popen(q, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=open(D / "qemu.err", "w"), start_new_session=True)
    (D / "pid").write_text(str(p.pid)); t0 = time.time()
    n = sum(1 for c in a.cmds.split(";") if c.strip() and not c.strip().startswith("@")) if a.tras < 0 else a.tras
    while time.time() - t0 < 240 and p.poll() is None:
        s = serie()
        if "SOMA ready" in s and s.count("[CMD-FIN]") >= n: break
        time.sleep(0.2)
    print("listo en %.0f s" % (time.time() - t0) if p.poll() is None else "QEMU ha terminado: " + (D / "qemu.err").read_text()[-500:])
    return 0 if p.poll() is None else 1


def main():
    ap = argparse.ArgumentParser(); sp = ap.add_subparsers(dest="que", required=True)
    s = sp.add_parser("arranca"); s.add_argument("--netdev", help="otra red de QEMU, p. ej. dgram,... para ponerle distancia (SOMA_1101)"); s.add_argument("--iso", default=str(RAIZ / "build/soma.iso")); s.add_argument("--disco"); s.add_argument("--sigue", action="store_true", help="con el disco de la vez anterior")
    s.add_argument("--cpu", default="qemu64,vendor=GenuineIntel"); s.add_argument("--nucleos", type=int, default=2); s.add_argument("--memoria", default="2G"); s.add_argument("--red", default="", help="red de QEMU: 10.0.3.0/24 para que el navegador use su TLS y no la pasarela")
    s.add_argument("--cmds", default="@6000;echo listo"); s.add_argument("--extra", default=""); s.add_argument("--tras", type=int, default=-1, metavar="N", help="listo tras N ordenes de --cmds (por defecto, todas)"); s.add_argument("--pendrive")
    s = sp.add_parser("pendrive"); s.add_argument("carpeta"); s.add_argument("img")
    s = sp.add_parser("hace"); s.add_argument("guion"); s = sp.add_parser("serie"); s.add_argument("n", nargs="?", type=int, default=30); sp.add_parser("para")
    s = sp.add_parser("mono"); s.add_argument("--semilla", type=int, default=1); s.add_argument("--segundos", type=float, default=200)
    for x in ("suelta", "conecta", "boton"): sp.add_parser(x)
    a = ap.parse_args()
    if a.que == "arranca": return arranca(a)
    if a.que == "pendrive": return pendrive(a.carpeta, a.img)
    if a.que == "mono": return mono(a.semilla, a.segundos)
    if a.que in ("suelta", "conecta", "boton"): return llave(a.que)
    if a.que == "hace": Sesion().hace(a.guion); return 0
    if a.que == "serie": print("\n".join(serie().split("\n")[-a.n:])); return 0
    para(); return 0


if __name__ == "__main__": sys.exit(main())
