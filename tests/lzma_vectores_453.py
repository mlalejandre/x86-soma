#!/usr/bin/env python3
"""SOMA_453_SRCFS_LZMA: vectores de prueba para tests/test_lzma_453.c, hechos con el LZMA de la biblioteca de Python (liblzma, el de xz).
  python3 tests/lzma_vectores_453.py SALIDA
Formato: "LZV1" u32 n; y por vector: u32 props, u32 tam, u32 ctam, datos, comprimido."""
import lzma, random, struct, sys, pathlib

def comp(d, lc=3, lp=0, pb=0, dic=1 << 20, preset=9 | lzma.PRESET_EXTREME):
    f = [{"id": lzma.FILTER_LZMA1, "preset": preset, "dict_size": dic, "lc": lc, "lp": lp, "pb": pb}]
    return (pb * 5 + lp) * 9 + lc, lzma.compress(d, format=lzma.FORMAT_RAW, filters=f)

r = random.Random(453)
vs = []
casos = [b"", b"a", b"abc" * 1000, bytes(range(256)) * 40, r.randbytes(70000), b"\0" * 200000,
         bytes(r.choice(b"ab") for _ in range(50000)), "Hola, partituras y fuentes: ñandú\n".encode() * 3000]
raiz = pathlib.Path(__file__).resolve().parent.parent
for p in sorted(raiz.glob("src/fs/*.c"))[:6] + sorted(raiz.glob("src/apps/partitura*.c")):
    casos.append(p.read_bytes())
for i, d in enumerate(casos):
    vs.append(comp(d) + (d,))
    vs.append(comp(d, lc=i % 5, lp=(i // 5) % 2 if i % 5 < 4 else 0, pb=i % 5, dic=4096 if i % 3 == 0 else 1 << 16, preset=i % 10) + (d,))
grande = b"".join(p.read_bytes() for p in sorted(raiz.glob("src/apps/*.c"))[:40])
vs.append(comp(grande, dic=1 << 22) + (grande,))
with open(sys.argv[1], "wb") as f:
    f.write(b"LZV1" + struct.pack("<I", len(vs)))
    for props, c, d in vs:
        f.write(struct.pack("<III", props, len(d), len(c)) + d + c)
print(f"[lzma] {len(vs)} vectores -> {sys.argv[1]}")
