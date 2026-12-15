#!/usr/bin/env python3
"""SOMA_800_ESCRITORIO_MEDIR: un uso del escritorio siempre igual, medido con 'escritorio medir' (make banco-escritorio).

Arranca build/soma.iso en QEMU, abre varias ventanas (Archivos, Terminal, Calculadora, Monitor y la Juegoteca de Consolas, delante),
empieza 'escritorio medir' y, durante --segundos, mueve el raton por encima de la ventana de delante y gira la rueda (lo hace SOMA
con 'escritorio raton', como un raton USB); despues imprime el informe. Sirve para comparar antes y despues de un cambio en el escritorio:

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
import perfil_reposo as pr  # noqa: E402  (el monitor de QEMU, para las capturas)
import pixeles_iguales as pix  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))

VENTANAS = ["archivos", "terminal", "calculadora", "monitor", "megadrive ventana"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--segundos", type=int, default=30, help="cuanto dura el uso medido")
    ap.add_argument("--nucleos", type=int, default=2)
    ap.add_argument("--memoria", default="1G")
    ap.add_argument("--guarda", help="guarda el informe en este archivo")
    ap.add_argument("--compara", action="store_true", help="al acabar, compara la pantalla con la de un latido completo (escritorio latido off)")
    ap.add_argument("--quieto", action="store_true", help="SOMA_803: sin mover el raton (el escritorio en reposo)")
    ap.add_argument("--fotos", help="SOMA_803: con --compara, guarda aqui las dos capturas (foto_A.ppm y foto_B.ppm)")
    ap.add_argument("--ventanas", help="SOMA_803: las ventanas que se abren, separadas por comas (por defecto: %s)" % ",".join(VENTANAS))
    ap.add_argument("--antes", action="append", default=[], help="SOMA_802: una orden antes de medir (se puede repetir), p. ej. 'megadrive parcial off'")
    a = ap.parse_args()
    qemu = shutil.which("qemu-system-x86_64")
    iso = Path("build/soma.iso")
    if not qemu or not iso.is_file():
        print("no se puede probar: falta qemu-system-x86_64 o build/soma.iso (compila con make)")
        return 2
    # SOMA_801: el raton lo mueve SOMA (escritorio raton: como un raton USB), siempre igual: vueltas alrededor del centro de la ventana
    # de delante y la rueda adelante y atras. Antes lo movia el monitor de QEMU y el puntero acababa donde no se esperaba.
    ordenes = ["@6000"]
    for v in (a.ventanas.split(",") if a.ventanas else VENTANAS):
        ordenes += [v.strip(), "@2000"]
    ordenes += ["@3000", "escritorio ventanas", "escritorio raton 772 499", "@500", "escritorio latencia"] + a.antes
    ordenes += ["megadrive parcial reinicia", "escritorio cuerpo reinicia", "escritorio zona reinicia", "echo BANCO_EMPIEZA", "escritorio medir"]   # SOMA_802: la Juegoteca, desde aqui
    pasos = a.segundos * 5
    for k in range(pasos):                                   # cada 200 ms
        ang = k * 0.35
        x, y = 772 + int(160 * math.cos(ang)), 499 + int(120 * math.sin(ang))
        rueda = (" rueda %d" % (1 if (k // 8) % 2 else -1)) if k % 2 == 0 else ""
        ordenes += ["@200"] if a.quieto else ["escritorio raton %d %d%s" % (x, y, rueda), "@200"]
    ordenes += ["escritorio medir", "escritorio latencia", "escritorio latido", "megadrive parcial", "escritorio cuerpo", "escritorio zona", "echo BANCO_FIN"]
    if a.compara:   # SOMA_801: la pantalla que dejan los atajos y la de un latido completo, punto a punto
        ordenes += ["@1500", "echo FOTO_A", "@2500", "escritorio latido off", "@1500", "echo FOTO_B", "@2500", "escritorio latido on", "echo FOTO_FIN"]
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
        fotos = {}
        try:
            m = pr.Monitor(mon) if a.compara else None
            limite = time.time() + 300 + a.segundos * 2
            while time.time() < limite and proc.poll() is None:
                texto = log.read_text("utf-8", "replace") if log.exists() else ""
                if "KERNEL PANIC" in texto:
                    print("panico durante el banco"); return 1
                for f in ("A", "B"):
                    if m and f not in fotos and ("\nFOTO_%s\n" % f) in texto:
                        ruta = td / ("foto_%s.ppm" % f)
                        m.s.sendall(("screendump %s\n" % ruta).encode()); m.lee()
                        for _ in range(60):
                            if ruta.exists() and ruta.stat().st_size > 1000: break
                            time.sleep(0.05)
                        time.sleep(0.3); fotos[f] = pix.lee_ppm(ruta)
                        if a.fotos:
                            Path(a.fotos).mkdir(parents=True, exist_ok=True); shutil.copy(ruta, Path(a.fotos) / ruta.name)
                if "\nBANCO_FIN\n" in texto and (not a.compara or "\nFOTO_FIN\n" in texto):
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
    for o in ("escritorio ventanas", "escritorio latencia", "escritorio latido", "megadrive parcial", "escritorio cuerpo", "escritorio zona"):
        j = texto.rfind("[CMD] " + o)
        if j > i or (j >= 0 and o == "escritorio ventanas"):   # las ventanas, de antes de medir
            inf += "".join("  " + l + "\n" for l in texto[j:].split("[CMD-FIN]")[0].splitlines()[1:] if l.strip())
    if a.compara:
        if len(fotos) < 2:
            inf += "  comparar con un latido completo: no salieron las capturas\n"
        else:
            (w, h, ra), (_, _, rb) = fotos["A"], fotos["B"]
            dif = [(i // 3) for i in range(0, len(ra), 3) if ra[i:i + 3] != rb[i:i + 3]]
            if not dif:
                inf += "  comparar con un latido completo: la pantalla es identica punto a punto\n"
            else:
                fuera = [d for d in dif if d // w >= 40]   # la barra (arriba, 40 px) tiene el orbe y el reloj, que cambian solos
                if not fuera:
                    inf += "  comparar con un latido completo: identica fuera de la barra (en la barra, %d puntos del orbe y del reloj, que se mueven solos)\n" % len(dif)
                else:
                    xs, ys = [d % w for d in fuera], [d // w for d in fuera]
                    inf += "  comparar con un latido completo: %d puntos distintos fuera de la barra, en x=%d-%d y=%d-%d\n" % (len(fuera), min(xs), max(xs), min(ys), max(ys))
    print(inf, end="")
    if a.guarda:
        Path(a.guarda).write_text(inf)
    return 0


if __name__ == "__main__":
    sys.exit(main())
