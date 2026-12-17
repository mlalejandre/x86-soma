"""SOMA_461_FORMATOS: 7z, xz, lzma, bzip2 y zstd en el Compresor.
  - los descompresores por trozos (tests/arc_dec_461.c): LZMA y LZMA2 de liblzma (lc, lp, pb y diccionarios variados), bzip2 de
    Python (todos los niveles, varios flujos seguidos), zstd (niveles, con y sin suma, varias tramas); trozos al azar, el estado
    copiado entre llamadas y la ventana recortada; y con el estado estropeado a proposito (ASan: nada se rompe)
  - la capa del sistema (arc.c, tests/arc_sis_461.c) con archivos de xz (sumas CRC32/CRC64/SHA-256/ninguna, filtros x86, ARM,
    ARM Thumb, PowerPC, SPARC y Delta, varios bloques y varios flujos), .lzma, .bz2, .zst, .tar.xz/.tar.bz2/.tar.zst (y por dentro
    aunque se llamen .xz) y 7z de py7zr (LZMA2, LZMA, BZip2, Deflate, copia, BCJ, Delta, solido o no, AES y cabecera cifrada) y
    del 7z de la linea de ordenes si esta; lo sacado se compara byte a byte
  - archivos danados (ASan), contrasena mala, sumas mal, diccionario demasiado grande
    python3 tests/test_arc_461.py"""
import bz2, io, lzma, os, random, shutil, subprocess, sys, tarfile, tempfile
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
try:
    import zstandard
except Exception:
    zstandard = None
try:
    import py7zr
except Exception:
    py7zr = None
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="arc461_")
INC = ["-Itests", "-Isrc", "-Isrc/core", "-Isrc/drivers", "-Isrc/fs", "-Isrc/net", "-Isrc/ui", "-Isrc/apps", "-Isrc/agent", "-Isrc/lang", "-Isrc/arch/x86_64", "-Isrc/fonts", "-Isrc/icons"]
DEC = ["tests/arc_dec_461.c", "src/apps/arc_vdec.c", "src/apps/arc_lzma.c", "src/apps/arc_bz2.c", "src/apps/zstd_dec.c", "src/apps/arc_rardec.c", "src/apps/arc_ppmd.c"]   # SOMA_462_RAR: + RAR
SIS = ["tests/arc_sis_461.c", "src/apps/arc.c", "src/apps/arc_motor.c", "src/apps/arc_core.c", "src/apps/arc_ops.c", "src/apps/arc_inflate.c", "src/apps/arc_deflate.c",
       "src/apps/arc_flujos.c", "src/apps/arc_util.c", "src/apps/arc_7z.c", "src/apps/arc_vdec.c", "src/apps/arc_lzma.c", "src/apps/arc_bz2.c",
       "src/apps/zstd_dec.c", "src/apps/arc_rar.c", "src/apps/arc_rardec.c", "src/apps/arc_ppmd.c", "src/core/crypto.c", "src/core/tlscrypto.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
def compila(fuentes, exe, extra):
    base = [cc, "-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-DPLATFORM_X86", "-DWEB_HOST_TEST"] + INC
    r = subprocess.run(base + san + fuentes + extra + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
    if r.returncode:
        r = subprocess.run(base + fuentes + extra + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
    ck(r.returncode == 0, "compila " + exe + ": " + r.stderr[:800])
    return r.returncode == 0
dec = os.path.join(d, "arc_dec"); sis = os.path.join(d, "arc_sis")
if not (compila(DEC, dec, []) and compila(SIS, sis, ["-lpthread"])):
    print("test_arc_461: %d comprobaciones, %d fallos" % (n, fallos)); sys.exit(1)
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a, timeout=600):
    return subprocess.run([str(x) for x in a], cwd=d, capture_output=True, env=env, timeout=timeout)
def out(p): return p.stdout.decode("utf-8", "replace") + p.stderr.decode("utf-8", "replace")[-800:]
def escribe(nombre, datos):
    p = os.path.join(d, nombre); open(p, "wb").write(datos); return p
def lee(p): return open(p, "rb").read()

rnd = random.Random(461)
def datos(k, tope=400000):
    t = k % 5; nn = rnd.randrange(0, tope)
    if t == 0: return bytes(rnd.getrandbits(8) for _ in range(min(nn, 60000)))
    if t == 1: return bytes(rnd.choice(b"abcde \n") for _ in range(nn))
    if t == 2:
        w = [bytes(rnd.choice(b"abcdefghijklmnopq") for _ in range(rnd.randrange(2, 9))) for _ in range(60)]
        return b" ".join(rnd.choice(w) for _ in range(nn // 6))
    if t == 3: return b"q" * nn
    return b"".join(bytes([rnd.randrange(256)]) * rnd.randrange(1, 300) for _ in range(nn // 100))

# ---------------------------------------------------------------- descompresores
for k in range(18):
    dd = datos(k, 1500000 if k % 6 == 0 else 200000)
    lc, lp, pb = rnd.choice([(3, 0, 2), (0, 2, 0), (1, 1, 1), (4, 0, 4), (0, 0, 0), (2, 2, 3)])
    dic = rnd.choice([4096, 1 << 16, 1 << 20, 3 << 20])
    pr = rnd.choice([0, 6, 9])
    if k % 2:
        c = lzma.compress(dd, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1, "lc": lc, "lp": lp, "pb": pb, "dict_size": dic, "preset": pr}])
        q = run(dec, "lzma1", (pb * 5 + lp) * 9 + lc, dic, escribe("c", c), os.path.join(d, "o"))
    else:
        c = lzma.compress(dd, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA2, "lc": lc, "lp": lp, "pb": pb, "dict_size": dic, "preset": pr}])
        q = run(dec, "lzma2", 0, dic, escribe("c", c), os.path.join(d, "o"))
    ck(q.returncode == 0 and lee(os.path.join(d, "o")) == dd, "LZMA%d k=%d (%d bytes, lc=%d lp=%d pb=%d dic=%d): %s" % (1 if k % 2 else 2, k, len(dd), lc, lp, pb, dic, out(q)))
    if k < 4:
        q = run(dec, "estado", "lzma1" if k % 2 else "lzma2", escribe("c", c), (pb * 5 + lp) * 9 + lc, dic)
        ck(q.returncode == 0, "LZMA con el estado estropeado: " + out(q))
for k in range(12):
    dd = datos(k, 2500000 if k % 4 == 0 else 300000)
    c = bz2.compress(dd, rnd.randrange(1, 10))
    if k % 3 == 2: d2 = datos(k + 1, 100000); c += bz2.compress(d2, 9); dd += d2
    q = run(dec, "bz2", escribe("c", c), os.path.join(d, "o"))
    ck(q.returncode == 0 and lee(os.path.join(d, "o")) == dd, "bzip2 k=%d (%d bytes): %s" % (k, len(dd), out(q)))
    if k < 2:
        q = run(dec, "estado", "bz2", escribe("c", c))
        ck(q.returncode == 0, "bzip2 con el estado estropeado: " + out(q))
if zstandard:
    for k in range(12):
        dd = datos(k, 3000000 if k % 4 == 0 else 300000)
        cz = zstandard.ZstdCompressor(level=rnd.choice([1, 3, 9, 19, -5]), write_checksum=rnd.random() < 0.5, write_content_size=rnd.random() < 0.5)
        c = cz.compress(dd)
        if k % 3 == 2: d2 = datos(k + 2, 50000); c += zstandard.ZstdCompressor(level=5).compress(d2); dd += d2
        q = run(dec, "zst", escribe("c", c), os.path.join(d, "o"))
        ck(q.returncode == 0 and lee(os.path.join(d, "o")) == dd, "zstd k=%d (%d bytes): %s" % (k, len(dd), out(q)))
        if k < 2:
            q = run(dec, "estado", "zst", escribe("c", c))
            ck(q.returncode == 0, "zstd con el estado estropeado: " + out(q))
else:
    print("== sin zstandard: se omiten las pruebas de zstd")

# ---------------------------------------------------------------- la capa del sistema
U = os.path.join(d, "raiz", "usuario"); os.makedirs(U)
src = os.path.join(d, "src")
os.makedirs(os.path.join(src, "sub", "vacia"))
texto = "".join("linea %d: el compresor de SOMA lee xz, 7z, bzip2 y zstd\n" % i for i in range(30000)).encode()
binario = bytes(rnd.getrandbits(8) for _ in range(120000))
exe = b"".join(rnd.choice([b"\xe8", b"\xe9", b"\x00\x00", b"\xff\xff", b"\xeb", b"abc"]) + bytes([rnd.randrange(256)]) for _ in range(60000))
for nombre, dato in (("texto.txt", texto), ("binario.bin", binario), ("sub/programa.exe", exe), ("sub/año ü.txt", "acentos ñ\n".encode()), ("vacio.txt", b"")):
    p = os.path.join(src, nombre); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, "wb").write(dato)
def arbol(raiz):
    res = {}
    for dp, dn, fn in os.walk(raiz):
        for x in dn: res[os.path.relpath(os.path.join(dp, x), raiz) + "/"] = None
        for x in fn: res[os.path.relpath(os.path.join(dp, x), raiz)] = lee(os.path.join(dp, x))
    return res
ORIG = arbol(src)
def pon(nombre, datos_):
    open(os.path.join(U, nombre), "wb").write(datos_); return "/usuario/" + nombre
def saca(nombre, clave=None, espera=True):
    dest = os.path.join(U, "o"); shutil.rmtree(dest, ignore_errors=True)
    a = ["saca", os.path.join(d, "raiz"), "/usuario/" + nombre, "/usuario/o"] + ([clave] if clave else [])
    q = run(sis, *a)
    if espera: ck(q.returncode == 0, "saca %s: %s" % (nombre, out(q)))
    return q, dest
def lista(nombre, clave=None):
    return run(sis, "lista", os.path.join(d, "raiz"), "/usuario/" + nombre, *([clave] if clave else []))
def compara(nombre, dest, quita=""):
    got = arbol(dest)
    if quita: got = {k[len(quita):]: v for k, v in got.items() if k.startswith(quita) and k != quita}
    ck(got == ORIG, "%s: lo sacado no es igual (%s)" % (nombre, sorted(set(got) ^ set(ORIG))[:6]))

# un archivo comprimido suelto
for chk, nm in ((lzma.CHECK_CRC32, "c32"), (lzma.CHECK_CRC64, "c64"), (lzma.CHECK_SHA256, "s256"), (lzma.CHECK_NONE, "nada")):
    pon("t_%s.txt.xz" % nm, lzma.compress(texto, check=chk))
    q, dest = saca("t_%s.txt.xz" % nm)
    ck(lee(os.path.join(dest, "t_%s.txt" % nm)) == texto, "xz con suma %s" % nm)
    ck(("f %d " % len(texto)) in out(lista("t_%s.txt.xz" % nm)), "xz: el tamano del indice")
# filtros
for fid, nm in ((lzma.FILTER_X86, "x86"), (lzma.FILTER_ARM, "arm"), (lzma.FILTER_ARMTHUMB, "armt"), (lzma.FILTER_POWERPC, "ppc"), (lzma.FILTER_SPARC, "sparc"), (lzma.FILTER_DELTA, "delta")):
    f = {"id": fid}
    if fid == lzma.FILTER_DELTA: f["dist"] = 4
    pon("p_%s.xz" % nm, lzma.compress(exe, check=lzma.CHECK_CRC64, filters=[f, {"id": lzma.FILTER_LZMA2, "preset": 6}]))
    q, dest = saca("p_%s.xz" % nm)
    ck(os.path.exists(os.path.join(dest, "p_%s" % nm)) and lee(os.path.join(dest, "p_%s" % nm)) == exe, "xz con el filtro " + nm)
# varios flujos y varios bloques (xz -T con bloques pequenos)
pon("multi.xz", lzma.compress(texto[:100000]) + lzma.compress(texto[100000:]) + b"\0" * 8)
q, dest = saca("multi.xz")
ck(lee(os.path.join(dest, "multi")) == texto, "xz de dos flujos con relleno")
ck(("f %d " % len(texto)) in out(lista("multi.xz")), "xz de dos flujos: tamano total " + out(lista("multi.xz"))[:200])
if shutil.which("xz"):
    p = os.path.join(d, "bloques.txt"); open(p, "wb").write(texto * 3)
    subprocess.run(["xz", "-k", "-f", "-T2", "--block-size=200000", "-6", p], check=True)
    shutil.copy(p + ".xz", os.path.join(U, "bloques.txt.xz"))
    q, dest = saca("bloques.txt.xz")
    ck(lee(os.path.join(dest, "bloques.txt")) == texto * 3, "xz con varios bloques (xz -T2)")
pon("a.lzma", lzma.compress(texto, format=lzma.FORMAT_ALONE))
q, dest = saca("a.lzma")
ck(lee(os.path.join(dest, "a")) == texto, ".lzma")
pon("t.txt.bz2", bz2.compress(texto) + bz2.compress(binario))
q, dest = saca("t.txt.bz2")
ck(lee(os.path.join(dest, "t.txt")) == texto + binario, ".bz2 de dos flujos")
ck(" 0? " in out(lista("t.txt.bz2")), "bzip2: el tamano no se sabe")
if zstandard:
    pon("t.txt.zst", zstandard.ZstdCompressor(level=12, write_checksum=True).compress(texto))
    q, dest = saca("t.txt.zst")
    ck(lee(os.path.join(dest, "t.txt")) == texto, ".zst")
    ck(("f %d " % len(texto)) in out(lista("t.txt.zst")), "zstd: el tamano de la trama")
# TAR dentro
buf = io.BytesIO()
with tarfile.open(fileobj=buf, mode="w", format=tarfile.PAX_FORMAT) as t: t.add(src, arcname="src")
tarb = buf.getvalue()
pon("p.tar.xz", lzma.compress(tarb)); pon("p.tar.bz2", bz2.compress(tarb)); pon("p_sin.xz", lzma.compress(tarb))
if zstandard: pon("p.tar.zst", zstandard.ZstdCompressor(level=3).compress(tarb))
for nm, fm in (("p.tar.xz", "TAR.XZ"), ("p.tar.bz2", "TAR.BZ2"), ("p_sin.xz", "TAR.XZ")) + ((("p.tar.zst", "TAR.ZST"),) if zstandard else ()):
    ck(("formato " + fm) in out(lista(nm)), nm + ": " + fm)
    q, dest = saca(nm)
    compara(nm, dest, "src/")

# 7z
if py7zr:
    casos = [("lzma2", [{"id": py7zr.FILTER_LZMA2, "preset": 7}]), ("lzma", [{"id": py7zr.FILTER_LZMA}]), ("bzip2", [{"id": py7zr.FILTER_BZIP2}]),
             ("deflate", [{"id": py7zr.FILTER_DEFLATE}]), ("copia", [{"id": py7zr.FILTER_COPY}]),
             ("bcj", [{"id": py7zr.FILTER_X86}, {"id": py7zr.FILTER_LZMA2, "preset": 7}]),
             ("delta", [{"id": py7zr.FILTER_DELTA}, {"id": py7zr.FILTER_LZMA2, "preset": 7}]),
             ("arm", [{"id": py7zr.FILTER_ARM}, {"id": py7zr.FILTER_LZMA2, "preset": 7}])]
    for nm, filtros in casos:
        p = os.path.join(U, "z_%s.7z" % nm)
        try:
            with py7zr.SevenZipFile(p, "w", filters=filtros) as z: z.writeall(src, "src")
        except Exception as e:
            print("== py7zr no sabe crear %s: %s" % (nm, e)); continue
        q, dest = saca("z_%s.7z" % nm)
        compara("7z " + nm, dest, "src/")
    # cifrado: los datos, y tambien la cabecera
    for nm, cab in (("aes", False), ("aes_cab", True)):
        p = os.path.join(U, "%s.7z" % nm)
        with py7zr.SevenZipFile(p, "w", password="clave ñ", header_encryption=cab) as z: z.writeall(src, "src")
        q, dest = saca("%s.7z" % nm, "clave ñ")
        compara("7z " + nm, dest, "src/")
        q, _ = saca("%s.7z" % nm, "otra", espera=False)
        ck(q.returncode != 0 and "contrase" in out(q), "7z %s con la contrasena mala: %s" % (nm, out(q)))
        q, _ = saca("%s.7z" % nm, None, espera=False)
        ck(q.returncode != 0 and "contrase" in out(q), "7z %s sin contrasena: %s" % (nm, out(q)))
    ck("src/texto.txt" in out(lista("aes_cab.7z", "clave ñ")) and lista("aes_cab.7z").returncode != 0, "7z con la cabecera cifrada: lista solo con la contrasena")
    # solido y no solido, archivos vacios y carpetas
    ls = out(lista("z_lzma2.7z"))
    ck("d 0 00000000 0 src/sub/vacia" in ls and "src/vacio.txt" in ls, "7z: carpetas vacias y archivos vacios: " + ls[:400])
else:
    print("== sin py7zr: se omiten las pruebas de 7z")
if shutil.which("7z") or shutil.which("7za"):
    s7 = shutil.which("7z") or shutil.which("7za")
    for nm, args in (("ultra", ["-mx9"]), ("nosolido", ["-ms=off"]), ("bcj", ["-mf=BCJ"]), ("ppmd", ["-m0=PPMd"])):
        p = os.path.join(U, "c_%s.7z" % nm)
        subprocess.run([s7, "a", "-bd", "-y"] + args + [p, "src"], cwd=d, capture_output=True)
        q, dest = saca("c_%s.7z" % nm, espera=nm != "ppmd")
        if nm == "ppmd": ck(q.returncode != 0 and "todav" in out(q), "PPMd: se dice que no")
        else: compara("7z de la linea de ordenes " + nm, dest, "src/")

# ---------------------------------------------------------------- danados (ASan) y limites
base = {nm: lee(os.path.join(U, nm)) for nm in os.listdir(U) if os.path.isfile(os.path.join(U, nm)) and nm.split(".")[-1] in ("xz", "bz2", "zst", "7z", "lzma")}
rr = random.Random(9); casos = 0
for nm, dato in sorted(base.items()):
    for k in range(4):
        b = bytearray(dato)
        if not b: continue
        if k % 2 == 0:
            for _ in range(rr.randrange(1, 12)): b[rr.randrange(len(b))] = rr.getrandbits(8)
        else: b = b[:rr.randrange(len(b))]
        x = "x_" + nm
        open(os.path.join(U, x), "wb").write(bytes(b))
        for cmd in (["lista", os.path.join(d, "raiz"), "/usuario/" + x], ["saca", os.path.join(d, "raiz"), "/usuario/" + x, "/usuario/ox", "clave ñ"]):
            q = run(sis, *cmd); casos += 1
            ck(q.returncode in (0, 1) and b"AddressSanitizer" not in q.stderr and b"runtime error" not in q.stderr, "danado %s %s: %s" % (x, cmd[0], q.stderr[-600:]))
        os.remove(os.path.join(U, x)); shutil.rmtree(os.path.join(U, "ox"), ignore_errors=True)
# un xz cortado y rellenado con ceros
pon("crc.xz", lzma.compress(b"hola", check=lzma.CHECK_CRC32)[:-30] + b"\0" * 30)
q, _ = saca("crc.xz", espera=False)
ck(q.returncode != 0, "xz roto: error")
# diccionario demasiado grande (lzma de 1 GiB de diccionario y 64 MiB de datos)
h = bytes([93]) + (1 << 30).to_bytes(4, "little") + (64 << 20).to_bytes(8, "little")
pon("grande.lzma", h + lzma.compress(b"a" * 100, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1}])[:50])
q, _ = saca("grande.lzma", espera=False)
ck(q.returncode != 0 and ("diccionario" in out(q) or "límites" in out(q)), "diccionario demasiado grande: " + out(q))

print("test_arc_461: %d comprobaciones (%d con datos danados), %d fallos" % (n, casos, fallos))
shutil.rmtree(d, ignore_errors=True)
sys.exit(1 if fallos else 0)
