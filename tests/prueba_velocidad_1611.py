#!/usr/bin/env python3
"""SOMA_1611_BANCO_PORTATIL: en QEMU, el raton del banco va en puntos de pantalla: con la velocidad del puntero al 100, al 150 y al 60 %,
una ventana llevada a un sitio acaba en ese sitio (en el T480s, con la velocidad cambiada, el banco no llegaba a agarrarla).
    make ARCH=x86_64 && python3 tests/prueba_velocidad_1611.py
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda un minuto."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
VEL, SITIOS = (100, 150, 60), ((300, 200), (900, 100))
ORDENES = ["@9000"]
for v in VEL:
    ORDENES += ["escritorio raton velocidad %d" % v, "calculadora", "@2500", "archivos", "@2500"]
    ORDENES += ["escritorio banco lleva %d %d" % s for s in SITIOS] + ["cerrar todo", "@9500"]
ORDENES += ["echo VELOCIDAD_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_vel1611_") as td:
    disco, log, cf = os.path.join(td, "hdd.img"), os.path.join(td, "serie.log"), os.path.join(td, "cmds.txt")
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log,
                          "-vga", "std", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + 300
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            if "\nVELOCIDAD_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(1)
    finally:
        p.kill(); p.wait()
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\nVELOCIDAD_FIN\n" in t, "las ordenes no acabaron")
trozos = re.split(r"escritorio: velocidad del puntero (\d+) %", t)
ck([int(x) for x in trozos[1::2]] == list(VEL), "velocidades: %s" % trozos[1::2])
for v, b in zip(trozos[1::2], trozos[2::2]):
    q = [(int(x), int(y)) for x, y in re.findall(r"queda en (-?\d+),(-?\d+) ", b)]
    for s in SITIOS: ck(s in q, "con la velocidad al %s %% la ventana no queda en %s: %s" % (v, s, q))
    ck(q and all(x in SITIOS for x in q), "con la velocidad al %s %% queda donde no toca: %s" % (v, q))
print("prueba_velocidad_1611:", "bien" if not mal else "%d fallos" % mal); sys.exit(1 if mal else 0)
