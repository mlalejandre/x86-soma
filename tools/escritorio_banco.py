#!/usr/bin/env python3
"""SOMA_800_ESCRITORIO_MEDIR: un uso del escritorio siempre igual, medido con 'escritorio medir' (make banco-escritorio).

Arranca build/soma.iso en QEMU, abre varias ventanas (Archivos, Terminal, Calculadora, Monitor y la Juegoteca de Consolas, delante),
empieza 'escritorio medir' y, durante --segundos, mueve el raton por encima de las ventanas y gira la rueda (con el monitor de QEMU,
como lo haria una persona); despues imprime el informe. Sirve para comparar antes y despues de un cambio en el escritorio:

  python3 tools/escritorio_banco.py --guarda antes.txt     (con el codigo de antes)
  python3 tools/escritorio_banco.py --guarda despues.txt   (con el de despues)

En QEMU todo va mas lento que en un equipo real: cuentan las proporciones (que ventana se lleva el tiempo, cuanto baja).
Codigos de salida: 0 = informe, 1 = no salio el informe, 2 = no se puede probar (falta QEMU o la imagen).
"""
import argparse
import math
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import perfil_reposo as pr  # noqa: E402  (el monitor de QEMU)

VENTANAS = ["archivos", "terminal", "calculadora", "monitor", "megadrive ventana"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--segundos", type=int, default=30, help="cuanto dura el uso medido")
    ap.add_argument("--nucleos", type=int, default=2)
    ap.add_argument("--memoria", default="1G")
    ap.add_argument("--guarda", help="guarda el informe en este archivo")
    a = ap.parse_args()
    qemu = shutil.which("qemu-system-x86_64")
    iso = Path("build/soma.iso")
    if not qemu or not iso.is_file():
        print("no se puede probar: falta qemu-system-x86_64 o build/soma.iso (compila con make)")
        return 2
    ordenes = ["@6000"]
    for v in VENTANAS:
        ordenes += [v, "@2000"]
    ordenes += ["@3000", "escritorio latencia", "echo BANCO_EMPIEZA", "escritorio medir", "@%d" % (a.segundos * 1000), "escritorio medir",
                "escritorio latencia", "echo BANCO_FIN"]   # latencia: la primera vez la pone a cero; la segunda dice quien pidio recomponer
    with tempfile.TemporaryDirectory(prefix="soma_banco_") as td:
        td = Path(td)
        disco, log, cf, mon = td / "hdd.img", td / "serie.log", td / "cmds.txt", td / "mon.sock"
        with open(disco, "wb") as f:
            f.truncate(64 * 1024 * 1024)
        cf.write_text("\n".join(ordenes) + "\n")
        proc = subprocess.Popen(
            [qemu, "-machine", "pc", "-m", a.memoria, "-smp", str(a.nucleos), "-no-reboot", "-cdrom", str(iso),
             "-smbios", "type=1,serial=soma-auto", "-drive", "file=%s,format=raw,if=virtio" % disco,
             "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf, "-serial", "file:%s" % log, "-display", "none",
             "-monitor", "unix:%s,server,nowait" % mon],
            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        texto = ""
        try:
            m = pr.Monitor(mon)
            limite = time.time() + 240 + a.segundos
            movido = False
            while time.time() < limite and proc.poll() is None:
                texto = log.read_text("utf-8", "replace") if log.exists() else ""
                if "KERNEL PANIC" in texto:
                    print("panico durante el banco"); return 1
                if not movido and "\nBANCO_EMPIEZA\n" in texto:
                    movido = True
                    fin = time.time() + a.segundos - 2
                    k = 0
                    while time.time() < fin:            # el raton da vueltas por encima de las ventanas y la rueda va y viene
                        ang = k * 0.35
                        dx, dy = int(40 * math.cos(ang)), int(30 * math.sin(ang))
                        dz = (1 if (k // 12) % 2 else -1) if k % 3 == 0 else 0
                        m.s.sendall(("mouse_move %d %d %d\n" % (dx, dy, dz)).encode()); m.lee()
                        k += 1
                        time.sleep(0.05)
                if "\nBANCO_FIN\n" in texto:
                    break
                time.sleep(0.2)
        finally:
            proc.kill(); proc.wait()
    i = texto.rfind("Medida del escritorio")
    if i < 0:
        print("no salio el informe de escritorio medir")
        print(texto[-2000:])
        return 1
    inf = texto[i:].split("[CMD-FIN]")[0].split("(Guardado")[0].rstrip() + "\n"
    j = texto.rfind("[CMD] escritorio latencia")
    if j > i:
        inf += "".join("  " + l + "\n" for l in texto[j:].split("[CMD-FIN]")[0].splitlines()[1:] if l.strip())
    print(inf, end="")
    if a.guarda:
        Path(a.guarda).write_text(inf)
    return 0


if __name__ == "__main__":
    sys.exit(main())
