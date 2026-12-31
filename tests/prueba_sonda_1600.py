#!/usr/bin/env python3
"""SOMA_1600_GPU_SONDA: en QEMU (que no tiene grafica Intel), `pantalla grafica` lo dice, no lee ningun registro, guarda el informe y el
sistema sigue; `pantalla grafica lee` ensena su modo de uso.
    make ARCH=x86_64 && python3 tests/prueba_sonda_1600.py
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen)."""
import os, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
ORDENES = ["@8000", "pantalla grafica", "@2500", "pantalla grafica lee 70180 2", "pantalla grafica lee", "pantalla grafica lee 70182", "echo SONDA_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_sonda_") as td:
    disco, log, cf = os.path.join(td, "hdd.img"), os.path.join(td, "serie.log"), os.path.join(td, "cmds.txt")
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log,
                          "-vga", "std", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + 420
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read() if os.path.exists(log) else ""
            if "\nSONDA_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.5)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read() if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t, "panico")
ck("\nSONDA_FIN\n" in t, "las ordenes no acabaron")
ck("SOMA: sonda de la grafica (SOMA_1600_GPU_SONDA). Solo lectura" in t, "no sale la cabecera del informe")
ck("No hay una grafica Intel en 00:02.0" in t, "no dice que no hay grafica Intel")
ck("== Memoria" not in t and "== Registros en crudo" not in t, "ha seguido leyendo una grafica que no es Intel")
ck("-- fin de la sonda --" in t, "el informe no acaba")
ck("[GRAFICA] sonda guardada: " in t and "/grafica.txt" in t, "no se guardo en /grafica.txt")
ck("  0x070180 = 0x00000000\n  0x070184 = 0x00000000\n" in t.replace("\r", ""), "lee 70180 2 no da dos registros a cero")
ck(t.count("multiplo de 4 y por debajo de 0x200000") >= 2, "el modo de uso de lee no sale las dos veces")
print("prueba_sonda_1600:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-3000:])
sys.exit(1 if mal else 0)
