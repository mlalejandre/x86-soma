#!/usr/bin/env python3
"""SOMA_1643_BIOS_ANTIGUA, en QEMU: el mismo pendrive arranca en un PC con BIOS antigua y en uno con UEFI. En los dos SOMA llega al escritorio, reconoce su pendrive, guarda un archivo en la
unidad USUARIO y escribe el informe; y el BOOTX64.EFI queda como estaba.
    make ARCH=x86_64 PLATFORM=qemu_virt t480s-usb && python3 tests/prueba_bios_1643.py [carpeta donde dejar los registros]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU, OVMF o build/usb)."""
import os
import shutil
import subprocess
import sys
import tempfile
import time

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402

EFI = os.path.join(R, "build", "usb", "EFI", "BOOT", "BOOTX64.EFI")
CODE, VARS = "/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/OVMF/OVMF_VARS_4M.fd"
mal = 0


def ck(c, t):
    global mal
    print(("ok    " if c else "FALLO ") + t)
    mal += not c


def arranca(td, img, modo, ordenes, maquina="q35", tope=240):
    log, cf, mon = (os.path.join(td, modo + e) for e in (".log", ".cmds", ".mon"))
    with open(cf, "w") as f:
        f.write("\n".join(ordenes + ["echo FIN_1643"]) + "\n")
    c = ["qemu-system-x86_64", "-machine", maquina, "-m", "2G", "-smp", "2", "-cpu", "max", "-no-reboot", "-device", "qemu-xhci,id=x", "-drive", "if=none,id=u,file=%s,format=raw" % img,
         "-device", "usb-storage,bus=x.0,drive=u,bootindex=1", "-fw_cfg", "name=opt/soma/cmds,file=" + cf, "-serial", "file:" + log, "-vga", "std", "-display", "none"]
    if modo == "uefi":
        nv = os.path.join(td, "vars.fd"); shutil.copy(VARS, nv)
        c += ["-drive", "if=pflash,format=raw,readonly=on,file=" + CODE, "-drive", "if=pflash,format=raw,file=" + nv]
    p = subprocess.Popen(c, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, t0 = "", time.time()
    try:
        while time.time() - t0 < tope and p.poll() is None and "\nFIN_1643\n" not in t and "KERNEL PANIC" not in t:
            time.sleep(1)
            t = open(log, encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
        time.sleep(2)
    finally:
        p.kill(); p.wait()
    return t, time.time() - t0


if not shutil.which("qemu-system-x86_64") or not all(os.path.isfile(p) for p in (EFI, CODE, VARS)):
    print("no se puede probar: falta qemu-system-x86_64, OVMF o build/usb"); sys.exit(2)
efi = open(EFI, "rb").read()
bios = sd.lee_bios(os.path.join(R, "build", "usb", "BIOS"), efi)
if not bios:
    print("no se puede probar: falta build/usb/BIOS (grub-pc-bin)"); sys.exit(2)
with tempfile.TemporaryDirectory(prefix="soma_bios1643_") as td:
    img = os.path.join(td, "pen.img")
    with open(img, "wb") as f:
        f.truncate(sd.IMAGEN_SECT * 512)
    with open(img, "r+b") as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), efi, b"SOMA\n", b"\n" * 262144, log=lambda *a: None, imagen=True, bios=bios)
    for modo, maq in (("bios", "q35"), ("uefi", "q35"), ("bios", "pc")):
        t, s = arranca(td, img, modo, ["@12000", "informe", "@3000", "echo hola-%s-%s > /usuario/%s%s.txt" % (modo, maq, modo, maq), "disco", "cat /usuario/biosq35.txt", "disco sync", "@2000"], maq)
        if len(sys.argv) > 1:
            os.makedirs(sys.argv[1], exist_ok=True); open(os.path.join(sys.argv[1], "%s_%s.log" % (modo, maq)), "w").write(t)
        que = "%s, %s (%.0f s): " % (modo.upper(), maq, s)
        ck("\nFIN_1643\n" in t and "[SOMA ready]" in t and "PANIC" not in t, que + "llega al escritorio")
        ck(("Firmware UEFI GOP" in t or "UEFI" in t) if modo == "uefi" else "VBE" in t, que + "con la pantalla de su firmware")
        ck("hola-bios-q35" in t[t.rfind("[CMD] cat /usuario/biosq35.txt"):], que + "los archivos siguen en el pendrive")
        with open(img, "r+b") as f:
            d = sd.Disco(f, sd.IMAGEN_SECT); fs = sd.Fat32(d, sd.P1_LBA, sd.SISTEMA_SECT)
            ck(b"SOMA" in (fs.leer("/INFORME.TXT") or b"").rstrip(b"\n"), que + "el informe, en el pendrive")
            ck(fs.leer("/EFI/BOOT/BOOTX64.EFI") == efi, que + "el BOOTX64.EFI no cambia")
print("prueba_bios_1643:", "MAL" if mal else "TODO BIEN")
sys.exit(1 if mal else 0)
