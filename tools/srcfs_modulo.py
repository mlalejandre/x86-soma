#!/usr/bin/env python3
"""SOMA_607_FUENTES: empaqueta las fuentes de SOMA (src/) como modulo de arranque de GRUB (fuentes.srcfs, formato SRCFSv04).

El nucleo lo encuentra en memoria al arrancar (src/fs/srcfs.c) y lo usa en lugar de la region SRCFS del disco, que tiene 4 MiB
y un indice de 1023 entradas. El modulo va con el nucleo (en la ISO y dentro de BOOTX64.EFI), asi que en el pendrive las fuentes
estan siempre y coinciden con la version que arranca; antes, en el pendrive la region quedaba vacia.

Formato: el de SRCFSv03 (ejecutar.py, _pack_bloques) con la imagen empezando en el LBA virtual 8192 y un campo mas en la cabecera:
    "SRCFSv04" u32 count, u32 nbloques, u32 lba de la tabla, u32 sectores de la tabla, u32 sectores del indice,
    u32 bytes de toda la imagen (SOMA_836_FUENTES_ARM; 0 en las de antes)
Entradas de 64 bytes: name[48], u32 bloque, u32 tamano, u32 donde empieza dentro del bloque, u32 flags (4).
Bloques de ~512 KiB con LZMA crudo (o zlib si no hay lzma), con CRC-32 de lo descomprimido.

    python3 tools/srcfs_modulo.py build/x86_64/fuentes.srcfs [--arch x86_64]
Solo reescribe el archivo si cambia (make no rehace la ISO sin motivo)."""
import argparse, hashlib, os, struct, sys, zlib
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
SRC = RAIZ / "src"
EXT = {".c", ".h", ".s"}
SECTOR = 512
BASE_LBA = 8192
BLOQUE = 512 * 1024
BLOQUES_MAX = 256                       # SRCFS_BLOQUES_MAX de srcfs.c
NOMBRE_MAX = 47


def comprime(raw: bytes):
    try:
        import lzma
        dic = 4096
        while dic < len(raw) and dic < (64 << 20):
            dic <<= 1
        f = [{"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "dict_size": dic, "lc": 3, "lp": 0, "pb": 0}]
        z, met, props = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=f), 2, 3
    except ImportError:
        z, met, props = zlib.compress(raw, 9), 1, 0
    if len(z) >= len(raw):
        return 0, 0, raw
    return met, props, z


def archivos(arch):
    out = []
    for p in sorted(SRC.rglob("*")):
        if not p.is_file() or p.suffix.lower() not in EXT:
            continue
        partes = p.relative_to(SRC).parts
        if arch and len(partes) >= 2 and partes[0] == "arch" and partes[1] != arch:
            continue
        out.append(p)
    return out


def empaqueta(arch="x86_64"):
    fs = archivos(arch)
    nombres = [p.relative_to(SRC).as_posix() for p in fs]
    largos = [n for n in nombres if len(n.encode()) > NOMBRE_MAX]
    if largos:
        raise SystemExit(f"[SRCFS] rutas de mas de {NOMBRE_MAX} bytes: {largos[:3]}")
    datos = [p.read_bytes() for p in fs]
    bloques, cur, n = [], [], 0
    for i, d in enumerate(datos):
        if len(d) >= BLOQUE:
            if cur:
                bloques.append(cur)
            bloques.append([i]); cur, n = [], 0
            continue
        if cur and n + len(d) > BLOQUE:
            bloques.append(cur); cur, n = [], 0
        cur.append(i); n += len(d)
    if cur:
        bloques.append(cur)
    if len(bloques) > BLOQUES_MAX:
        raise SystemExit(f"[SRCFS] {len(bloques)} bloques; el nucleo admite {BLOQUES_MAX}")
    from concurrent.futures import ThreadPoolExecutor
    crudos = [b"".join(datos[i] for i in b) for b in bloques]
    with ThreadPoolExecutor(max_workers=max(1, min(16, os.cpu_count() or 1))) as ex:
        comp = list(ex.map(comprime, crudos))
    isect = -(-(len(fs) + 1) * 64 // SECTOR)
    isect += (-isect) % 8 + 8                          # algo de margen, multiplo de 8
    tsec = max(1, -(-len(bloques) * 32 // SECTOR))
    tabla_lba = BASE_LBA + isect
    datos_byte = (tabla_lba + tsec) * SECTOR
    index = bytearray(isect * SECTOR)
    index[0:8] = b"SRCFSv04"
    index[8:28] = struct.pack("<IIIII", len(fs), len(bloques), tabla_lba, tsec, isect)
    tabla = bytearray(tsec * SECTOR)
    cuerpo = bytearray()
    e = 0
    for nb, (bl, (met, props, z), raw) in enumerate(zip(bloques, comp, crudos)):
        tabla[nb * 32:nb * 32 + 32] = struct.pack("<IIIII12x", datos_byte + len(cuerpo), len(z), len(raw), met | props << 8,
                                                  zlib.crc32(raw))
        cuerpo += z
        off = 0
        for i in bl:
            e += 1
            nm = nombres[i].encode()
            index[e * 64:e * 64 + len(nm)] = nm
            index[e * 64 + 48:e * 64 + 64] = struct.pack("<IIII", nb, len(datos[i]), off, 4)
            off += len(datos[i])
    cuerpo += b"\0" * (-len(cuerpo) % SECTOR)
    index[28:32] = struct.pack("<I", len(index) + len(tabla) + len(cuerpo))   # SOMA_836_FUENTES_ARM: la longitud total (aarch64 la copia)
    img = bytes(index + tabla + cuerpo)
    return img, len(fs), len(bloques), sum(len(d) for d in datos)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("salida")
    ap.add_argument("--arch", default="x86_64")
    a = ap.parse_args()
    img, n, nb, orig = empaqueta(a.arch)
    sal = Path(a.salida)
    if sal.exists() and hashlib.sha256(sal.read_bytes()).digest() == hashlib.sha256(img).digest():
        return 0
    sal.parent.mkdir(parents=True, exist_ok=True)
    tmp = sal.with_suffix(".tmp")
    tmp.write_bytes(img)
    os.replace(tmp, sal)
    print(f"[SRCFS] {sal}: {n} fuentes en {nb} bloques ({orig // 1024} KiB -> {len(img) // 1024} KiB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
