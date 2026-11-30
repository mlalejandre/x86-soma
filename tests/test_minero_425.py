#!/usr/bin/env python3
"""SOMA_425_MINERO: buscar por firmas solo en lo libre de un volumen (src/core/minero_libre.c), con ASan/UBSan.

En ext4, NTFS, FAT32, FAT16 y exFAT de 64 MiB, cada uno con un archivo que sigue ahi (una foto y un PDF) y otros que ya no:
  - ext4 (mke2fs -d y debugfs rm) y FAT (mcopy y mdel): archivos borrados de verdad;
  - NTFS (mkntfs y ntfscp) y exFAT (el de SOMA): fotos escritas a mano en sitios libres (ntfscluster confirma que lo son).
Se comprueba que:
  - lo que el mapa da por libre es lo mismo que dicen las herramientas de cada sistema (dumpe2fs, ntfsinfo, fsck.vfat) o el
    lector de exFAT de SOMA;
  - buscando solo en lo libre salen los borrados, enteros y BUENOS, y no los que siguen;
  - buscando en todo salen todos.
Sin mkfs.vfat/mtools, mkntfs/ntfs-3g o e2fsprogs, se salta ese sistema (y se dice). Con grupos de 8 MiB los archivos de mke2fs
salen troceados, asi que en esa variante solo se compara la cuenta de lo libre."""
import os, random, re, shutil, struct, subprocess, sys, tempfile, zlib
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tests"))
import test_minero_418 as B  # noqa: E402

CC = B.CC


def herramienta(n):
    for d in ("", "/sbin/", "/usr/sbin/"):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p: return p
    return None


def run(a, **k):
    return subprocess.run([herramienta(a[0])] + a[1:], capture_output=True, text=True, **k)


def compila(td):
    exe = os.path.join(td, "t425")
    fuentes = ["tests/test_minero_425.c", "src/core/minero_libre.c", "src/core/minero_firmas.c", "src/core/minero_rec.c", "src/core/minero_core.c",
               "src/core/ntfs.c", "src/core/ext4.c", "src/core/fat.c", "src/core/exfat.c"]
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-D_FILE_OFFSET_BITS=64",
                        "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe], capture_output=True, text=True)
    hx = os.path.join(td, "t413")
    r2 = subprocess.run([CC, "-std=gnu11", "-O1", "-D_FILE_OFFSET_BITS=64", "-iquote", os.path.join(RAIZ, "src/core"), os.path.join(RAIZ, "tests/test_minero_413.c")] +
                        [os.path.join(RAIZ, "src/core", n + ".c") for n in ("minero_core", "ntfs", "ext4", "fat", "exfat")] + ["-o", hx], capture_output=True, text=True)
    if r.returncode or r2.returncode:
        print((r.stderr + r2.stderr)[-2000:])
        if os.environ.get("HOST_REF"): sys.exit("no compila test_minero_425.c")
        print("== test_minero_425: no compila en este equipo (sin ASan?): SE OMITE"); sys.exit(0)
    return exe, hx


def corre(exe, *a):
    r = subprocess.run([exe] + [str(x) for x in a], capture_output=True, timeout=600)
    err = r.stderr.decode("utf-8", "replace")
    if "AddressSanitizer" in err or "runtime error" in err: B.ck(False, "%s: %s" % (a, err[-1500:]))
    return r.stdout.decode("utf-8", "replace")


def crcs(o, estado="bueno"):
    return {l.split("\t")[2] for l in o.splitlines() if l.count("\t") == 3 and l.split("\t")[0] == estado}


def libres(o):
    m = re.search(r"LIBRES (\d+)", o)
    return int(m.group(1)) if m else -1


def mira(nombre, exe, img, siguen, borrados, libres_ref, solo_libres=False):
    ol = corre(exe, img, "--libre"); ot = corre(exe, img, "--todo")
    if ol.startswith("NO"): B.ck(False, "%s: %s" % (nombre, ol.strip())); return
    if solo_libres:                                                    # con grupos de 8 MiB los archivos salen troceados: solo la cuenta
        B.ck(libres(ol) == libres_ref, "%s: libres %d, y el sistema dice %d" % (nombre, libres(ol), libres_ref))
        print("  %s: %d sectores libres%s" % (nombre, libres(ol), " (igual que dice el sistema)" if libres(ol) == libres_ref else "")); return
    cl, ct = crcs(ol), crcs(ot)
    for d in borrados: B.ck("%08x" % zlib.crc32(d) in cl, "%s: un borrado de %d bytes no sale en lo libre" % (nombre, len(d)))
    for d in siguen: B.ck("%08x" % zlib.crc32(d) not in crcs(ol, "bueno") | crcs(ol, "dudoso"), "%s: uno que sigue sale en lo libre" % nombre)
    for d in siguen + borrados: B.ck("%08x" % zlib.crc32(d) in ct, "%s: buscando en todo falta uno de %d bytes" % (nombre, len(d)))
    if libres_ref is not None: B.ck(libres(ol) == libres_ref, "%s: libres %d, y el sistema dice %d" % (nombre, libres(ol), libres_ref))
    print("  %s: %d sectores libres%s; en lo libre %d (los %d borrados), en todo %d" % (nombre, libres(ol), " (igual que dice el sistema)" if libres(ol) == libres_ref else "",
                                                                                       len(cl), len(borrados), len(ct)))


def sitios_libres(exe, img, datos, ud):
    """sitios para cada dato, uno tras otro (alineados a la unidad), dentro del tramo libre mas grande (el mapa no cambia al
    escribir a mano: hay que repartirlos)"""
    tr = [tuple(map(int, l.split())) for l in corre(exe, img, "--tramos").split("\n") if l.strip()]
    i, n = max(tr, key=lambda t: t[1])
    s = i + n // 4; s -= s % ud; out = []
    for d in datos:
        out.append(s); s += (len(d) + 511) // 512 + 64; s += (-s) % ud
    B.ck(s < i + n, "no caben en el tramo libre")
    return out


def main():
    with tempfile.TemporaryDirectory() as td:
        exe, hx = compila(td)
        rnd = random.Random(425)
        sigue = [B.jpeg(rnd, 120000), B.pdf(rnd, 20000)]
        fuera = [B.jpeg(rnd, 200000), B.png(rnd, 90, 70), B.zipea([("a.txt", rnd.randbytes(20000))])]
        src = os.path.join(td, "src"); os.makedirs(src)
        for i, d in enumerate(sigue): open(os.path.join(src, "sigue%d.bin" % i), "wb").write(d)
        img = os.path.join(td, "v.img")
        # ext4: borrados de verdad
        if all(herramienta(n) for n in ("mke2fs", "debugfs", "dumpe2fs")):
            s2 = os.path.join(td, "s2"); shutil.copytree(src, s2)
            for i, d in enumerate(fuera): open(os.path.join(s2, "fuera%d.bin" % i), "wb").write(d)
            for nombre, mib, op in (("ext4", 64, []), ("ext4 con grupos sin inicializar", 160, ["-g", "2048"]), ("ext4 1 KiB", 64, ["-b", "1024", "-O", "^flex_bg"])):
                if os.path.exists(img): os.unlink(img)
                with open(img, "wb") as f: f.truncate(mib << 20)
                run(["mke2fs", "-q", "-F", "-t", "ext4", "-d", s2] + op + [img])
                for i in range(len(fuera)): run(["debugfs", "-w", "-R", "rm /fuera%d.bin" % i, img])
                h = run(["dumpe2fs", "-h", img]).stdout
                fb = int(re.search(r"Free blocks:\s+(\d+)", h).group(1)); bs = int(re.search(r"Block size:\s+(\d+)", h).group(1))
                mira(nombre, exe, img, sigue, fuera, fb * bs // 512, "-g" in op)
        else: print("  (sin e2fsprogs: ext4 no se prueba)")
        # FAT32 y FAT16: borrados con mdel
        if all(herramienta(n) for n in ("mkfs.vfat", "mcopy", "mdel", "fsck.vfat")):
            env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
            for nombre, op in (("FAT32", ["-F", "32"]), ("FAT16", ["-F", "16"])):
                if os.path.exists(img): os.unlink(img)
                with open(img, "wb") as f: f.truncate(64 << 20)
                run(["mkfs.vfat"] + op + [img])
                for i, d in enumerate(sigue + fuera):
                    p = os.path.join(td, "m%d.bin" % i); open(p, "wb").write(d)
                    subprocess.run([herramienta("mcopy"), "-i", img, p, "::/"], check=True, capture_output=True, env=env)
                for i in range(len(sigue), len(sigue) + len(fuera)):
                    subprocess.run([herramienta("mdel"), "-i", img, "::/m%d.bin" % i], check=True, capture_output=True, env=env)
                m = re.search(r"(\d+)/(\d+) clusters", run(["fsck.vfat", "-n", img]).stdout)
                spc = open(img, "rb").read(14)[13]
                mira(nombre, exe, img, sigue, fuera, (int(m.group(2)) - int(m.group(1))) * spc if m else None)
        else: print("  (sin mkfs.vfat/mtools: FAT no se prueba)")
        # NTFS: lo de ntfscp sigue; las fotos escritas a mano en sitios libres son las "borradas"
        if all(herramienta(n) for n in ("mkntfs", "ntfscp", "ntfsinfo", "ntfscluster")):
            if os.path.exists(img): os.unlink(img)
            with open(img, "wb") as f: f.truncate(64 << 20)
            run(["mkntfs", "-q", "-F", "-f", img])
            for i, d in enumerate(sigue):
                p = os.path.join(td, "n%d.bin" % i); open(p, "wb").write(d)
                run(["ntfscp", "-f", img, p, "sigue%d.bin" % i])
            fc = int(re.search(r"Free Clusters:\s+(\d+)", run(["ntfsinfo", "-m", img]).stdout).group(1))
            for d, s in zip(fuera, sitios_libres(exe, img, fuera, 8)):
                ns = (len(d) + 511) // 512
                c = run(["ntfscluster", "-c", "%d-%d" % (s // 8, (s + ns) // 8), img])
                B.ck("no inode found" in (c.stdout + c.stderr).lower(), "NTFS: ntfscluster dice que el sitio %d esta ocupado: %s" % (s, c.stdout[-300:]))
                with open(img, "r+b") as f: f.seek(s * 512); f.write(d)
            mira("NTFS", exe, img, sigue, fuera, fc * 8)
        else: print("  (sin mkntfs/ntfs-3g: NTFS no se prueba)")
        # exFAT (el de SOMA): igual que NTFS
        if os.path.exists(img): os.unlink(img)
        subprocess.run([hx, "--hazexfat", img, "64", src], check=True, capture_output=True)
        for d, s in zip(fuera, sitios_libres(exe, img, fuera, 8)):
            with open(img, "r+b") as f: f.seek(s * 512); f.write(d)
        m = re.search(r"EXFAT_LIBRES (\d+)", corre(exe, img, "--libre"))          # lo que cuenta el lector de exFAT al montar
        mira("exFAT", exe, img, sigue, fuera, int(m.group(1)) if m else -1)
    if B.mal:
        print("minero_425: %d FALLOS" % len(B.mal)); return 1
    print("minero_425: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
