#!/usr/bin/env python3
"""SOMA_1628_BSS_PEREZOSO en QEMU (x86_64): con 1, 4 y 8 nucleos, todos estrenan a la vez las paginas de una tabla grande ("ram prueba"),
el escritorio arranca con menos memoria que el limite y abrir Consolas (la tabla mas grande) funciona.

    python3 tests/prueba_perezosa_1628.py [--max-mib 90]
"""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")


def corre(nucleos, ordenes, plazo=150):
    with tempfile.TemporaryDirectory() as td:
        t = Path(td)
        (t / "c.txt").write_text("\n".join(["@3000"] + ordenes + ["echo PZ_FIN"]) + "\n")
        with open(t / "d.img", "wb") as f:
            f.truncate(64 << 20)
        cmd = ["qemu-system-x86_64", "-cdrom", str(RAIZ / "build/soma.iso"), "-boot", "d", "-m", "1024", "-smp", str(nucleos), "-cpu", "max",
               "-display", "none", "-vga", "std", "-no-reboot", "-serial", "file:%s" % (t / "s.txt"),
               "-drive", "file=%s,format=raw,if=virtio" % (t / "d.img"), "-fw_cfg", "name=opt/soma/cmds,file=%s" % (t / "c.txt")]
        p = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            fin, s = time.time() + plazo, ""
            while time.time() < fin and p.poll() is None and not re.search(r"^PZ_FIN", s, re.M):
                time.sleep(0.3)
                s = ANSI.sub("", (t / "s.txt").read_text(errors="replace")) if (t / "s.txt").exists() else ""
        finally:
            p.kill()
            p.wait()
        return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--max-mib", type=float, default=90.0)
    a = ap.parse_args()
    if not shutil.which("qemu-system-x86_64") or not (RAIZ / "build/soma.iso").is_file():
        print("prueba_perezosa_1628: falta QEMU o build/soma.iso")
        return 2
    mal = 0
    for n in (1, 4, 8):
        s = corre(n, ["ram -s", "ram prueba", "ram prueba", "megadrive ventana", "@3000", "ram -v"])
        bien = re.findall(r"^TABLAS GRANDES: bien: (\d+) nucleos, (\d+) paginas", s, re.M)
        ram = re.search(r"^RAM: ([0-9.]+) MiB", s, re.M)
        ok = "PANIC" not in s and "PZ_FIN" in s and "TABLAS GRANDES: FALLO" not in s and "Consolas abierta" in s
        ok = ok and {("%d" % n, "256"), ("%d" % n, "0")} <= set(bien) and ram is not None and float(ram.group(1)) <= a.max_mib
        print("%d nucleos: %s (%s MiB con el escritorio abierto)" % (n, "bien" if ok else "MAL", ram.group(1) if ram else "?"))
        if not ok:
            mal += 1
            print(s[-1500:])
    print("prueba_perezosa_1628: %s" % ("TODO BIEN" if not mal else "%d fallos" % mal))
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
