#!/usr/bin/env python3
"""SOMA_1614_INTEL_CAMBIO: en QEMU, el camino de la grafica Intel con una tarjeta Bochs que se porta como ella: tres memorias y un panel que
no ensena lo pedido hasta el retrazado (-fw_cfg opt/soma/cambio_tres).
  - con ventanas, arrastres y transparencias, la ultima memoria pedida es siempre el bufer de dibujo (pantalla cambio comprueba da 0);
  - `pantalla cambio off` y la prueba de 20 segundos vuelven solos a la primera memoria, y `on` la vuelve a usar;
  - la prueba acaba sola tambien si a mitad se pone la escala de Ajustes.
    make ARCH=x86_64 && python3 tests/prueba_intel_cambio_1614.py
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda dos minutos."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
C = "pantalla cambio comprueba"
O = ["@9000", "pantalla controlador", C, "calculadora", "@2000", "archivos", "@2500", C]
def lleva(): return [x for p in ((40, 60), (500, 90), (300, 60), (560, 80), (100, 70)) for x in ("escritorio banco lleva %d %d" % p, C)]
O += lleva() + ["escritorio opacidad 85", "@1500"] + lleva() + ["escritorio opacidad 100", "@1500", "pantalla controlador", "echo MARCA_OFF", "pantalla cambio off", C, "@1000", C] + lleva()
O += ["echo MARCA_ON", "pantalla cambio on", C] + lleva() + ["pantalla cambio off", "@500", "echo MARCA_PRUEBA", "pantalla cambio prueba", C] + lleva() + ["pantalla cambio", "@24000", "echo MARCA_TRAS", "pantalla cambio", C, "pantalla controlador", "echo MARCA_ESCALA", "pantalla cambio prueba", "@800", "escritorio tamano 1280x720", "@23500", "pantalla cambio", "escritorio tamano 1920x1080", "@4000", C, "echo INTEL_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_intel1614_") as td:
    disco, log, cf = os.path.join(td, "hdd.img"), os.path.join(td, "serie.log"), os.path.join(td, "cmds.txt")
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(O) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-fw_cfg", "name=opt/soma/cambio_tres,string=1",
                          "-serial", "file:%s" % log, "-vga", "none", "-device", "VGA,vgamem_mb=32", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + 420
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            if "\nINTEL_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(1)
    finally:
        p.kill(); p.wait()
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t)
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\nINTEL_FIN\n" in t, "las ordenes no acabaron")
def trozo(a, b): i = t.find(a); j = t.find(b, i + 1); return t[i:j if j > 0 else len(t)] if i >= 0 else ""
comp = re.findall(r"comprueba: (\d+) puntos distintos \((con|sin) cambio", t)
ck(len(comp) >= 30 and all(c[0] == "0" for c in comp), "la pantalla no es el dibujo: %s" % [c for c in comp if c[0] != "0"][:8])
uno = trozo("", "\nMARCA_OFF\n")
ck("en uso, con tres memorias" in uno, "no se usan las tres memorias")
n = [int(x) for x in re.findall(r"; (\d+) cuadros cambiados", uno)]
ck(n and n[-1] > 200, "pocos cuadros cambiados: %s" % n)
off = re.findall(r"distintos \((con|sin) cambio", trozo("\nMARCA_OFF\n", "\nMARCA_ON\n")); ck(off and set(off) == {"sin"}, "apagado sigue en uso: %s" % off)
on = re.findall(r"distintos \((con|sin) cambio", trozo("\nMARCA_ON\n", "\nMARCA_PRUEBA\n")); ck(on and set(on) == {"con"}, "encendido no se usa: %s" % on)
pr = re.findall(r"distintos \((con|sin) cambio", trozo("\nMARCA_PRUEBA\n", "\nMARCA_TRAS\n")); ck(pr and set(pr) == {"con"}, "la prueba no lo usa: %s" % pr)
tras = re.findall(r"distintos \((con|sin) cambio", trozo("\nMARCA_TRAS\n", "\nMARCA_ESCALA\n")); ck(tras and set(tras) == {"sin"}, "la prueba no ha acabado sola: %s" % tras)
esc = trozo("\nMARCA_ESCALA\n", "\nINTEL_FIN\n"); ck("prueba: en uso" in esc and "0 puntos distintos (sin cambio" in esc, "con la escala de Ajustes puesta, la prueba no acaba sola")
ck("vuelta forzada" not in t, "la prueba no se cerro sola")
print("prueba_intel_cambio_1614: %s (%d comprobaciones de pantalla, %s cuadros cambiados)" % ("bien" if not mal else "%d fallos" % mal, len(comp), n[-1] if n else 0)); sys.exit(1 if mal else 0)
