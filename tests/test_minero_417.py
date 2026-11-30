#!/usr/bin/env python3
"""SOMA_417_MINERO: recuperar archivos borrados (src/core/minero_rec.c) con ASan/UBSan, contra imagenes de verdad:

  - NTFS hecho y borrado por ntfs-3g; FAT12, FAT16 y FAT32 hechos por mkfs.vfat y borrados por mtools (como DOS: el primer byte del
    nombre a 0xE5 y la cadena de la FAT a cero). Con nombres largos, acentos, carpetas borradas enteras y archivos pequenos (en
    NTFS, dentro del propio MFT).
    Si este equipo tiene las herramientas (root, mkntfs, ntfs-3g, FUSE, mkfs.vfat, mtools), las imagenes se hacen al momento; si
    no, se usan las guardadas en tests/rec_*_417.img.gz.b64 (hechas igual; ver --rehacer).
  - exFAT hecho y borrado con el exfat.c de SOMA (en test_minero_417.c).
Se comprueba: cada borrado aparece donde estaba y con su tamano; lo que sale BUENO tiene exactamente su contenido (si no, seria
un engano); lo vivo no sale como borrado; recuperar deja cada archivo en su carpeta, igual que el original y comprobado; con
sectores malos se recupera lo demas; y las imagenes estropeadas a proposito no hacen casque.

    python3 tests/test_minero_417.py             la prueba
    python3 tests/test_minero_417.py --rehacer   rehace las imagenes guardadas (necesita las herramientas)"""
import base64, gzip, os, random, shutil, subprocess, sys, tempfile, zlib
sys.dont_write_bytecode = True

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
TESTS = os.path.join(RAIZ, "tests")
mal = []
ENV = dict(os.environ, LANG="C.UTF-8", LC_ALL="C.UTF-8", MTOOLS_SKIP_CHECK="1", MTOOLS_NO_VFAT="0")


def ck(c, m):
    if not c:
        mal.append(m); print("FALLA:", m)


def compila(td):
    exe = os.path.join(td, "t")
    fuentes = ["tests/test_minero_417.c", "src/core/minero_rec.c", "src/core/minero_core.c", "src/core/ntfs.c", "src/core/ext4.c",
               "src/core/fat.c", "src/core/exfat.c"]
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"):
            sys.exit("no compila test_minero_417.c")
        print("== test_minero_417: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe


def corre(exe, *a, timeout=600):
    r = subprocess.run([exe] + [str(x) for x in a], capture_output=True, timeout=timeout)
    err = r.stderr.decode("utf-8", "replace")
    if "AddressSanitizer" in err or "runtime error" in err:
        ck(False, "%s: %s" % (" ".join(map(str, a[:3])), err[-1500:]))
    return r.returncode, r.stdout.decode("utf-8", "replace")


def datos(n, semilla):
    return random.Random(semilla).randbytes(n)


# ---------------------------------------------------------------- lo que se crea y lo que se borra (igual en todos)
ARBOL = [  # ruta, tamano, se borra
    ("/vivo.txt", 1500, False),
    ("/Documentos/carta.txt", 300, True),                       # NTFS: dentro del MFT
    ("/Documentos/informe final.pdf", 30000, True),
    ("/Documentos/sigue aquí.odt", 9000, False),
    ("/Fotos/2024/IMG_0001.jpg", 60000, True),
    ("/Fotos/2024/IMG_0002.jpg", 41000, False),
    ("/Fotos/2024/vacaciones en la montaña.jpg", 25000, True),
    ("/Música/canción ñandú.mp3", 18000, True),
    ("/Viejo/dentro/a.bin", 7000, True),
    ("/Viejo/dentro/nombre muy largo para ver los trozos del nombre largo.bin", 3000, True),
    ("/Viejo/b.bin", 5000, True),
    ("/vacío.txt", 0, True),
]
BORRA_CARPETAS = ["/Viejo"]


def contenido(ruta, n):
    """distinto en cada archivo y en cada linea (un trozo fuera de su sitio se nota), y comprimible (imagenes guardadas pequenas)"""
    sal = datos(16, zlib.crc32(ruta.encode())).hex()
    b = b"".join(b"%s %s linea %06d\n" % (ruta.encode(), sal.encode(), i) for i in range(n // 40 + 2))
    return b[:n]


def lista_esperada():
    out = []
    for r, n, b in ARBOL:
        out.append(("B" if b or any(r.startswith(c + "/") for c in BORRA_CARPETAS) else "V", "%08x" % zlib.crc32(contenido(r, n)), n, r))
    return out


def hay(*prog):
    return all(shutil.which(p) for p in prog)


def hace_ntfs(td, img):
    src = os.path.join(td, "mnt")
    os.makedirs(src, exist_ok=True)
    with open(img, "wb") as f: f.truncate(8 << 20)
    subprocess.run(["mkntfs", "-q", "-F", "-f", "-L", "BORRADOS", "-c", "4096", img], check=True, capture_output=True)
    subprocess.run(["ntfs-3g", img, src], check=True, capture_output=True)
    try:
        for r, n, b in ARBOL:
            p = src + r; os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "wb").write(contenido(r, n))
    finally:
        subprocess.run(["umount", src], check=True)
    subprocess.run(["ntfs-3g", img, src], check=True, capture_output=True)
    try:
        for r, n, b in ARBOL:
            if b: os.unlink(src + r)
        for c in BORRA_CARPETAS: shutil.rmtree(src + c)
    finally:
        subprocess.run(["umount", src], check=True)


def hace_fat(td, img, bits):
    mb = {12: 3, 16: 20, 32: 40}[bits]
    with open(img, "wb") as f: f.truncate(mb << 20)
    a = ["mkfs.vfat", "-F", str(bits), "-n", "BORRADOS"] + (["-s", "1"] if bits == 32 else []) + [img]
    subprocess.run(a, check=True, capture_output=True)
    hechas = set()
    tmp = os.path.join(td, "f.bin")
    for r, n, b in ARBOL:
        partes = r.strip("/").split("/")
        for i in range(1, len(partes)):
            d = "/" + "/".join(partes[:i])
            if d not in hechas:
                subprocess.run(["mmd", "-i", img, "::" + d], check=True, capture_output=True, env=ENV); hechas.add(d)
        open(tmp, "wb").write(contenido(r, n))
        subprocess.run(["mcopy", "-i", img, tmp, "::" + r], check=True, capture_output=True, env=ENV)
    for r, n, b in ARBOL:
        if b: subprocess.run(["mdel", "-i", img, "::" + r], check=True, capture_output=True, env=ENV)
    for c in BORRA_CARPETAS:
        subprocess.run(["mdeltree", "-i", img, "::" + c], check=True, capture_output=True, env=ENV)


IMAGENES = [("ntfs", "NTFS"), ("fat12", "FAT"), ("fat16", "FAT"), ("fat32", "FAT")]


def hace(td, nombre):
    img = os.path.join(td, nombre + ".img")
    if nombre == "ntfs": hace_ntfs(td, img)
    else: hace_fat(td, img, int(nombre[3:]))
    return img


def puede_hacer():
    if not (hasattr(os, "geteuid") and os.geteuid() == 0 and hay("mkntfs", "ntfs-3g", "mkfs.vfat", "mcopy", "mdel", "mdeltree", "mmd", "umount")
            and os.path.exists("/dev/fuse")):
        return False
    with tempfile.TemporaryDirectory() as td:
        try:
            hace(td, "ntfs"); return True
        except Exception:
            return False


def fijo(td, nombre):
    img = os.path.join(td, nombre + ".img")
    b64 = open(os.path.join(TESTS, "rec_%s_417.img.gz.b64" % nombre)).read()
    open(img, "wb").write(gzip.decompress(base64.b64decode("".join(b64.split()))))
    return img


def rehacer():
    with tempfile.TemporaryDirectory() as td:
        for nombre, _ in IMAGENES:
            img = hace(td, nombre)
            z = base64.b64encode(gzip.compress(open(img, "rb").read(), 9)).decode()
            with open(os.path.join(TESTS, "rec_%s_417.img.gz.b64" % nombre), "w") as f:
                for i in range(0, len(z), 100): f.write(z[i:i + 100] + "\n")
            print("rec_%s_417.img.gz.b64: %d KiB" % (nombre, len(z) // 1024))


def parecido(esp, got, fat):
    """en FAT, un borrado sin nombre largo pierde la primera letra ('_') y lo que no es ASCII sale como '_'"""
    if esp == got or not fat:
        return esp == got
    e = "".join(c if ord(c) < 128 else "_" for c in esp).lower(); g = got.lower()
    return len(e) == len(g) and all(a == b or b == "_" for a, b in zip(e, g))


def busca(vistos, r, fat):
    if r in vistos:
        return vistos[r]
    for k, v in vistos.items():
        if parecido(r, k, fat):
            return v
    return None


def mira(exe, td, nombre, tipo, img):
    rc, o = corre(exe, img, "--busca")
    lin = o.splitlines()
    ck(lin and lin[0].startswith("TIPO " + tipo), "%s: tipo (%s)" % (nombre, lin[:1]))
    vistos = {}
    for l in lin[1:]:
        p = l.split("\t")
        if len(p) == 5: vistos[p[4]] = (p[0], int(p[1]), int(p[2]), p[3])
    esp = lista_esperada()
    buenos = 0
    for k, crc, n, r in esp:
        if k == "V":
            ck(busca(vistos, r, tipo == "FAT") is None, "%s: vivo listado como borrado: %s" % (nombre, r)); continue
        v = busca(vistos, r, tipo == "FAT")
        ck(v is not None, "%s: no aparece %s (hay %s)" % (nombre, r, sorted(vistos)[:12]))
        if not v: continue
        ck(v[2] == n, "%s: tamano de %s: %d (esperado %d)" % (nombre, r, v[2], n))
        if v[0] == "bueno":
            ck(v[3] == crc, "%s: BUENO con otro contenido: %s" % (nombre, r)); buenos += v[3] == crc
    nb = sum(1 for e in esp if e[0] == "B")
    ck(buenos >= nb - 1, "%s: buenos %d de %d" % (nombre, buenos, nb))
    # recuperar
    dst = os.path.join(td, nombre + ".rec"); os.makedirs(dst)
    rc, o = corre(exe, img, "--recupera", dst)
    cab = o.splitlines()[0].split() if o else []
    ck(cab[:2] == ["R", "0"], "%s: recuperar: %s" % (nombre, o[:300]))
    iguales = 0
    for k, crc, n, r in esp:
        v = busca(vistos, r, tipo == "FAT")
        if k != "B" or not v or v[0] != "bueno": continue
        hallado = [os.path.join(a, f) for a, _, fs in os.walk(dst) for f in fs
                   if parecido(r, os.path.join(a, f)[len(os.path.join(dst, "Recuperados")):], tipo == "FAT")]
        ok = len(hallado) == 1 and "%08x" % zlib.crc32(open(hallado[0], "rb").read()) == crc
        ck(ok, "%s: recuperado %s" % (nombre, r)); iguales += ok
    if len(cab) > 10:
        ck(cab[11] == cab[5] and cab[7] == "0", "%s: todos comprobados y sin errores: %s" % (nombre, " ".join(cab)))
    # con sectores malos en los datos (no en las carpetas): lo demas sale
    dst2 = os.path.join(td, nombre + ".rec2"); os.makedirs(dst2)
    tam = os.path.getsize(img) // 512
    rc, o = corre(exe, img, "--recupera", dst2, "--malos", "%d-%d" % (tam * 3 // 4, tam * 3 // 4 + 40))
    ck(o.startswith("R 0"), "%s: con sectores malos sigue: %s" % (nombre, o[:200]))
    # estropeada a proposito
    rnd = random.Random(nombre)
    data = bytearray(open(img, "rb").read())
    for vez in range(40):
        d = bytearray(data)
        zona = 64 << 10 if nombre.startswith("fat") else len(d)
        for _ in range(rnd.randrange(1, 200)):
            i = rnd.randrange(min(zona, len(d)) if vez % 2 else len(d)); d[i] = rnd.randrange(256)
        e = os.path.join(td, "roto.img"); open(e, "wb").write(d)
        corre(exe, e, "--robusto", timeout=300)
    print("  %s: %d borrados, %d buenos con su contenido, %d recuperados iguales; los vivos no salen; con sectores malos y 40 "
          "imagenes estropeadas, sin casque" % (nombre, nb, buenos, iguales))


def main():
    if "--rehacer" in sys.argv:
        rehacer(); return 0
    with tempfile.TemporaryDirectory() as td:
        exe = compila(td)
        rc, o = corre(exe, "--exfat")
        print(o, end="")
        ck(rc == 0 and "exfat: bien" in o, "exFAT de SOMA")
        de_verdad = puede_hacer()
        print("  imagenes " + ("hechas ahora (ntfs-3g, mkfs.vfat, mtools)" if de_verdad else "guardadas (tests/rec_*_417.img.gz.b64)"))
        for nombre, tipo in IMAGENES:
            img = hace(td, nombre) if de_verdad else fijo(td, nombre)
            mira(exe, td, nombre, tipo, img)
    if mal:
        print("minero_417: %d FALLOS" % len(mal)); return 1
    print("minero_417: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
