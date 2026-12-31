#!/usr/bin/env python3
"""SOMA_1608_INFORMES: los informes llegan al pendrive de verdad. En QEMU, con UEFI, desde una imagen de pendrive hecha con el mismo
codigo que `construyeimagen.py --grabar` (cuatro particiones, SOMA arrancando de ella como en el portatil):
  - con la Terminal abierta, `escritorio banco compara` la cierra, pasa las siete escenas dos veces (sin los cambios del 1605 y el 1606,
    y con ellos), guarda la sonda de la grafica y acaba; al final los ajustes quedan como estaban;
  - apagada la maquina, BANCO.TXT y GRAFICA.TXT se leen en la particion de arranque de la imagen, con las dos pasadas;
  - con otra ventana abierta, no empieza;
  - con un pendrive de antes, sin esos huecos, la sonda se guarda en la unidad USUARIO.
    make ARCH=x86_64 && make ARCH=x86_64 PLATFORM=qemu_virt t480s-usb && python3 tests/prueba_informes_1608.py [archivo donde dejar el registro]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU, OVMF o BOOTX64.EFI). Tarda unos seis minutos."""
import os, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402
qemu = shutil.which("qemu-system-x86_64"); efi = os.path.join(R, "build", "usb", "EFI", "BOOT", "BOOTX64.EFI")
code, vars_ = "/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/OVMF/OVMF_VARS_4M.fd"
if not qemu or not all(os.path.isfile(p) for p in (efi, code, vars_)):
    print("no se puede probar: falta qemu-system-x86_64, OVMF o build/usb/EFI/BOOT/BOOTX64.EFI (make ARCH=x86_64 PLATFORM=qemu_virt t480s-usb)"); sys.exit(2)

def arranca(td, nombre, ordenes, tope):
    img, log, cf, nv = (os.path.join(td, nombre + e) for e in (".img", ".log", ".cmds", ".fd"))
    shutil.copy(vars_, nv)
    with open(img, "wb") as f: f.truncate(sd.IMAGEN_SECT * 512)
    with open(img, "r+b") as f: sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), open(efi, "rb").read(), b"SOMA\n", b"\n" * 262144, log=lambda *a: None, imagen=True)
    with open(cf, "w") as f: f.write("\n".join(ordenes + ["echo INFORMES_PRUEBA_FIN"]) + "\n")
    p = subprocess.Popen([qemu, "-machine", "q35", "-m", "2G", "-smp", "2", "-no-reboot", "-drive", "if=pflash,format=raw,readonly=on,file=" + code,
                          "-drive", "if=pflash,format=raw,file=" + nv, "-device", "qemu-xhci,id=x", "-drive", "if=none,id=u,file=%s,format=raw" % img,
                          "-device", "usb-storage,bus=x.0,drive=u,bootindex=1", "-fw_cfg", "name=opt/soma/cmds,file=" + cf, "-serial", "file:" + log, "-vga", "std", "-display", "none"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ""
    try:
        fin = time.time() + tope
        while time.time() < fin and p.poll() is None:
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
            if "\nINFORMES_PRUEBA_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(1)
        time.sleep(2)
        t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    finally:
        p.kill(); p.wait()
    arch = {}
    with open(img, "r+b") as f:
        dev = sd.Disco(f, sd.IMAGEN_SECT); info = sd.inspecciona(dev) if hasattr(sd, "inspecciona") else None
        fs = sd.Fat32(dev, sd.P1_LBA, sd.SISTEMA_SECT)
        for n in ("BANCO.TXT", "GRAFICA.TXT"):
            try: arch[n] = (fs.leer("/" + n) or b"").rstrip(b"\n").decode("utf-8", "replace")
            except Exception: arch[n] = None
    return t, arch

mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
with tempfile.TemporaryDirectory(prefix="soma_informes1608_") as td:
    t, a = arranca(td, "uno", ["@15000", "calculadora", "@3000", "escritorio banco compara", "@500", "cerrar todo", "@2000", "terminal", "@3000", "escritorio banco compara"] + ["@5000"] * 62 +
                   ["escritorio banco estado", "escritorio capa", "pantalla controlador"], 700)
    guardado = dict(sd.INFORMES); sd.INFORMES.clear()                  # un pendrive de antes: sin los huecos
    t2, a2 = arranca(td, "dos", ["@15000", "pantalla grafica", "@4000", "ls /usuario", "cat /usuario/GRAFICA.TXT"], 240)
    sd.INFORMES.update(guardado)
if len(sys.argv) > 1: open(sys.argv[1], "w", encoding="utf-8").write(t + "\n======== pendrive de antes ========\n" + t2 + "\n======== BANCO.TXT ========\n" + (a["BANCO.TXT"] or "") + "\n======== GRAFICA.TXT ========\n" + (a["GRAFICA.TXT"] or ""))
ck("KERNEL PANIC" not in t + t2 and "\nINFORMES_PRUEBA_FIN\n" in t and "\nINFORMES_PRUEBA_FIN\n" in t2, "panico o las ordenes no acabaron")
ck("escritorio banco: cierra antes las ventanas abiertas" in t, "empezo con la Calculadora abierta")
ck("escritorio banco compara: en marcha" in t and "[BANCO] acabado" in t, "con la Terminal abierta no empieza, o no acaba")
b = a["BANCO.TXT"] or ""
ck(b.startswith("[BANCO] empieza"), "BANCO.TXT no esta en la particion de arranque, o no es el informe: %r" % b[:80])
i, j = b.find("[BANCO] compara: pasada 1 de 2, SIN"), b.find("[BANCO] compara: pasada 2 de 2, CON")
ck(0 < i < j and b[i:j].count("[BANCO] escena ") == 7 and b[j:].count("[BANCO] escena ") == 7, "BANCO.TXT no trae las dos pasadas con sus siete escenas")
ck(b.count("[BANCO] fin: 7 escenas, quedan 0 ventanas abiertas") == 2, "alguna pasada no acaba con el escritorio vacio")
v = [float(m.replace(",", ".")) for m in re.findall(r"recomponer el escritorio entero: \d+ veces, media ([\d,]+) ms", b)]
ck(len(v) == 14 and v[4] > 1.4 * v[11] and v[6] > 1.4 * v[13], "la pasada SIN no recompone mas caro que la pasada CON al arrastrar: %s" % v)
if len(v) == 14: print("  arrastrar, recomponer de media: sin los cambios %.1f ms, con ellos %.1f ms; con transparencia %.1f y %.1f" % (v[4], v[11], v[6], v[13]))
g = a["GRAFICA.TXT"] or ""
ck(len(g) > 100 and "Aun no se ha medido nada" not in g, "GRAFICA.TXT no esta en la particion de arranque: %r" % g[:80])
ck("guardado en BANCO.TXT del pendrive" in t, "SOMA no dice que lo ha guardado en el pendrive")
ck("al arrastrar una ventana, lo de detras se pinta una vez y se guarda" in t[t.rfind("[CMD] escritorio capa"):], "la capa no queda como estaba")
ck("Firmware UEFI GOP" in t, "no va por la pantalla del firmware, como en el portatil")
ck(a2["GRAFICA.TXT"] is None or a2["GRAFICA.TXT"] == "", "el pendrive de antes no era de antes")
ck("en GRAFICA.TXT de la unidad USUARIO" in t2 and re.search(r"\[CMD\] ls /usuario\n.*?GRAFICA\.TXT", t2, re.S) is not None, "sin el hueco, la sonda no va a la unidad USUARIO")
print("prueba_informes_1608:", "bien" if not mal else "%d fallos" % mal)
sys.exit(1 if mal else 0)
