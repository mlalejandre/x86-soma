#!/usr/bin/env python3
"""SOMA_1613_RATON_QUIETO: en QEMU, pasear el puntero por dentro de Archivos sin cambiar de fila no repinta la ventana ni recompone el
escritorio (antes, las dos cosas en cada latido), y pasar de un boton a otro si la repinta.
    make ARCH=x86_64 && python3 tests/prueba_raton_quieto_1613.py
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda un minuto."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
ORDENES = ["@9000", "archivos", "@3000", "escritorio banco lleva 300 200", "@800", "escritorio raton 700 520", "@1500", "escritorio medir"]
for i in range(120): ORDENES += ["escritorio raton %d %d" % (700 + (i % 12) * 4, 520 + i % 3), "@50"]
ORDENES += ["escritorio medir", "echo PASEO_FIN", "@1000", "escritorio medir"]
for i in range(20): ORDENES += ["escritorio raton %d 268" % (400 + (i % 7) * 60), "@120"]
ORDENES += ["escritorio medir", "echo RATON_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_raton1613_") as td:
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
            if "\nRATON_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(1)
    finally:
        p.kill(); p.wait()
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\nRATON_FIN\n" in t, "las ordenes no acabaron")
def mide(b):
    b = b[b.rfind("Medida del escritorio"):]
    la, ar = re.search(r"latidos: (\d+) completos", b), re.search(r"Archivos +(\d+) veces", b)
    return int(la.group(1)) if la else -1, int(ar.group(1)) if ar else 0
paseo, resto = (t.split("\nPASEO_FIN\n") + [""])[:2]
la, ar = mide(paseo)
ck(0 <= la <= 20, "paseando dentro de una fila, %d latidos completos" % la)
ck(ar <= 5, "paseando dentro de una fila, Archivos se pinta %d veces" % ar)
la2, ar2 = mide(resto)
ck(ar2 >= 5, "al cambiar de boton tiene que repintarse (%d veces)" % ar2)
print("prueba_raton_quieto_1613: %s (paseo: %d latidos completos, %d pintadas; de boton en boton: %d pintadas)" % ("bien" if not mal else "%d fallos" % mal, la, ar, ar2)); sys.exit(1 if mal else 0)
