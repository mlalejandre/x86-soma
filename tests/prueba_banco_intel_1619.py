#!/usr/bin/env python3
"""SOMA_1619_BANCO_INTEL: en QEMU, `escritorio banco intel` entero, con la tarjeta Bochs portandose como la Intel (tres memorias y un plano de
mentira): las dos pasadas, el cambio de bufer encendido, el puntero de mentira, el plano, la pantalla igual que el dibujo y todo como estaba al
acabar. El informe de la grafica se guarda tambien. SOMA_1621_TRES_MEMORIAS: con la grafica, arrastrando, no se copian muchos mas puntos que sin
ella (en el T480s eran cinco veces mas), y apagar el cambio de bufer con el escritorio trabajando no lo deja parado.
    make ARCH=x86_64 && python3 tests/prueba_banco_intel_1619.py [archivo donde dejar el registro]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos cuatro minutos."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
O = ["@9000", "pantalla cambio off", "escritorio banco intel"] + ["@5000"] * 50 + ["pantalla controlador", "calculadora", "@1500"] + ["pantalla cambio on", "@230", "pantalla cambio off", "@90"] * 12 + ["echo INTEL_PRUEBA_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_bintel1619_") as td:
    disco, log, cf = os.path.join(td, "hdd.img"), os.path.join(td, "serie.log"), os.path.join(td, "cmds.txt")
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(O) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto", "-drive", "file=%s,format=raw,if=virtio" % disco,
                          "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-fw_cfg", "name=opt/soma/cambio_tres,string=1", "-fw_cfg", "name=opt/soma/plano_prueba,string=1", "-fw_cfg", "name=opt/soma/puntero_prueba,string=1", "-serial", "file:%s" % log,
                          "-vga", "none", "-device", "VGA,vgamem_mb=32", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + 480
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            if "\nINTEL_PRUEBA_FIN\n" in t or "KERNEL PANIC" in t or "(aviso 4)" in t: break
            time.sleep(1)
    finally:
        p.kill(); p.wait()
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t)
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t and "\nINTEL_PRUEBA_FIN\n" in t, "las ordenes no acabaron")
b = t[t.find("[BANCO] empieza"):]
pasos = ["pasada 1 de 2, SIN", "cambio de bufer: BIEN", "puntero por hardware: BIEN", "pasada 2 de 2, CON", "distintos del dibujo: 0 ", "plano escalado: ", "todo como estaba", "[BANCO] sonda de la grafica", "[BANCO] acabado"]
i = 0
for q in pasos:
    j = b.find(q, i); ck(j >= 0, "falta o esta fuera de sitio: %s" % q); i = max(i, j)
ck(len(re.findall(r"\[BANCO\] escena \d de 7", b)) == 14, "no pasan las catorce escenas"); ck(b.count("quedan 0 ventanas abiertas") == 2, "quedan ventanas abiertas")
m = re.search(r"plano escalado: (\d+) cuadros de 640x360 estirados a 1920x1080\n", b); ck(m and int(m.group(1)) > 20, "el plano: %s" % (m.group(0) if m else "-"))
ck("AVISO: la ventana no ha seguido" not in b and len(re.findall(r"ha acabado a 0 de donde estaba", b)) == 4, "los arrastres")
v = [int(x) for x in re.findall(r"volcar a la pantalla: .*; (\d+) mil puntos por segundo", b)]; ck(len(v) == 14, "no salen los puntos volcados de las catorce escenas")
if len(v) == 14:
    for e, que in ((3, "moviendo el puntero"), (4, "arrastrando"), (6, "arrastrando translucida")):
        print("  %s: %d mil puntos por segundo sin la grafica, %d con ella" % (que, v[e], v[e + 7])); ck(v[e + 7] < v[e] * 1.8, "%s se copia demasiado con la grafica" % que)
m = re.findall(r"(\d+) sin nada que copiar", b); ck(m and max(map(int, m)) > 300, "los movimientos del puntero sin nada que copiar cuestan un cuadro")
ck("[WATCHDOG]" not in t, "el escritorio se ha quedado parado")
f = t[t.rfind("[CMD] pantalla controlador"):]; ck("apagado (pantalla cambio on)" in f and "apagado (pantalla plano on)" in f, "no lo deja como estaba")
print("prueba_banco_intel_1619:", "bien" if not mal else "%d fallos" % mal); sys.exit(1 if mal else 0)
