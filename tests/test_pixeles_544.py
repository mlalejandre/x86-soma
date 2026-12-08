#!/usr/bin/env python3
"""SOMA_544_PIXELES_IGUALES: prueba (sin QEMU) de la comparacion de tools/pixeles_iguales.py: PNG de ida y vuelta, lo movil y
que un solo pixel distinto se detecta (y uno movil no)."""
import sys
sys.dont_write_bytecode = True                     # no deja tools/__pycache__ (revertir el parche deja el arbol identico)
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import pixeles_iguales as px  # noqa: E402

fallos = 0


def ok(c, msg):
    global fallos
    if not c:
        fallos += 1
        print("FALLO:", msg)


W, H = 64, 40
base = bytearray(b"\x10\x20\x30" * (W * H))
for x in range(5, 20):                             # una "ventana"
    for y in range(5, 15):
        base[3 * (y * W + x):3 * (y * W + x) + 3] = b"\xc0\xc0\xc0"
base = bytes(base)


def con(px_, xy, rgb):
    b = bytearray(px_)
    x, y = xy
    b[3 * (y * W + x):3 * (y * W + x) + 3] = rgb
    return bytes(b)


with tempfile.TemporaryDirectory() as td:
    p = Path(td) / "a.png"
    px.escribe_png(p, W, H, base)
    w, h, r = px.lee_png(p)
    ok((w, h, r) == (W, H, base), "PNG de ida y vuelta (color)")
    g = bytes((i * 7) & 255 for i in range(W * H))
    px.escribe_png(p, W, H, g, gris=True)
    ok(px.lee_png(p) == (W, H, g), "PNG de ida y vuelta (gris)")
    ppm = Path(td) / "b.ppm"
    ppm.write_bytes(b"P6\n%d %d\n255\n" % (W, H) + base)
    ok(px.lee_ppm(ppm) == (W, H, base), "PPM de QEMU")

# un cursor que parpadea en (30, 30): movil
fotos = [(W, H, base), (W, H, con(base, (30, 30), b"\xff\xff\xff")), (W, H, base)]
m = px.movil(fotos)
ok(sum(m) == 1 and m[30 * W + 30] == 1, "lo que cambia entre capturas es movil")
n, caja = px.distintos(base, con(base, (30, 30), b"\x00\x00\x00"), m, W, H)
ok(n == 0, "un pixel movil no cuenta")
n, caja = px.distintos(base, con(base, (7, 8), b"\xc0\xc0\xc1"), m, W, H)
ok(n == 1 and caja == (7, 8, 1, 1), "un solo pixel con una unidad de diferencia se detecta: %r %r" % (n, caja))
ok(px.distintos(base, base, m, W, H) == (0, None), "iguales")
e = px.ensancha(m, W, H)
ok(e[30 * W + 32] == 1 and e[30 * W + 33] == 0 and sum(e) == 25, "lo movil se ensancha 2 pixeles")
G = bytearray(1920 * 50); px.sin_hora(G, 1920, 50)
ok(G[10 * 1920 + 1830] == 1 and G[10 * 1920 + 1700] == 0 and G[45 * 1920 + 1830] == 0, "la hora de la barra no cuenta")
ok("sleep" not in px.ordenes(["vacio", "dibujar"], 4) and "paint" in px.ordenes(["dibujar"], 4), "ordenes con esperas @ms")

print("test_pixeles_544: %s" % ("OK" if not fallos else "%d FALLOS" % fallos))
sys.exit(1 if fallos else 0)
