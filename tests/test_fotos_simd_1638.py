#!/usr/bin/env python3
"""SOMA_1638_FOTOS_SIMD: los decodificadores de JPEG, PNG y DEFLATE con sus caminos rapidos y sin ellos tienen que escribir lo mismo.
   test_fotos_simd_1638.py RAPIDO LENTO   (los dos programas de tests/test_fotos_simd_1638.c)"""
import glob
import random
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

rapido, lento = sys.argv[1:3]
fotos = sorted(glob.glob("tests/datos/img_844/*.jpg") + glob.glob("tests/datos/img_844/*.png"))
if len(fotos) < 20:
    print("FALLO: faltan las imagenes de tests/datos/img_844"); sys.exit(1)
mal = 0
with tempfile.TemporaryDirectory(prefix="soma_1638_") as td:
    az = random.Random(1638); z = []
    texto = b"".join(Path(p).read_bytes() for p in ("src/apps/web_inflate.c", "src/core/mem.h"))
    datos = [b"", b"a", texto, texto * 5, bytes(az.randrange(256) for _ in range(70000)), b"\0" * 200000, b"ab" * 40000, b"abcdefg" * 9000,
             bytes(az.choice(b"  etaoinSHRDLU\n") for _ in range(120000)), bytes((i * i >> 7) & 255 for i in range(90000))]
    sueltos = {}
    for i, d in enumerate(datos):
        for nivel in (0, 1, 6, 9):
            for est in (zlib.Z_DEFAULT_STRATEGY, zlib.Z_HUFFMAN_ONLY, zlib.Z_FIXED, zlib.Z_RLE):
                c = zlib.compressobj(nivel, zlib.DEFLATED, az.choice((9, 12, 15)), 8, est); r = c.compress(d) + c.flush()
                p = Path(td) / ("%02d_%d_%d.z" % (i, nivel, est)); p.write_bytes(r); z.append(str(p)); sueltos[str(p)] = d
    todos = fotos + z
    sal = [subprocess.run([x] + todos, capture_output=True, text=True) for x in (rapido, lento)]
    for s, n in zip(sal, ("rapido", "lento")):
        if s.returncode:
            print("FALLO: el %s sale con %d\n%s" % (n, s.returncode, s.stderr[-1500:])); mal += 1
    a, b = (s.stdout.split("\n") for s in sal)
    if a != b:
        k = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
        print("FALLO: linea %d: rapido %r, lento %r" % (k, a[k:k + 1], b[k:k + 1])); mal += 1
    # y los enteros, contra lo que se comprimio
    def huella(d):
        h = 1469598103934665603
        for v in d:
            h = (h ^ v) * 1099511628211 & 0xFFFFFFFFFFFFFFFF
        return h
    sec = "\n".join(a).split("== ")[1:]; h = {}
    for p, t in zip(todos, sec):
        if p in sueltos:
            d = sueltos[p]; h.setdefault(id(d), huella(d)); esp = "zlib 0 %d %016x" % (len(d), h[id(d)])
            if t.split("\n")[1] != esp:
                print("FALLO:", p, t.split("\n")[1], "y tenia que ser", esp); mal += 1
    print("test_fotos_simd_1638: %d imagenes y %d trozos, %d decodificaciones iguales, %d fallos" % (len(fotos), len(z), len(a), mal))
sys.exit(1 if mal else 0)
