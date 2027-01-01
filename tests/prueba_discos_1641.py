#!/usr/bin/env python3
"""SOMA_1641_DISCO_AVISA, en QEMU: copia 4 MiB de un NVMe a un SATA y vuelta ('blk copy', que ademas verifica), con los discos frenados a 2 MB/s, y mira desde fuera que los octetos son
los mismos. Los discos llevan la firma de prueba (SOMANVME, SOMASATA): sin ella SOMA no escribe en ellos. Dice tambien cuanto procesador ha gastado la maquina virtual mientras copiaba:
con los avisos, el nucleo duerme mientras el disco trabaja.
    make ARCH=x86_64 && python3 tests/prueba_discos_1641.py [imagen.iso]"""
import os
import random
import re
import subprocess
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, "build", "x86_64", "soma.iso")
N, mal = 4 << 20, 0


def ck(c, t):
    global mal
    print(("ok    " if c else "FALLO ") + t)
    mal += not c


def cpu(pid):
    c = open("/proc/%d/stat" % pid).read().rsplit(")", 1)[1].split()
    return (int(c[11]) + int(c[12])) / os.sysconf("SC_CLK_TCK")


with tempfile.TemporaryDirectory(prefix="soma_1641_") as td:
    r = lambda n: os.path.join(td, n)      # noqa: E731
    datos = random.Random(1641).randbytes(N)
    for n, firma in (("virtio", b""), ("nvme", b"SOMANVME"), ("sata", b"SOMASATA")):
        with open(r(n), "wb") as f:
            f.write(firma); f.truncate(64 << 20)
            if n == "nvme":
                f.seek(1 << 20); f.write(datos)
    s_n = N // 512
    open(r("cmds"), "w").write("\n".join(["@6000", "blk", "echo COPIA_A", "blk copy nvme0 2048 sda 4096 %d" % s_n, "echo COPIA_B", "blk copy sda 4096 nvme0 40960 %d" % s_n, "echo COPIA_C", "irq", "echo FIN_1641"]) + "\n")
    fr = ",throttling.bps-total=2000000"
    p = subprocess.Popen(["qemu-system-x86_64", "-machine", "pc", "-m", "1024", "-smp", "1", "-cpu", "max", "-cdrom", ISO, "-boot", "d", "-display", "none", "-no-reboot", "-serial", "file:" + r("serie"),
                          "-drive", "file=%s,format=raw,if=virtio" % r("virtio"), "-fw_cfg", "name=opt/soma/cmds,file=" + r("cmds"),
                          "-drive", "file=%s,format=raw,if=none,id=n%s" % (r("nvme"), fr), "-device", "nvme,serial=1641,drive=n", "-device", "ahci,id=a", "-drive", "file=%s,format=raw,if=none,id=s%s" % (r("sata"), fr),
                          "-device", "ide-hd,bus=a.0,drive=s"], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    t, s = {}, ""
    try:
        t0 = time.time()
        while time.time() - t0 < 240 and "\nFIN_1641" not in s and p.poll() is None:
            time.sleep(0.05)
            s = open(r("serie"), encoding="utf-8", errors="replace").read().replace("\r", "") if os.path.exists(r("serie")) else ""
            for m in ("COPIA_A", "COPIA_C"):
                if m not in t and "\n%s\n" % m in s:
                    t[m] = (time.time(), cpu(p.pid))
    finally:
        p.kill(); err = p.stderr.read().decode(); p.wait()
    s = re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", s)
    if "FIN_1641" not in s or len(t) < 2:
        print("FALLO: no termino\n" + s[-1500:] + err); sys.exit(1)
    ck(len(set(re.findall(r"blk copy [^\n]*: ([^\n]*)", s))) == 1 and "copiado y verificado" in s, "las dos copias, verificadas por SOMA")
    a, b = open(r("sata"), "rb").read(), open(r("nvme"), "rb").read()
    ck(a[2 << 20:][:N] == datos, "el SATA tiene los mismos octetos"); ck(b[20 << 20:][:N] == datos, "y de vuelta en el NVMe, tambien")
    ck(a[:512].startswith(b"SOMASATA") and not any(a[512:2 << 20]) and not any(a[(2 << 20) + N:]), "y nada mas escrito en el SATA")
    for k in ("disco NVMe", "disco SATA"):
        m = re.search(k + r": (\d+) avisos, ([^\n,]*)", s); ck(bool(m) and m.group(2).startswith("en marcha"), "%s: %s" % (k, m.groups() if m else "no lo dice"))
    seg, gas = t["COPIA_C"][0] - t["COPIA_A"][0], t["COPIA_C"][1] - t["COPIA_A"][1]
    print("  copiando: %.1f s, procesador de la maquina virtual al %.0f %%" % (seg, 100 * gas / seg))
print("prueba_discos_1641:", "MAL" if mal else "TODO BIEN")
sys.exit(1 if mal else 0)
