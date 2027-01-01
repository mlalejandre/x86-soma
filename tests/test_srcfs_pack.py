#!/usr/bin/env python3
"""Pruebas del empaquetador SRCFS REAL (ejecutar.py::pack_sources) y generador de la imagen de la
prueba cruzada con el lector del kernel (tests/test_srcfs.c).

  python3 tests/test_srcfs_pack.py                    # pruebas unitarias del empaquetador
  python3 tests/test_srcfs_pack.py --emit IMG MANIFEST  # empaqueta src/ real en IMG (16 MiB) y escribe
                                                      # MANIFEST con 'nombre bytes' por archivo
La funcion se extrae de ejecutar.py y se ejecuta tal cual (no es una copia).
"""
import contextlib
import io
import re
import struct
import sys
import random
import tempfile
import zlib
import lzma
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTOR = 512
DISK = 16 * 1024 * 1024
fails = 0
checks = 0


def check(cond, msg):
    global fails, checks
    checks += 1
    if not cond:
        fails += 1
        print(f"  FALLO: {msg}")


def load_packer(src_dir: Path, hdd: Path):
    text = (ROOT / "ejecutar.py").read_text(encoding="utf-8")
    a = text.index("SRCFS_LBA = ")
    b = text.index("def pack_sources")
    end = b + len("def pack_sources")
    m = re.search(r"\n(?=\S)", text[end:])
    ns = dict(Path=Path, SECTOR=SECTOR, SRC_DIR=src_dir, ALLOWED_EXT={".c", ".h", ".s"}, HDD=hdd)
    exec(text[a:end + m.start()], ns)
    return ns


def pack(src_dir: Path, arch=None):
    hdd = src_dir.parent / "hdd.img"
    hdd.write_bytes(b"\0" * DISK)
    ns = load_packer(src_dir, hdd)
    ns["PACK_ARCH"] = arch                                          # SOMA_451_PARTITURAS: la de la imagen (None = todas)
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        ns["pack_sources"]()
    return ns, hdd, buf.getvalue()


def read_image(hdd: Path, ns):
    """Lee la imagen como lo hace el kernel (srcfs.c)."""
    d = hdd.read_bytes()
    base = ns["SRCFS_LBA"] * SECTOR
    idx = d[base:base + ns["SRCFS_INDEX_SECTORS"] * SECTOR]
    if idx[:8] == b"SRCFSv03":                  # SOMA_453_SRCFS_LZMA: bloques LZMA
        count, nb, tl, ts = struct.unpack_from("<IIII", idx, 8)
        tabla = d[tl * SECTOR:(tl + ts) * SECTOR]
        bloques = []
        for b in range(nb):
            pos, cs, os_, met, crc = struct.unpack_from("<IIIII", tabla, b * 32)
            raw = d[pos:pos + cs]
            if met & 255 == 2:
                pr = met >> 8
                f = [{"id": lzma.FILTER_LZMA1, "lc": pr % 9, "lp": pr // 9 % 5, "pb": pr // 45, "dict_size": 1 << 26}]
                data = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=f).decompress(raw, max_length=os_)
            elif met & 255 == 1:
                data = zlib.decompress(raw)
            else:
                data = raw
            if zlib.crc32(data[:os_]) != crc:
                return None                     # el kernel tambien lo rechaza
            bloques.append((pos, cs, data[:os_]))
        out = {}
        for i in range(1, min(count, ns["SRCFS_INDEX_SECTORS"] * SECTOR // 64 - 1) + 1):
            e = idx[i * 64:(i + 1) * 64]
            name = e[:48].split(b"\0")[0].decode()
            b, size, off, flags = struct.unpack_from("<IIII", e, 48)
            pos, cs, data = bloques[b]
            out[name] = (pos // SECTOR, cs + pos % SECTOR, data[off:off + size])   # (lba del bloque, bytes desde ese sector, contenido)
        return out
    if idx[:8] not in (b"SRCFSv01", b"SRCFSv02"):
        return None
    v2 = idx[:8] == b"SRCFSv02"
    count = struct.unpack_from("<I", idx, 8)[0]
    cap = ns["SRCFS_INDEX_SECTORS"] * SECTOR // 64 - 1
    out = {}
    for i in range(1, min(count, cap) + 1):
        e = idx[i * 64:(i + 1) * 64]
        name = e[:48].split(b"\0")[0].decode()
        lba, size = struct.unpack_from("<II", e, 48)
        csize, flags = struct.unpack_from("<II", e, 56) if v2 else (size, 0)
        raw = d[lba * SECTOR:lba * SECTOR + csize]
        if flags >> 8 & 511:                    # SOMA_426_SRCFS: empieza a mitad de su sector
            raw = d[lba * SECTOR + (flags >> 8 & 511):lba * SECTOR + (flags >> 8 & 511) + csize]
        data = zlib.decompress(raw) if flags & 1 else raw
        out[name] = (lba, csize, data)          # PARCHE 140: (lba, bytes guardados en disco, contenido original)
    return out


def tree(base: Path, files: dict):
    for rel, data in files.items():
        p = base / "src" / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    return base / "src"


def test_muchos_archivos():
    with tempfile.TemporaryDirectory() as td:
        files = {f"d{i % 7}/f{i:03d}.c": (b"int x%d;\n" % i) * (1 + i * 5) for i in range(100)}
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        check(img is not None and len(img) == 100, f"deberian empaquetarse 100 archivos (hay {len(img or {})})")
        check("AVISO" not in log, "sin avisos con 100 archivos")
        bad = [n for n, (_, _, data) in (img or {}).items() if data != files[n]]
        check(not bad, f"contenido distinto en {bad[:3]}")
        first = min(l for l, _, _ in img.values())
        tsec = struct.unpack_from("<I", hdd.read_bytes(), ns["SRCFS_LBA"] * SECTOR + 20)[0]   # SOMA_453_SRCFS_LZMA: tras el indice va la tabla de bloques
        check(first == ns["SRCFS_LBA"] + ns["SRCFS_INDEX_SECTORS"] + tsec, "los datos empiezan justo tras el indice y la tabla de bloques")


def test_tope_de_entradas():
    with tempfile.TemporaryDirectory() as td:
        files = {f"m/f{i:04d}.h": b"x\n" for i in range(1100)}   # SOMA_267_SRCFS: mas que las 1023 entradas
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        cap = ns["SRCFS_INDEX_SECTORS"] * SECTOR // 64 - 1
        check(cap == 1023, f"capacidad del indice = 1023 (es {cap})")   # SOMA_267_SRCFS
        check(len(img) == cap, f"se empaquetan exactamente {cap} (hay {len(img)})")
        check("solo caben" in log, "avisa de que no caben todos")


def test_tablas_de_datos_se_omiten_primero():
    with tempfile.TemporaryDirectory() as td:
        r = random.Random(5)                                       # PARCHE 140: datos incompresibles (si no, con zlib todo cabria)
        files = {"fonts/glifos.h": r.randbytes(3 * 1024 * 1024)}
        for i in range(10):
            files[f"core/c{i}.c"] = r.randbytes(300 * 1024)          # 3 MiB de codigo
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        check("fonts/glifos.h" not in img, "la tabla de datos se omite si no cabe todo")
        check(all(f"core/c{i}.c" in img for i in range(10)), "todo el codigo se conserva")
        check("se omite fonts/glifos.h" in log, "lo avisa")


def test_nunca_fuera_de_la_region():
    with tempfile.TemporaryDirectory() as td:
        r = random.Random(6)
        files = {f"core/g{i}.c": r.randbytes(1024 * 1024) for i in range(6)}  # 6 MiB de codigo incompresible
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        limit = ns["SRCFS_LIMIT_LBA"]
        check(all(l + (s + SECTOR - 1) // SECTOR <= limit for l, s, _ in img.values()),
              "ningun archivo termina mas alla de SRCFS_LIMIT_LBA")
        raw = hdd.read_bytes()
        check(raw[limit * SECTOR:] == b"\0" * (DISK - limit * SECTOR), "nada escrito tras la region SRCFS")
        check(0 < len(img) < 6, f"se empaqueta lo que cabe (hay {len(img)} de 6)")
        check("sin espacio" in log, "lo avisa")


def test_compresion():
    """PARCHE 140 / SOMA_453_SRCFS_LZMA: lo compresible se guarda comprimido (y se recupera igual); un bloque incompresible, tal cual."""
    with tempfile.TemporaryDirectory() as td:
        r = random.Random(7)
        files = {"a/texto.c": b"int x = 1; /* comentario */\n" * 4000, "a/ruido.h": r.randbytes(5000), "a/vacio.c": b""}
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        check(img is not None and all(img[n][2] == files[n] for n in files), "contenido identico tras comprimir")
        check(img["a/texto.c"][1] < 5000 + len(files["a/texto.c"]) // 10, f"el texto se comprime (su bloque: {img['a/texto.c'][1]} bytes)")
        check(hdd.read_bytes()[ns["SRCFS_LBA"] * SECTOR:][:8] == b"SRCFSv03", "formato v03 (bloques LZMA)")
    with tempfile.TemporaryDirectory() as td:
        r = random.Random(8)
        files = {"a/ruido.h": r.randbytes(5000)}
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        check(img["a/ruido.h"][2] == files["a/ruido.h"] and img["a/ruido.h"][1] == 5000, "un bloque incompresible se guarda tal cual")


def test_bloques():
    """SOMA_453_SRCFS_LZMA: los archivos van en bloques de ~512 KiB por orden de ruta; uno mayor, solo en el suyo."""
    with tempfile.TemporaryDirectory() as td:
        r = random.Random(9)
        files = {f"b/f{i:03d}.c": (b"/* archivo %d */ int f%d(void) { return %d; }\n" % (i, i, i)) * (200 + r.randrange(4000)) for i in range(60)}
        files["fonts/grande.h"] = b"0x12, 0x34, 0x56,\n" * 70000
        ns, hdd, log = pack(tree(Path(td), files))
        img = read_image(hdd, ns)
        check(all(img[n][2] == files[n] for n in files), "todo se recupera igual")
        d = hdd.read_bytes(); base = ns["SRCFS_LBA"] * SECTOR
        nb = struct.unpack_from("<I", d, base + 12)[0]
        total = sum(len(v) for v in files.values())
        check(nb >= total // (512 * 1024) and nb <= total // (512 * 1024) + 3, f"bloques de ~512 KiB ({nb} para {total // 1024} KiB)")
        grande = [n for n in img if img[n][:2] == img["fonts/grande.h"][:2]]
        check(grande == ["fonts/grande.h"], "el archivo grande va solo en su bloque")
        check("LZMA" in log, "lo dice")


def test_fuentes_reales():
    # SOMA_451_PARTITURAS: como ejecutar.py (PARCHE 047), la imagen de cada arquitectura lleva solo su arch/; con las dos juntas
    # (una imagen que no se hace nunca) ya no cabia todo
    for arch in ("x86_64", "aarch64"):
        fuentes_reales_arch(arch)


def fuentes_reales_arch(arch):
    src = ROOT / "src"
    if not src.is_dir():
        return
    ns, hdd, log = pack(src, arch)
    img = read_image(hdd, ns)
    reales = [p for p in src.rglob("*") if p.is_file() and p.suffix.lower() in {".c", ".h", ".s"}
              and not (len(p.relative_to(src).parts) >= 2 and p.relative_to(src).parts[0] == "arch" and p.relative_to(src).parts[1] != arch)]
    # SOMA_836_FUENTES_RESPALDO: desde el 836 las fuentes llegan siempre en el modulo de arranque, en las dos arquitecturas (x86_64:
    # GRUB, 607; aarch64: en una direccion fija, srcfs_temprano). Esta region del disco es solo un respaldo "lo que quepa": ya no se
    # exige que quepa todo el codigo (antes se exigia y habia que ir sacando cosas a SRCFS_LOW_PRIORITY, como en el 779 y el 833).
    # Lo que si se exige: que el modulo lleve todas las fuentes (abajo), que el respaldo no se salga de su region (aqui, mirando de
    # verdad donde acaba el ultimo bloque), que lo que lleva este bien y que el nucleo este (core/mem.c).
    modulo_completo(arch, reales)
    fuera = [c for c in reales if c.relative_to(src).as_posix() not in (img or {})]
    print(f"  srcfs ({arch}): {len(img or {})} de {len(reales)} archivos en la region del disco (respaldo; {len(fuera)} solo en el modulo)")
    check(img is not None and "core/mem.c" in img, "core/mem.c esta en el respaldo")
    # SOMA_1628_BSS_PEREZOSO: de lo que no son tablas de datos solo puede faltar apps/ (lo demas, el nucleo y los controladores, siempre)
    sin = [n for n in (c.relative_to(src).as_posix() for c in fuera) if not n.startswith("apps/") and not n.startswith(ns["SRCFS_LOW_PRIORITY"])]
    check(not sin, f"fuera de apps/ no falta nada en el respaldo: {sin[:4]}")
    raw = hdd.read_bytes(); L = ns["SRCFS_LBA"]
    _, nb, tl, ts = struct.unpack_from("<IIII", raw, L * SECTOR + 8)
    fin = max((struct.unpack_from("<II", raw, tl * SECTOR + i * 32)[0] + struct.unpack_from("<II", raw, tl * SECTOR + i * 32)[1] for i in range(nb)), default=0)
    limite = ns["SRCFS_LIMIT_LBA"] * SECTOR
    print(f"  srcfs ({arch}): el respaldo acaba en el byte {fin} de {limite} ({(limite - fin) // 1024} KiB libres)")
    check(fin <= limite and raw[limite:limite + 65536] == b"\0" * min(65536, len(raw) - limite), "el respaldo no se sale de su region (BIGFS va detras)")
    bad = [n for n, (_, _, data) in img.items() if data != (src / n).read_bytes()]
    check(not bad, f"contenido distinto en {bad[:3]}")


def modulo_completo(arch, reales):
    """SOMA_750_GITHUB: el modulo de arranque (tools/srcfs_modulo.py, SRCFSv04) lleva TODAS las fuentes de la arquitectura."""
    import subprocess
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "fuentes.srcfs"
        r = subprocess.run([sys.executable, str(ROOT / "tools" / "srcfs_modulo.py"), str(out), "--arch", arch], capture_output=True, text=True)
        check(r.returncode == 0 and out.exists(), f"el modulo de arranque de {arch} se hace ({r.stderr.strip()[-200:]})")
        if not out.exists():
            return
        d = out.read_bytes(); cnt = struct.unpack_from("<I", d, 8)[0]
        nombres = {d[i * 64:i * 64 + 48].split(b"\0")[0].decode() for i in range(1, cnt + 1)}
        faltan = [p.relative_to(ROOT / "src").as_posix() for p in reales if p.relative_to(ROOT / "src").as_posix() not in nombres]
        check(d[:8] == b"SRCFSv04" and not faltan, f"el modulo de arranque de {arch} lleva todas las fuentes ({cnt}; faltan {faltan[:3]})")


def test_modulo_en_cada_arranque():
    """SOMA_836_FUENTES_RESPALDO: como la region del disco ya es solo respaldo, el modulo tiene que llegar en TODOS los arranques."""
    txt = lambda r: (ROOT / r).read_text(encoding="utf-8", errors="replace")
    mk, g, gt = txt("Makefile"), txt("grub/grub.cfg"), txt("grub/grub-t480s.cfg")
    for nombre, cfg, orden in (("ISO", g, "module "), ("T480s", gt, "module2 ")):
        entradas = cfg.count("multiboot ") + cfg.count("multiboot2 ")       # las que arrancan el nucleo (no las que encadenan otra version)
        check(entradas > 0 and cfg.count(orden + "/boot/fuentes.srcfs fuentes.srcfs") >= entradas, f"{nombre}: cada entrada que arranca el nucleo carga fuentes.srcfs ({entradas})")
    check("cp $(BUILD)/fuentes.srcfs $(BUILD)/isodir/boot/fuentes.srcfs" in mk and "cp $(BUILD)/fuentes.srcfs $(BUILD)/isodir-t480s/boot/fuentes.srcfs" in mk
          and '"boot/fuentes.srcfs=$(BUILD)/fuentes.srcfs"' in mk, "fuentes.srcfs va en la ISO, en la del T480s y en el pendrive (BOOTX64.EFI)")
    plat = txt("src/arch/aarch64/platform.h"); sc = txt("src/fs/srcfs.c"); k = txt("src/core/kernel.c")
    check("#define SOMA_SRCFS_MOD_ADDR  0x4F000000UL" in plat and "#define SOMA_SRCFS_MOD_ADDR  0x30000000UL" in plat, "aarch64: direccion fija del modulo (QEMU y Pi 5)")
    for r in ("ejecutar.py", "tools/prueba_aarch64.py", "tools/boot_smoke.py"):
        check("addr=0x4F000000,force-raw=on" in txt(r), f"{r}: QEMU aarch64 deja el modulo en 0x4F000000")
    check("initramfs fuentes.srcfs 0x30000000" in txt("tools/pi5/pi5.py") and 'd.add_file("fuentes.srcfs"' in txt("tools/pi5/pi5.py"), "Pi 5: config.txt y la tarjeta llevan el modulo")
    check("srcfs_temprano();" in k and k.find("srcfs_temprano();") < k.find("thread_init();"), "aarch64: se copia al monton antes de crear las pilas de los hilos")
    check("uint32_t n = le32(p + 28);" in sc and 'index[28:32] = struct.pack("<I"' in txt("tools/srcfs_modulo.py"), "el modulo dice su longitud (byte 28)")


def emit(img_path: Path, manifest: Path):
    src = ROOT / "src"
    ns, hdd, log = pack(src, "x86_64")                              # SOMA_453_SRCFS_LZMA: como la imagen de x86_64 de ejecutar.py
    img_path.parent.mkdir(parents=True, exist_ok=True)
    img_path.write_bytes(hdd.read_bytes())
    img = read_image(hdd, ns)
    manifest.write_text("".join(f"{n} {len(d)}\n" for n, (_, _, d) in sorted(img.items())))
    print(f"[srcfs] imagen de prueba: {len(img)} fuentes -> {img_path}")


def main():
    if len(sys.argv) >= 4 and sys.argv[1] == "--emit":
        emit(Path(sys.argv[2]), Path(sys.argv[3]))
        return 0
    for t in (test_muchos_archivos, test_tope_de_entradas, test_tablas_de_datos_se_omiten_primero,
              test_nunca_fuera_de_la_region, test_compresion, test_bloques, test_fuentes_reales, test_modulo_en_cada_arranque):
        t()
    print(f"[srcfs-pack] {checks} comprobaciones, {fails} fallos")
    return 1 if fails else 0


if __name__ == "__main__":
    raise SystemExit(main())
