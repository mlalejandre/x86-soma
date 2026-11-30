#!/usr/bin/env python3
"""SOMA_413_MINERO: el corazon de El Minero (src/core/minero_core.c) contra volumenes de verdad, sin root ni herramientas raras.

  - NTFS y ext4: las imagenes guardadas de los parches 408 y 409 (la de ext4 con el diario a medias); FAT16 y FAT32 (con MBR,
    fragmentados y con un archivo de 6 MiB) de tools/mkfat.py; exFAT hecho con el exfat.c de SOMA. Lo que lee El Minero tiene
    que ser lo mismo que la lista de cada imagen (rutas, tamanos, CRC-32).
  - Copiar el volumen entero a una carpeta que se porta como exFAT (no distingue mayusculas): todos los archivos, iguales,
    verificados; "Mayus.txt" y "mayus.txt" no se pisan; enlaces y tuberias se saltan; nombres que exFAT no admite se arreglan.
  - Sectores malos en medio de un archivo: se copia con ceros ahi, el resto igual, y se apunta como PARCIAL.
  - Destino sin sitio: para con MN_E_SITIO. Cancelar: para y no deja el archivo a medias.
  - Imagenes estropeadas al azar de los cuatro tipos con ASan/UBSan: ningun fallo de memoria."""
import base64, gzip, os, random, shutil, subprocess, sys, tempfile, zlib
sys.dont_write_bytecode = True

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import mkfat  # noqa: E402
mal = []

def ck(c, m):
    if not c: mal.append(m); print("FALLA:", m)

def compila(td):
    exe = os.path.join(td, "t")
    fuentes = ["tests/test_minero_413.c"] + ["src/core/%s.c" % n for n in ("minero_core", "ntfs", "ext4", "fat", "exfat")]
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"): sys.exit("no compila test_minero_413.c")
        print("== test_minero_413: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe

def corre(exe, *a, inp=None):
    r = subprocess.run([exe] + [str(x) for x in a], capture_output=True, timeout=600)
    err = r.stderr.decode("utf-8", "replace")
    if r.returncode not in (0, 1) or "AddressSanitizer" in err or "runtime error" in err:
        ck(False, "%s: %s" % (" ".join(map(str, a[:3])), err[-1500:]))
    return r.stdout.decode("utf-8", "surrogateescape")

def lista(txt):
    v, cab = {}, None
    for l in txt.splitlines():
        c = l.split("\t")
        if c[0] in ("D", "F", "L"): v[c[1]] = (c[0], int(c[2]), int(c[3], 16))
        elif c[0] == "V": cab = c
        elif c[0] in ("E", "M"): ck(False, "El Minero no pudo leer: " + l)
    return v, cab

def compara(nombre, esp, vista, ignora=()):
    vista = {k: x for k, x in vista.items() if not any(k == i or k.startswith(i + "/") for i in ignora)}
    falta = [k for k in esp if k not in vista]; sobra = [k for k in vista if k not in esp]
    dist = [k for k in esp if k in vista and esp[k] != vista[k]]
    ck(not falta and not sobra and not dist, "%s: faltan %s, sobran %s, distintos %s" % (nombre, falta[:3], sobra[:3], dist[:2]))
    print("  %s: %d entradas, %d iguales" % (nombre, len(esp), len(esp) - len(falta) - len(dist)))

def fija(td, nombre):
    img = os.path.join(td, nombre + ".img")
    with open(os.path.join(RAIZ, "tests", nombre + ".img.gz.b64")) as f:
        raw = gzip.decompress(base64.b64decode("".join(f.read().split())))
    with open(img, "wb") as f: f.write(raw)
    esp = {}
    with open(os.path.join(RAIZ, "tests", nombre + ".lista"), encoding="utf-8", errors="surrogateescape") as f:
        for l in f:
            c = l.rstrip("\n").split("\t"); esp[c[1]] = (c[0], int(c[2]), int(c[3], 16))
    return img, esp

def arbol_fat(peq):
    r = random.Random(7)
    f = dict(mkfat.sample_files(True))
    for i in range(40 if peq else 300):
        f["Fotos/IMG_%04d.JPG" % i] = r.randbytes(500 + (i * 997) % 20000)
    f["Videos/grande.bin"] = r.randbytes(6 << 20)                    # muchos clusters: el cursor de la cadena
    f["con:dos puntos.txt"] = b"no deberia poder estar en FAT, pero mkfat lo deja"   # nombre que exFAT no admite
    return f

def esperado_fat(d):
    e = {}
    for kind, p, size, crc in d.manifest:
        if kind == "F": e["/" + p.lstrip("/")] = ("F", size, crc)
    def walk(node, prefix):
        for n, s in node["dirs"].items():
            e[prefix + "/" + n] = ("D", 0, 0); walk(s, prefix + "/" + n)
    walk(d.root, "")
    return e

def arbol_host(base):
    t = {}
    for dp, dn, fn in os.walk(base):
        for n in dn: t["/" + os.path.relpath(os.path.join(dp, n), base)] = ("D", 0, 0)
        for n in fn:
            b = open(os.path.join(dp, n), "rb").read(); t["/" + os.path.relpath(os.path.join(dp, n), base)] = ("F", len(b), zlib.crc32(b) & 0xFFFFFFFF)
    return t

def copia(exe, img, td, nombre, *op, lba=None, ruta="/"):
    dst = os.path.join(td, "dst_" + nombre); shutil.rmtree(dst, ignore_errors=True); os.makedirs(dst)
    a = [img] + (["--lba", lba] if lba is not None else []) + ["--copia", ruta, dst] + list(op)
    out = corre(exe, *a)
    R = C = None; log = []
    for l in out.splitlines():
        c = l.split("\t")
        if c[0] == "R": R = (int(c[1]), int(c[2]))
        elif c[0] == "C": C = dict(zip(("total", "hechos", "bytes_total", "bytes", "carpetas", "errores", "saltados", "renombrados", "verificados", "parciales", "ilegibles"), map(int, c[1:])))
        else: log.append(l)
    return dst, R, C, log

def multiconjunto(t):
    m = {}
    for k, x in t.items():
        if x[0] == "F": m[(x[1], x[2])] = m.get((x[1], x[2]), 0) + 1
    return m

def fuzz(exe, img, veces, semilla, lba=None):
    r = random.Random(semilla); base = open(img, "rb").read(); lim = min(len(base), 4 << 20)
    off = (lba or 0) * 512; fallos = 0
    for _ in range(veces):
        b = bytearray(base)
        for _ in range(r.randint(1, 30)): b[r.randrange(off, min(len(b), off + lim))] = r.getrandbits(8)
        t = img + ".fz"; open(t, "wb").write(b)
        p = subprocess.run([exe, t] + (["--lba", str(lba)] if lba else []) + ["--robusto"], capture_output=True, timeout=120)
        e = p.stderr.decode("utf-8", "replace")
        if p.returncode or "AddressSanitizer" in e or "runtime error" in e:
            fallos += 1
            if fallos < 3: print(e[-1200:])
    ck(fallos == 0, "fuzz %s: %d fallos de memoria" % (os.path.basename(img), fallos))
    return veces

def main():
    td = tempfile.mkdtemp(prefix="minero413_")
    try:
        exe = compila(td)
        r = subprocess.run([exe, "--piezas"], capture_output=True, text=True); print(r.stdout.strip()); ck(r.returncode == 0, r.stderr[-600:])
        # --- leer los cuatro
        ntfs, esp_n = fija(td, "ntfs_408"); v, cab = lista(corre(exe, ntfs, "--lista"))
        ck(cab and cab[1] == "NTFS" and cab[2] == "SOMA_PRUEBA", "NTFS: %s" % cab); compara("NTFS (imagen del 408)", esp_n, v)
        ext, esp_e = fija(td, "ext4_409"); v, cab = lista(corre(exe, ext, "--lista"))
        ck(cab and cab[1] == "ext4" and cab[3] == "1", "ext4 (diario repasado): %s" % cab); compara("ext4 (imagen del 409, diario a medias)", esp_e, v, ("/lost+found",))
        fats = []
        for bits, sect in ((16, 60000), (32, 140000)):
            d = mkfat.Disk(sect, bits, mbr=True, shuffle=True)
            for p, b in arbol_fat(bits == 16).items(): d.add_file(p, b)
            img = os.path.join(td, "fat%d.img" % bits); open(img, "wb").write(d.build())
            v, cab = lista(corre(exe, img, "--lba", d.pstart, "--lista"))
            ck(cab and cab[1] == "FAT", "FAT%d: %s" % (bits, cab)); compara("FAT%d (mkfat, fragmentado)" % bits, esperado_fat(d), v)
            fats.append((img, d))
        src = os.path.join(td, "src_exfat"); os.makedirs(src + "/Documentos/Viejos")
        rr = random.Random(3)
        for i in range(120): open(os.path.join(src, "Documentos", "doc_%03d.txt" % i), "wb").write(rr.randbytes(100 + i * 50))
        open(os.path.join(src, "Documentos/Viejos/año 2019.pdf"), "wb").write(rr.randbytes(300000))
        open(os.path.join(src, "grande.mp4"), "wb").write(rr.randbytes(5 << 20))
        exf = os.path.join(td, "exfat.img")
        ck(subprocess.run([exe, "--hazexfat", exf, "64", src], capture_output=True).returncode == 0, "no se pudo crear el exFAT")
        v, cab = lista(corre(exe, exf, "--lista"))
        ck(cab and cab[1] == "exFAT" and cab[2] == "MINERO", "exFAT: %s" % cab); compara("exFAT (exfat.c)", arbol_host(src), v)
        # --- copiar el volumen entero (destino como exFAT)
        for nombre, img, lba, esp, ign in (("ntfs", ntfs, None, esp_n, ()), ("ext4", ext, None, esp_e, ("/lost+found",)),
                                           ("fat32", fats[1][0], fats[1][1].pstart, esperado_fat(fats[1][1]), ()), ("exfat", exf, None, arbol_host(src), ())):
            dst, R, C, log = copia(exe, img, td, nombre, lba=lba)
            got = arbol_host(os.path.join(dst, "Minero"))
            esp_f = {k: x for k, x in esp.items() if x[0] == "F" and not any(k.startswith(i) for i in ign)}
            ck(R == (0, 0), "%s: copia devolvio %s" % (nombre, R))
            ck(multiconjunto(got) == multiconjunto(esp_f), "%s: lo copiado no es igual que el original (%d archivos vs %d)" % (nombre, len([1 for x in got.values() if x[0] == "F"]), len(esp_f)))
            ck(C["errores"] == 0 and C["hechos"] == len(esp_f) and C["verificados"] == len(esp_f) and C["total"] == len(esp_f),
               "%s: contadores %s (esperados %d archivos)" % (nombre, C, len(esp_f)))
            print("  copia %s: %d archivos, %d verificados, %d saltados, %d renombrados" % (nombre, C["hechos"], C["verificados"], C["saltados"], C["renombrados"]))
            if nombre == "ext4":
                nl = sum(1 for x in esp.values() if x[0] == "L")
                ck(C["saltados"] == nl + 1 and any("SALTADO" in l and "tuberia" in l for l in log),
                   "ext4: se saltan los %d enlaces simbolicos y la tuberia (%s)" % (nl, C))
                ck(os.path.exists(os.path.join(dst, "Minero", "Mayus.txt")) and os.path.exists(os.path.join(dst, "Minero", "mayus (2).txt")),
                   "ext4: Mayus.txt y mayus.txt deberian quedar los dos (uno como 'mayus (2).txt')")
            if nombre == "fat32":
                ck(os.path.exists(os.path.join(dst, "Minero", "con_dos puntos.txt")), "FAT: 'con:dos puntos.txt' deberia quedar como 'con_dos puntos.txt'")
        # --- un archivo, una carpeta
        dst, R, C, log = copia(exe, ntfs, td, "uno", ruta="/Carpeta/Sub/a.txt")
        ck(R == (0, 0) and open(os.path.join(dst, "Minero", "a.txt"), "rb").read() == b"hola\n", "copiar un archivo suelto")
        dst, R, C, log = copia(exe, exf, td, "carpeta", ruta="/Documentos")
        ck(R == (0, 0) and C["hechos"] == 121 and os.path.isdir(os.path.join(dst, "Minero", "Documentos", "Viejos")), "copiar una carpeta: %s" % C)
        # --- sectores malos en medio de Videos/grande.bin (FAT16): se copia con ceros ahi
        img16, d16 = fats[0]
        orig = arbol_fat(True)["Videos/grande.bin"]
        # sectores del archivo: buscamos 4 KiB del original en la imagen
        raw = open(img16, "rb").read(); pos = raw.find(orig[3 << 20:(3 << 20) + 512])   # un sector (los clusters estan desordenados)
        ck(pos > 0 and pos % 512 == 0, "no se encontro el trozo del archivo en la imagen")
        a = pos // 512
        dst, R, C, log = copia(exe, img16, td, "malos", "--malos", "%d-%d" % (a, a), lba=d16.pstart, ruta="/Videos/grande.bin")
        got = open(os.path.join(dst, "Minero", "grande.bin"), "rb").read()
        dif = [i for i in range(0, len(orig), 512) if got[i:i + 512] != orig[i:i + 512]]
        ck(len(got) == len(orig) and C["parciales"] == 1 and C["ilegibles"] == 512 and dif == [3 << 20] and got[3 << 20:(3 << 20) + 512] == bytes(512)
           and any("PARCIAL" in l for l in log),
           "sectores malos: %s, %d sectores distintos" % (C, len(dif)))
        print("  sectores malos: %d bytes a ceros, el resto igual (%d de %d sectores distintos)" % (C["ilegibles"], len(dif), len(orig) // 512))
        # --- sin sitio y cancelar
        dst, R, C, log = copia(exe, exf, td, "lleno", "--libre", 1 << 20, ruta="/grande.mp4")
        ck(R[1] == -22 and not os.path.exists(os.path.join(dst, "Minero", "grande.mp4")), "sin sitio: %s" % (R,))
        dst, R, C, log = copia(exe, exf, td, "cancela", "--cancela-tras", 5, ruta="/grande.mp4")
        ck(R[1] == -23 and not os.path.exists(os.path.join(dst, "Minero", "grande.mp4")), "cancelar: %s" % (R,))
        print("  sin sitio y cancelar: paran sin dejar nada a medias")
        # --- imagenes estropeadas
        n = fuzz(exe, ntfs, 60, 1) + fuzz(exe, ext, 60, 2) + fuzz(exe, img16, 60, 3, d16.pstart) + fuzz(exe, exf, 60, 4)
        print("  fuzz: %d imagenes estropeadas (NTFS, ext4, FAT16, exFAT)" % n)
    finally:
        shutil.rmtree(td, ignore_errors=True)
    print("minero_413: %s" % ("TODO BIEN" if not mal else "%d FALLOS" % len(mal)))
    return 1 if mal else 0

if __name__ == "__main__":
    sys.exit(main())
