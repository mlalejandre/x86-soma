#!/usr/bin/env python3
"""SOMA_1642_AHORRO_A_PRUEBA, en QEMU: de serie no hay nada encendido; un NVMe dormido despierta al buscarlo y se lee bien; 'ahorro mide' acaba, lo guarda y lo deja todo como estaba.
El consumo, el sueno profundo y la WiFi solo se pueden probar en el portatil.
    make ARCH=x86_64 && python3 tests/prueba_ahorro_1642.py [imagen.iso]"""
import os
import re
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


with tempfile.TemporaryDirectory(prefix="soma_1642_") as td:
    r = lambda n: os.path.join(td, n)      # noqa: E731
    open(r("virtio"), "wb").truncate(64 << 20)
    with open(r("nvme"), "wb") as f:
        f.write(b"HOLA-DORMILON-16"); f.truncate(64 << 20)
    open(r("cmds"), "w").write("\n".join(["@6000", "ahorro", "echo PASO_1", "ahorro nvme on", "ahorro", "echo PASO_2", "nvme", "ahorro nvme on", "echo PASO_3", "ahorro reparto 32768",
                                          "ahorro mide 1", "ahorro mide", "@45000", "ahorro", "cat /energia.txt", "echo FIN_1642"]) + "\n")
    p = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", "1024", "-smp", "2", "-cpu", "max", "-cdrom", ISO, "-boot", "d", "-display", "none", "-no-reboot", "-serial", "file:" + r("serie"),
                          "-drive", "file=%s,format=raw,if=virtio" % r("virtio"), "-fw_cfg", "name=opt/soma/cmds,file=" + r("cmds"), "-device", "pcie-root-port,id=rp,bus=pcie.0,chassis=1",
                          "-drive", "file=%s,format=raw,if=none,id=n" % r("nvme"), "-device", "nvme,serial=1642,drive=n,bus=rp"], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    s = ""
    try:
        t0 = time.time()
        while time.time() - t0 < 240 and "\nFIN_1642" not in s and p.poll() is None:
            time.sleep(0.5)
            s = open(r("serie"), encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(r("serie")) else ""
    finally:
        p.kill(); err = p.stderr.read().decode(); p.wait()
    s = re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", s)
    if "FIN_1642" not in s:
        print("FALLO: no termino\n" + s[-1500:] + err); sys.exit(1)
    a, b, c, d = (re.split(r"\nPASO_\d\n", s) + [""] * 4)[:4]
    ck(len(re.findall(r"^  \w+ +apagado ", a, re.M)) == 6 and "ENCENDIDO" not in a and "desde 65536" in a, "de serie, todo apagado")
    ck("nvme encendido" in b and re.search(r"nvme +ENCENDIDO", b), "el NVMe se duerme")
    ck("HOLA-DORMILON-16" in c and "NVMe: OK" in c and "nvme: no se puede" in c, "despierta al buscarlo, se lee bien y, en uso, ya no se duerme")
    ck("ya se esta midiendo" in d and "medida terminada" in d, "la medida acaba, y no se pisa a si misma")
    ck(d.count("  nada ") >= 2 and re.search(r"tal cual +\d", d) and len(re.findall(r"\d+x\d+ \(\d+ Ki puntos\):  uno [\d,]+ us.*todos [\d,]+ us", d)) >= 7, "y trae el reposo, las llamadas y los dibujos")
    f = d[d.rfind("A prueba, apagado de serie"):]; ck("ENCENDIDO" not in f and "desde 32768" in f, "todo vuelve a como estaba")
    ck("PANIC" not in s, "sin panicos")
print("prueba_ahorro_1642:", "MAL" if mal else "TODO BIEN")
sys.exit(1 if mal else 0)
