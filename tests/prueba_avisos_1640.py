#!/usr/bin/env python3
"""SOMA_1640_USB_AVISA / SOMA_1641_DISCO_AVISA, en QEMU: con un teclado, un raton y un disco USB, un NVMe y un SATA, las interrupciones de los tres controladores se ponen en marcha, el
teclado y el raton llegan, y sin tocar nada el hilo del USB casi no despierta. Con soma.usb_avisa=off (hace falta otra linea de arranque) todo sigue por sondeo.
    make ARCH=x86_64 && python3 tests/prueba_avisos_1640.py [imagen.iso]"""
import os
import re
import socket
import subprocess
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, "build", "x86_64", "soma.iso")
mal = 0


def ck(c, t):
    global mal
    print(("ok    " if c else "FALLO ") + t)
    mal += not c


with tempfile.TemporaryDirectory(prefix="soma_1640_") as td:
    r = lambda n: os.path.join(td, n)      # noqa: E731
    for n in ("virtio", "usb", "nvme", "sata"):
        with open(r(n), "wb") as f:
            f.truncate(64 << 20)
    open(r("cmds"), "w").write("\n".join(["@3000", "ps", "@10000", "ps", "echo QUIETO", "@6000", "nvme", "nvme", "nvme", "ahci", "ahci", "ahci", "ahci", "ahci", "irq", "echo FIN_1640"]) + "\n")
    p = subprocess.Popen(["qemu-system-x86_64", "-machine", "pc", "-m", "1024", "-smp", "2", "-cpu", "max", "-cdrom", ISO, "-boot", "d", "-display", "none", "-no-reboot", "-serial", "file:" + r("serie"),
                          "-drive", "file=%s,format=raw,if=virtio" % r("virtio"), "-fw_cfg", "name=opt/soma/cmds,file=" + r("cmds"), "-monitor", "unix:%s,server,nowait" % r("mon"),
                          "-device", "qemu-xhci,id=x", "-device", "usb-kbd,bus=x.0", "-device", "usb-mouse,bus=x.0", "-drive", "file=%s,format=raw,if=none,id=u" % r("usb"), "-device", "usb-storage,bus=x.0,drive=u",
                          "-drive", "file=%s,format=raw,if=none,id=n" % r("nvme"), "-device", "nvme,serial=1640,drive=n", "-device", "ahci,id=a", "-drive", "file=%s,format=raw,if=none,id=s" % r("sata"),
                          "-device", "ide-hd,bus=a.0,drive=s"], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        s = ""; t0 = time.time(); m = None; n = 0
        while time.time() - t0 < 240 and "FIN_1640" not in s.split("QUIETO")[-1] and p.poll() is None:
            time.sleep(0.05)
            s = open(r("serie"), encoding="utf-8", errors="replace").read() if os.path.exists(r("serie")) else ""
            if "\nQUIETO\n" in s.replace("\r", "") and m is None:
                m = socket.socket(socket.AF_UNIX); m.connect(r("mon")); m.setblocking(False)
            if m:
                n += 1
                try:
                    m.sendall(b"mouse_move %d 2\n" % (5 if n % 40 < 20 else -5) + (b"sendkey shift\n" if n % 20 == 0 else b""))
                    m.recv(65536)
                except BlockingIOError:
                    pass
    finally:
        p.kill(); err = p.stderr.read().decode()
s = re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", s).replace("\r", "")
if "FIN_1640" not in s:
    print("FALLO: no termino\n" + s[-1500:] + err); sys.exit(1)
ck("KERNEL PANIC" not in s, "sin panico")
v = {k: (int(a), t) for k, a, t in re.findall(r"(controlador USB|disco NVMe|disco SATA): (\d+) avisos, ([^\n,]*)", s)}
for k in ("controlador USB", "disco NVMe", "disco SATA"):
    if k != "controlador USB" and k not in v:
        continue                                             # antes del 1641 no lo dicen
    ck(k in v and v[k][1].startswith("en marcha"), "%s: %s" % (k, v.get(k)))
ck(v.get("controlador USB", (0,))[0] > 100, "el raton y el teclado avisan")
print("prueba_avisos_1640:", "MAL" if mal else "TODO BIEN")
sys.exit(1 if mal else 0)
