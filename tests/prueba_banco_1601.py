#!/usr/bin/env python3
"""SOMA_1601_BANCO: en QEMU, `escritorio banco` entero: pasan las siete escenas con sus medidas, el arrastre mueve la ventana de verdad y
la deja donde estaba, la opacidad vuelve a su valor, no queda ninguna ventana abierta, el informe se guarda en /banco.txt y, con una
ventana abierta, el banco no empieza.
    make ARCH=x86_64 && python3 tests/prueba_banco_1601.py [archivo donde dejar el registro]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU o la imagen). Tarda unos cuatro minutos."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
qemu = shutil.which("qemu-system-x86_64")
iso = next((p for p in (os.path.join(R, "build", "x86_64", "soma.iso"), os.path.join(R, "build", "soma.iso")) if os.path.isfile(p)), None)
if not qemu or not iso:
    print("no se puede probar: falta qemu-system-x86_64 o la imagen (make ARCH=x86_64)"); sys.exit(2)
ORDENES = ["@9000", "escritorio banco estado", "escritorio banco", "@3000", "escritorio banco", "escritorio banco estado"] + ["@5000"] * 60 + \
          ["escritorio banco estado", "calculadora", "@4000", "escritorio banco", "echo BANCO_PRUEBA_FIN"]
with tempfile.TemporaryDirectory(prefix="soma_banco1601_") as td:
    disco, log, cf = os.path.join(td, "hdd.img"), os.path.join(td, "serie.log"), os.path.join(td, "cmds.txt")
    with open(disco, "wb") as f: f.truncate(64 * 1024 * 1024)
    with open(cf, "w") as f: f.write("\n".join(ORDENES) + "\n")
    p = subprocess.Popen([qemu, "-machine", "pc", "-m", "1G", "-smp", "2", "-no-reboot", "-cdrom", iso, "-smbios", "type=1,serial=soma-auto",
                          "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log,
                          "-vga", "std", "-display", "none"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + 900
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read() if os.path.exists(log) else ""
            if "\nBANCO_PRUEBA_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(1)
        time.sleep(1.5)
        t = open(log, encoding="utf-8", errors="replace").read() if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
t = t.replace("\r", "")
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t)
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
ck("KERNEL PANIC" not in t, "panico")
ck("\nBANCO_PRUEBA_FIN\n" in t, "las ordenes no acabaron")
ck("no se ha pasado desde que arranco" in t, "el estado antes de pasarlo")
ck("escritorio banco: en marcha. Minuto y medio" in t, "no se puso en marcha")
ck("escritorio banco: ya esta en marcha; espera a que acabe" in t, "se dejo pedir dos veces a la vez")
i = t.find("[BANCO] empieza")
b = t[i:] if i >= 0 else ""
ck(i >= 0, "no sale la primera linea del banco")
esc = re.findall(r"\[BANCO\] escena (\d+) de (\d+): ([^(]+) \((\d+) ms, (\d+) ventanas abiertas\)", b)
ck([e[0] for e in esc] == [str(k) for k in range(1, 8)] and all(e[1] == "7" for e in esc), "no pasan las siete escenas en orden: %s" % [e[0] for e in esc])
ck([e[4] for e in esc] == ["0", "1", "5", "5", "5", "5", "5"], "las ventanas abiertas de cada escena: %s" % [e[4] for e in esc])
ck(b.count("Medida del escritorio") >= 7, "falta la medida del escritorio de alguna escena (%d)" % b.count("Medida del escritorio"))
ck(b.count("[BANCO] memoria de dibujo: bufer de pantalla ") == 7, "falta la memoria de dibujo de alguna escena")
ck("la medida del escritorio no llego a empezar" not in b, "alguna medida no llego a empezar")
arr = re.findall(r"\[BANCO\] arrastre: la ventana se alejo hasta (\d+) puntos de su sitio y ha acabado a (\d+)", b)
ck(len(arr) == 2 and all(int(a[0]) >= 60 and int(a[1]) <= 2 for a in arr), "el arrastre no mueve la ventana o no la devuelve: %s" % arr)
op = re.findall(r"opacidad de las ventanas:? (\d+) %", b)
ck(len(op) == 3 and op[1] == "85" and op[2] == op[0], "la opacidad no va y vuelve: %s" % op)
ck("[BANCO] fin: 7 escenas, quedan 0 ventanas abiertas" in b, "no acaba con el escritorio vacio")
ck("[BANCO] informe guardado solo en /banco.txt (no en el pendrive)" in b, "no se guardo en /banco.txt")
ck("guardado solo en /banco.txt" in t[t.rfind("[CMD] escritorio banco estado"):], "el estado de despues no dice donde quedo")
ck("escritorio banco: cierra antes las ventanas abiertas" in t, "empezo con una ventana abierta")
ck(t.count("[BANCO] empieza") == 1, "el banco se paso mas de una vez")
print("prueba_banco_1601:", "bien" if not mal else "%d fallos" % mal)
if mal: print(b[-6000:] if b else t[-3000:])
sys.exit(1 if mal else 0)
