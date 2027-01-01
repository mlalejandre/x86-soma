#!/usr/bin/env python3
"""SOMA_1615_TERMINAL_QUIETA: en QEMU, con un raton de verdad moviendose un poco dentro de la ventana de delante, ni la Terminal
ni Ajustes se repintan, y el escritorio no se recompone en cada latido (antes, todo eso, unas 27 veces por segundo).
    make ARCH=x86_64 && python3 tests/prueba_terminal_quieta_1615.py
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda un minuto."""
import json, os, re, shutil, socket, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
class Qmp:
    def __init__(self, ruta):
        self.s = socket.socket(socket.AF_UNIX); self.s.settimeout(20); self.s.connect(ruta); self.f = self.s.makefile("rw"); self.f.readline(); self.pide("qmp_capabilities")
    def pide(self, orden, args=None):
        self.f.write(json.dumps({"execute": orden, "arguments": args or {}}) + "\n"); self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if "return" in r or "error" in r: return r
def eje(a, v): return {"type": "rel", "data": {"axis": a, "value": v}}
def paseo(app, opacidad):
    """(latidos completos, veces que se pinta la ventana, panico) en cinco segundos de raton"""
    o = ["@9000", "calculadora", "@2000", app, "@3000", "escritorio opacidad %d" % opacidad, "escritorio banco lleva 300 200", "@800", "escritorio raton 700 520", "@2500",
         "escritorio medir", "echo YA", "@7000", "escritorio medir", "echo QUIETA_FIN"]
    with tempfile.TemporaryDirectory(prefix="soma_quieta1615_") as td:
        disco, log, cf, mon = (os.path.join(td, e) for e in ("hdd.img", "serie.log", "cmds.txt", "qmp"))
        with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
        with open(cf, "w") as f: f.write("\n".join(o) + "\n")
        p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                              "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log,
                              "-qmp", "unix:%s,server=on,wait=off" % mon, "-vga", "std", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        t, movido = "", 0
        try:
            fin = time.time() + 120
            while time.time() < fin and p.poll() is None:
                t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
                if "\nYA\n" in t and not movido:
                    movido = 1; q = Qmp(mon)
                    for i in range(230): q.pide("input-send-event", {"events": [eje("x", 5 if (i // 8) % 2 == 0 else -5), eje("y", 1 if i % 2 else -1)]}); time.sleep(0.02)
                if "\nQUIETA_FIN\n" in t or "KERNEL PANIC" in t: break
                time.sleep(0.3)
        finally:
            p.kill(); p.wait()
    b = t[t.rfind("Medida del escritorio"):]
    la = re.search(r"latidos: (\d+) completos", b); pinta = re.findall(r"^    \S.*? +(\d+) veces, media", b, re.M); vol = re.search(r"volcar a la pantalla: (\d+) veces", b)
    return int(la.group(1)) if la and "\nQUIETA_FIN\n" in t else -1, sum(int(x) for x in pinta), int(vol.group(1)) if vol else 0
mal = 0
for app, op in (("terminal", 100), ("terminal", 85), ("ajustes", 100)):
    la, pinta, vol = paseo(app, op)
    bien = 0 <= la <= 20 and pinta <= 6 and vol > 280                    # vol: el puntero se ha movido de verdad (quieto son unos 210)
    mal += not bien
    print("  %s%s al %d %%: %d latidos completos, %d pintadas, %d volcados" % ("" if bien else "FALLO: ", app, op, la, pinta, vol))
print("prueba_terminal_quieta_1615:", "bien" if not mal else "%d fallos" % mal); sys.exit(1 if mal else 0)
