#!/usr/bin/env python3
"""SOMA_602_PLANIFICADOR: en QEMU. Un hilo interactivo duerme 3 ms una y otra vez mientras un programa de Python acapara la CPU en
ring 3; se mide cuanto tarda en volver a correr con el planificador de antes (en turno) y con el nuevo (prioridades y apropiacion),
y el escritorio sigue funcionando con el nuevo (hilos con su prioridad).
    python3 tests/prueba_planificador_602.py        (necesita build/x86_64/soma.iso)"""
import os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def main():
    with tempfile.TemporaryDirectory() as d:
        raw = d + "/s.txt"
        cmds = "planificador prueba;ps;planificador;echo FIN"
        try:
            subprocess.run(["qemu-system-x86_64", "-machine", "q35", "-m", "1G", "-smp", "2", "-cdrom", ISO, "-boot", "d",
                            "-fw_cfg", "name=opt/soma/cmds,string=" + cmds, "-serial", f"file:{raw}", "-display", "none", "-no-reboot"],
                           timeout=int(os.environ.get("PLAZO", "150")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            pass
        s = re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace"))
    m0 = re.search(r"antes \(en turno\): media (\d+)\.(\d) ms, maxima (\d+) ms", s)
    m1 = re.search(r"ahora \(prioridades\): media (\d+)\.(\d) ms, maxima (\d+) ms", s)
    ck(m0 and m1, "la prueba de latencia da sus numeros")
    if m0 and m1:
        a = int(m0.group(1)) + int(m0.group(2)) / 10; b = int(m1.group(1)) + int(m1.group(2)) / 10
        print("    antes: media %.1f ms, maxima %s ms | ahora: media %.1f ms, maxima %s ms" % (a, m0.group(3), b, m1.group(3)))
        ck(a >= 2.0, "con el planificador de antes, el programa le hace esperar (%.1f ms de media)" % a)
        ck(b <= 1.5 and b * 3 <= a, "con prioridades y apropiacion, casi nada (%.1f ms de media)" % b)
        ck(int(m1.group(3)) <= 3, "y nunca mucho (maxima %s ms)" % m1.group(3))
    ck("kernel_main" in s and " INT" in s and " NOR" in s, "orden ps: cada hilo con su prioridad")
    ck("FIN" in s, "el sistema sigue bien")
    print("prueba_planificador_602:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0
if __name__ == "__main__":
    sys.exit(main())
