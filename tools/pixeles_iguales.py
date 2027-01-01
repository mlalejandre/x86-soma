#!/usr/bin/env python3
"""SOMA_544_PIXELES_IGUALES: demuestra que un cambio no altera ni un pixel de lo que se ve (QEMU x86_64, Linux).

Uso:
  python3 tools/pixeles_iguales.py --guarda DIR          antes del cambio: guarda la referencia de cada pantalla
  python3 tools/pixeles_iguales.py --compara DIR         despues: compara con la referencia (sale con 1 si algo cambia)
  opciones: --escenarios vacio,dibujar,... | --todas | --fotos 4 | --diferencias DIR (guarda las pantallas distintas)

Arranca build/soma.iso con el reloj de la maquina virtual fijado (-rtc base=...), abre cada aplicacion con la misma orden que
tools/perfil_reposo.py, espera a que se asiente y hace varias capturas de pantalla seguidas con el monitor de QEMU. Lo que cambia
solo dentro de una misma ejecucion (un cursor que parpadea, una animacion) se marca como movil y no cuenta, con 2 pixeles de
margen; la hora de la barra tampoco cuenta. Todo lo demas tiene que ser identico a la referencia. Las capturas se guardan en PNG (sin Pillow: zlib de Python) y se pueden mirar.
Codigos de salida: 0 = identico, 1 = hay pantallas distintas, 2 = no se puede probar.
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import perfil_reposo as pr  # noqa: E402  (la lista de aplicaciones y el monitor de QEMU)

RELOJ = "2026-06-01T10:00:00"           # hora fija de la maquina virtual: la barra dice lo mismo en las dos ejecuciones
CPU = "qemu64,+smep,+smap"
POR_DEFECTO = ["vacio", "dibujar", "terminal", "monitor", "archivos", "ajustes", "calculadora", "hoja"]


# ---------------------------------------------------------------- imagenes (PPM de QEMU, PNG propio)
def lee_ppm(ruta):
    d = Path(ruta).read_bytes()
    partes, i = [], 0
    while len(partes) < 4:                                   # P6 ancho alto maximo, separados por espacios
        while d[i:i + 1].isspace():
            i += 1
        j = i
        while not d[j:j + 1].isspace():
            j += 1
        partes.append(d[i:j]); i = j
    i += 1
    if partes[0] != b"P6" or partes[3] != b"255":
        raise ValueError("captura no reconocida")
    w, h = int(partes[1]), int(partes[2])
    return w, h, d[i:i + w * h * 3]


def escribe_png(ruta, w, h, rgb, gris=False):
    c = 1 if gris else 3
    filas = b"".join(b"\x00" + rgb[y * w * c:(y + 1) * w * c] for y in range(h))
    def trozo(t, x):
        return struct.pack(">I", len(x)) + t + x + struct.pack(">I", zlib.crc32(t + x) & 0xFFFFFFFF)
    Path(ruta).write_bytes(b"\x89PNG\r\n\x1a\n" + trozo(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0 if gris else 2, 0, 0, 0))
                           + trozo(b"IDAT", zlib.compress(filas, 6)) + trozo(b"IEND", b""))


def lee_png(ruta):
    """Solo los PNG que escribe esta herramienta (8 bits, sin entrelazar, filtro 0 en cada fila)."""
    d = Path(ruta).read_bytes(); i = 8; datos = b""; w = h = tipo = 0
    while i < len(d):
        n = struct.unpack(">I", d[i:i + 4])[0]; t = d[i + 4:i + 8]; x = d[i + 8:i + 8 + n]; i += 12 + n
        if t == b"IHDR":
            w, h, _, tipo = struct.unpack(">IIBB", x[:10])
        elif t == b"IDAT":
            datos += x
    c = 1 if tipo == 0 else 3; crudo = zlib.decompress(datos); fila = w * c
    return w, h, b"".join(crudo[y * (fila + 1) + 1:(y + 1) * (fila + 1)] for y in range(h))


def movil(fotos):
    """Mascara (1 byte por pixel) de lo que cambia entre las capturas de una misma ejecucion."""
    w, h, base = fotos[0]
    m = bytearray(w * h)
    fila = 3 * w
    for _, _, f in fotos[1:]:
        if f == base:
            continue
        for y in range(h):                                   # fila a fila: casi todas son iguales
            o = y * fila
            if f[o:o + fila] == base[o:o + fila]:
                continue
            for x in range(w):
                q = o + 3 * x
                if f[q:q + 3] != base[q:q + 3]:
                    m[y * w + x] = 1
    return m


def ensancha(m, w, h, r=2):
    """La mascara de lo movil, ensanchada r pixeles: en cuatro capturas una animacion no pasa por todos sus pixeles (el borde del
    orbe de la barra se quedaba fuera alguna vez)."""
    o = bytearray(m)
    for p in [p for p in range(w * h) if m[p]]:
        x, y = p % w, p // w
        for yy in range(max(0, y - r), min(h, y + r + 1)):
            for xx in range(max(0, x - r), min(w, x + r + 1)):
                o[yy * w + xx] = 1
    return o


def sin_hora(m, w, h):
    """La hora de la barra no cuenta: el reloj de la maquina virtual esta fijado al arrancar, pero si un cambio hace el sistema mas
    rapido o mas lento llega a cada pantalla en otro minuto. Con la barra arriba (lo normal) esta a unos 90-150 px del borde derecho."""
    for y in range(min(h, 40)):
        for x in range(max(0, w - 160), max(0, w - 60)):
            m[y * w + x] = 1
    return m


def distintos(a, b, mascara, w, h):
    """Pixeles distintos fuera de la mascara y su rectangulo."""
    if a == b:
        return 0, None
    n = 0; x0 = y0 = 1 << 30; x1 = y1 = -1; fila = 3 * w
    for y in range(h):
        o = y * fila
        if a[o:o + fila] == b[o:o + fila]:
            continue
        for x in range(w):
            q = o + 3 * x
            if mascara[y * w + x] or a[q:q + 3] == b[q:q + 3]:
                continue
            n += 1
            x0 = min(x0, x); y0 = min(y0, y); x1 = max(x1, x); y1 = max(y1, y)
    return n, (x0, y0, x1 - x0 + 1, y1 - y0 + 1) if n else None


# ---------------------------------------------------------------- QEMU
def ordenes(escenarios, fotos, antes=""):
    c = ["@4000"] + [o.strip() for o in antes.split(";") if o.strip()]
    for e in escenarios:
        abrir = pr.APLICACIONES[e]
        if abrir:
            c.append(abrir)
        c += ["@4000", "echo PIX_FOTO " + e, "@%d" % (fotos * 900 + 1500), "cerrar todo", "@1500"]
    c.append("echo PIX_FIN")
    return "\n".join(c) + "\n"


def captura(escenarios, nfotos, memoria, cpu=CPU, antes=""):
    qemu = shutil.which("qemu-system-x86_64")
    root = Path.cwd()
    iso = root / "build" / "soma.iso"
    if not qemu or not iso.is_file():
        return None, "falta qemu-system-x86_64 o build/soma.iso (compila con 'make')"
    texto = ordenes(escenarios, nfotos, antes)
    if len(texto.encode()) >= 8000:
        return None, "demasiados escenarios para opt/soma/cmds (8 KiB): divide la lista"
    res = {}
    with tempfile.TemporaryDirectory(prefix="soma_pix_") as td:
        td = Path(td)
        disco, log, cf, mon = td / "hdd.img", td / "serie.log", td / "cmds.txt", td / "mon.sock"
        with open(disco, "wb") as f:
            f.truncate(64 * 1024 * 1024)
        cf.write_text(texto)
        proc = subprocess.Popen(
            [qemu, "-machine", "pc", "-cpu", cpu, "-m", memoria, "-no-reboot", "-cdrom", str(iso),
             "-smbios", "type=1,serial=soma-auto", "-rtc", "base=%s,clock=vm" % RELOJ,
             "-netdev", "user,id=n0,restrict=on", "-device", "virtio-net-pci,netdev=n0",
             "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
             "-serial", "file:%s" % log, "-display", "none", "-monitor", "unix:%s,server,nowait" % mon],
            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            m = pr.Monitor(mon)
            limite = time.time() + 120 + len(escenarios) * (nfotos + 14)
            hechos = set()
            while time.time() < limite and proc.poll() is None:
                t = log.read_text("utf-8", "replace") if log.exists() else ""
                if "KERNEL PANIC" in t:
                    return None, "panico durante la captura"
                pend = [e for e in escenarios if e not in hechos and ("\nPIX_FOTO %s\n" % e) in t]
                for e in pend:
                    fotos = []
                    for k in range(nfotos):
                        ruta = td / ("%s_%d.ppm" % (e, k))
                        m.s.sendall(("screendump %s\n" % ruta).encode()); m.lee()
                        for _ in range(50):
                            if ruta.exists() and ruta.stat().st_size > 1000:
                                break
                            time.sleep(0.05)
                        time.sleep(0.15)
                        fotos.append(lee_ppm(ruta))
                        time.sleep(0.7)
                    res[e] = fotos; hechos.add(e)
                if "\nPIX_FIN\n" in t and len(hechos) == len(escenarios):
                    break
                time.sleep(0.2)
        finally:
            proc.kill(); proc.wait()
    faltan = [e for e in escenarios if e not in res]
    if faltan:
        return None, "no se llego a capturar: " + ", ".join(faltan)
    return res, ""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--guarda", type=Path, help="carpeta donde guardar la referencia")
    g.add_argument("--compara", type=Path, help="carpeta con la referencia")
    ap.add_argument("--escenarios", default=",".join(POR_DEFECTO))
    ap.add_argument("--todas", action="store_true")
    ap.add_argument("--fotos", type=int, default=4, help="capturas por pantalla (para saber que es movil)")
    ap.add_argument("--memoria", default="512M")
    ap.add_argument("--cpu", default=CPU, help="procesador de QEMU (SOMA_1635: con \"max\", las mezclas AVX2)")
    ap.add_argument("--antes", default="", help="ordenes de la consola antes de empezar, separadas por ; (SOMA_1635)")
    ap.add_argument("--diferencias", type=Path, help="guarda aqui las pantallas que cambian")
    a = ap.parse_args()
    if not sys.platform.startswith("linux"):
        print("SKIP: solo Linux (monitor de QEMU por socket)"); return 2
    if a.compara:
        ref = a.compara
        indice = json.loads((ref / "indice.json").read_text()) if (ref / "indice.json").exists() else None
        if not indice:
            print("no hay referencia en", ref); return 2
        escenarios = indice["escenarios"]
    else:
        escenarios = list(pr.APLICACIONES) if a.todas else [e.strip() for e in a.escenarios.split(",") if e.strip()]
    for e in escenarios:
        if e not in pr.APLICACIONES:
            print("escenario desconocido:", e); return 2
    res, err = captura(escenarios, max(2, a.fotos), a.memoria, a.cpu, a.antes)
    if res is None:
        print("SKIP:" if "falta" in err else "FALLO:", err); return 2 if "falta" in err else 1
    if a.guarda:
        a.guarda.mkdir(parents=True, exist_ok=True)
        for e, fotos in res.items():
            w, h, rgb = fotos[0]
            escribe_png(a.guarda / (e + ".png"), w, h, rgb)
            escribe_png(a.guarda / (e + "_movil.png"), w, h, bytes(255 if v else 0 for v in movil(fotos)), gris=True)
        (a.guarda / "indice.json").write_text(json.dumps({"escenarios": escenarios, "reloj": RELOJ}, indent=1))
        for e, fotos in res.items():
            mv = sum(movil(fotos)); print("  %-12s guardado (%d pixeles moviles)" % (e, mv))
        print("REFERENCIA: %d pantallas en %s" % (len(res), a.guarda)); return 0
    malos = 0
    for e in escenarios:
        w, h, rgb = lee_png(ref / (e + ".png"))
        _, _, mref = lee_png(ref / (e + "_movil.png"))
        fotos = res[e]
        if (fotos[0][0], fotos[0][1]) != (w, h):
            print("  %-12s DISTINTA: la pantalla es %dx%d y la referencia %dx%d" % (e, fotos[0][0], fotos[0][1], w, h)); malos += 1; continue
        mascara = bytearray(1 if v else 0 for v in mref)
        for p, v in enumerate(movil(fotos)):
            if v:
                mascara[p] = 1
        mascara = sin_hora(ensancha(mascara, w, h), w, h)
        mejor = None
        for f in fotos:
            n, caja = distintos(rgb, f[2], mascara, w, h)
            if mejor is None or n < mejor[0]:
                mejor = (n, caja, f)
            if n == 0:
                break
        if mejor[0] == 0:
            print("  %-12s identica (%d pixeles moviles no cuentan)" % (e, sum(mascara)))
        else:
            malos += 1
            print("  %-12s DISTINTA: %d pixeles en x=%d y=%d %dx%d" % ((e, mejor[0]) + mejor[1]))
            if a.diferencias:
                a.diferencias.mkdir(parents=True, exist_ok=True)
                escribe_png(a.diferencias / (e + ".png"), w, h, mejor[2][2])
    print("PIXELES: %s" % ("IGUALES" if not malos else "%d pantallas distintas" % malos))
    return 1 if malos else 0


if __name__ == "__main__":
    raise SystemExit(main())
