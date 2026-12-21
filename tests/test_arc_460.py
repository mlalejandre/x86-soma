"""SOMA_460_COMPRESOR: el nucleo del Compresor (arc_core, arc_ops, arc_inflate, arc_deflate) con la herramienta tests/arc_cli_460.c.
  - leer lo que hacen otros: zip/unzip (deflate, guardado, ZipCrypto), zipfile de Python (ZIP64, nombres en UTF-8 y en CP437,
    bzip2 -> metodo no soportado), pyzipper (AES-128/192/256, AE-1 y AE-2), tar de GNU y tarfile (ustar, gnu, pax, nombres largos,
    enlaces), gzip (uno y varios miembros), tar.gz; ZIP autoextraible (con algo delante)
  - lo nuestro lo leen los demas: ZIP (todos los niveles, AES-256 con pyzipper), TAR y TAR.GZ con tarfile y tar, GZ con gzip
  - deflate: ida y vuelta con zlib y tamano parecido al de zlib
  - seguridad: rutas con "..", absolutas, con letra de unidad o con caracteres raros no salen de la carpeta; datos danados,
    cortados, CRC mal y bombas (dice medir menos de lo que sale) dan error sin romper nada (ASan)
    python3 tests/test_arc_460.py"""
import gzip, io, os, random, shutil, subprocess, sys, tarfile, tempfile, zipfile, zlib
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="arc460_")
exe = os.path.join(d, "arc_cli")
S = ["tests/arc_cli_460.c", "src/apps/arc_core.c", "src/apps/arc_ops.c", "src/apps/arc_inflate.c", "src/apps/arc_deflate.c", "src/core/crypto.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base = [cc, "-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-Isrc/apps", "-Isrc/core"]
r = subprocess.run(base + san + S + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base + S + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:800])
if r.returncode:
    print("test_arc_460: %d comprobaciones, %d fallos" % (n, fallos)); sys.exit(1)
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a):
    return subprocess.run([exe] + [str(x) for x in a], cwd=d, capture_output=True, env=env)
def out(p): return p.stdout.decode("utf-8", "replace")
def hay(prog): return shutil.which(prog) is not None
try:
    import pyzipper
except Exception:
    pyzipper = None

# ---------------------------------------------------------------- arbol de ejemplo
rnd = random.Random(460)
src = os.path.join(d, "src")
def pon(rel, data):
    p = os.path.join(src, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "wb") as f: f.write(data)
texto = "".join("linea %d: el veloz murcielago hindu comia feliz cardillo y kiwi\n" % i for i in range(20000)).encode()
pon("texto.txt", texto)
pon("azar.bin", bytes(rnd.getrandbits(8) for _ in range(200000)))
pon("vacio.txt", b"")
pon("carpeta/sub/uno.txt", b"uno\n")
pon("ñandú/año ü.txt", "acentos: áéíóú ñ €\n".encode())
pon("carpeta/repetido.dat", b"\x00" * 3000000)
pon("foto.jpg", bytes(rnd.getrandbits(8) for _ in range(5000)))
os.makedirs(os.path.join(src, "carpeta/vacia"), exist_ok=True)
largo = "/".join(["directorio_con_nombre_largo_%d" % i for i in range(5)]) + "/archivo_con_un_nombre_bastante_largo_para_pasar_de_cien.txt"
pon(largo, b"largo\n")
def arbol(raiz):
    res = {}
    for dp, dn, fn in os.walk(raiz):
        for x in dn:
            res[os.path.relpath(os.path.join(dp, x), raiz) + "/"] = None
        for x in fn:
            with open(os.path.join(dp, x), "rb") as f: res[os.path.relpath(os.path.join(dp, x), raiz)] = f.read()
    return res
ORIG = arbol(src)
def saca_y_compara(archivo, clave=None, quitar=""):
    dest = os.path.join(d, "o_" + os.path.basename(archivo) + ("_" + clave if clave else ""))
    shutil.rmtree(dest, ignore_errors=True)
    a = ["saca", archivo, dest] + ([clave] if clave else [])
    p = run(*a)
    ck(p.returncode == 0, "saca %s: %s %s" % (archivo, out(p)[-600:], p.stderr[-600:]))
    got = arbol(dest)
    if quitar:
        got = {k[len(quitar):] if k.startswith(quitar) else k: v for k, v in got.items()}
    ck(got == ORIG, "%s: lo sacado no es igual (%s)" % (archivo, sorted(set(got) ^ set(ORIG))[:6]))
    return p

# ---------------------------------------------------------------- leer lo de otros
names = sorted(ORIG)
def zipfile_de(nombre, comp=zipfile.ZIP_DEFLATED, z64=False, nivel=None):
    p = os.path.join(d, nombre)
    with zipfile.ZipFile(p, "w", comp, compresslevel=nivel) as z:
        for k in names:
            if ORIG[k] is None: z.writestr(zipfile.ZipInfo(k), b"")
            else:
                if z64:
                    with z.open(k, "w", force_zip64=True) as f: f.write(ORIG[k])
                else: z.writestr(k, ORIG[k])
    return p
for comp, nombre in ((zipfile.ZIP_DEFLATED, "py_deflate.zip"), (zipfile.ZIP_STORED, "py_store.zip")):
    saca_y_compara(zipfile_de(nombre, comp))
saca_y_compara(zipfile_de("py_z64.zip", zipfile.ZIP_DEFLATED, z64=True))
for lv in (1, 9):
    saca_y_compara(zipfile_de("py_l%d.zip" % lv, zipfile.ZIP_DEFLATED, nivel=lv))
p = zipfile_de("py_bz2.zip", zipfile.ZIP_BZIP2)
q = run("saca", p, os.path.join(d, "o_bz2"))
ck(q.returncode != 0 and "método de compresión" in out(q), "bzip2 dentro de un ZIP: se dice que no se sabe: " + out(q)[-300:])
# autoextraible: algo delante del ZIP
with open(os.path.join(d, "py_deflate.zip"), "rb") as f: z = f.read()
with open(os.path.join(d, "sfx.zip"), "wb") as f: f.write(b"MZ" + b"\x90" * 70000 + z)
saca_y_compara(os.path.join(d, "sfx.zip"))
# CP437 (sin el bit de UTF-8) y Info-ZIP
p = os.path.join(d, "cp437.zip")
with zipfile.ZipFile(p, "w") as z:
    zi = zipfile.ZipInfo("x"); zi.filename = "caf\u00e9.txt"; z.writestr(zi, b"cafe")
raw = open(p, "rb").read().replace("caf\u00e9.txt".encode("utf-8"), b"caf\x82.txt\x00"[:9])
# zipfile pone el bit 11 si el nombre no es ASCII; se hace a mano uno CP437
buf = io.BytesIO()
with zipfile.ZipFile(buf, "w") as z:
    zi = zipfile.ZipInfo("cafX.txt"); z.writestr(zi, b"cafe")
raw = buf.getvalue().replace(b"cafX.txt", b"caf\x82.txt")
open(p, "wb").write(raw)
ck("café.txt" in out(run("lista", p)), "nombre CP437: " + out(run("lista", p)))

if hay("zip"):
    for args, nombre in ((["-qr"], "zip_n.zip"), (["-qr0"], "zip_0.zip"), (["-qr9"], "zip_9.zip"), (["-qr", "-P", "secreto"], "zip_zc.zip")):
        dst = os.path.join(d, nombre)
        subprocess.run(["zip"] + args + [dst, "."], cwd=src, check=True)
        saca_y_compara(dst, "secreto" if "-P" in args else None)
    q = run("saca", os.path.join(d, "zip_zc.zip"), os.path.join(d, "o_mal"), "otra")
    ck(q.returncode != 0 and "contraseña" in out(q), "ZipCrypto con la clave mala: " + out(q)[-300:])
    q = run("saca", os.path.join(d, "zip_zc.zip"), os.path.join(d, "o_sin"))
    ck(q.returncode != 0 and "contraseña" in out(q), "ZipCrypto sin clave")
    # enlace simbolico dentro de un ZIP: no se crea
    os.symlink("texto.txt", os.path.join(d, "enl"))
    subprocess.run(["zip", "-qy", os.path.join(d, "enl.zip"), "enl"], cwd=d, check=True)
    o = out(run("lista", os.path.join(d, "enl.zip")))
    ck("\nl 9 " in o, "enlace en ZIP: " + o)
else:
    print("== sin zip: se omiten las pruebas con zip/unzip")

if pyzipper:
    for bits, nombre in ((128, "aes128.zip"), (192, "aes192.zip"), (256, "aes256.zip")):
        p = os.path.join(d, nombre)
        with pyzipper.AESZipFile(p, "w", compression=pyzipper.ZIP_DEFLATED, encryption=pyzipper.WZ_AES) as z:
            z.setpassword(b"clave aes"); z.setencryption(pyzipper.WZ_AES, nbits=bits)
            for k in names:
                if ORIG[k] is None: z.writestr(k, b"")
                else: z.writestr(k, ORIG[k])
        saca_y_compara(p, "clave aes")
        q = run("saca", p, os.path.join(d, "o_aesmal"), "otra")
        ck(q.returncode != 0 and "contraseña" in out(q), "AES con la clave mala: " + out(q)[-200:])
    # AES con un byte cambiado en medio: la firma HMAC lo descubre
    raw = bytearray(open(os.path.join(d, "aes256.zip"), "rb").read())
    i = raw.find(b"linea") if raw.find(b"linea") > 0 else len(raw) // 3
    raw[len(raw) // 3] ^= 0x40
    open(os.path.join(d, "aes_mal.zip"), "wb").write(raw)
    q = run("saca", os.path.join(d, "aes_mal.zip"), os.path.join(d, "o_aesx"), "clave aes")
    ck(q.returncode != 0, "AES con un byte cambiado: error")
else:
    print("== sin pyzipper: se omiten las pruebas de AES con pyzipper")

for fmt, nombre in ((tarfile.USTAR_FORMAT, "py_ustar.tar"), (tarfile.GNU_FORMAT, "py_gnu.tar"), (tarfile.PAX_FORMAT, "py_pax.tar")):
    p = os.path.join(d, nombre)
    try:
        with tarfile.open(p, "w", format=fmt) as t:
            for k in names: t.add(os.path.join(src, k.rstrip("/")), arcname=k.rstrip("/"), recursive=False)
        saca_y_compara(p)
    except ValueError as e:
        ck(fmt == tarfile.USTAR_FORMAT, "tarfile " + nombre + ": " + str(e))       # ustar no admite el nombre largo
for modo, nombre in (("w:gz", "py.tgz"), ("w:gz", "py.tar.gz")):
    p = os.path.join(d, nombre)
    with tarfile.open(p, modo, format=tarfile.PAX_FORMAT) as t:
        for k in names: t.add(os.path.join(src, k.rstrip("/")), arcname=k.rstrip("/"), recursive=False)
    saca_y_compara(p)
    ck("formato TAR.GZ" in out(run("lista", p)), "tar.gz detectado")
# un tar.gz con otro nombre: se reconoce por dentro
shutil.copy(os.path.join(d, "py.tgz"), os.path.join(d, "raro.gz"))
ck("formato TAR.GZ" in out(run("lista", os.path.join(d, "raro.gz"))), "tar.gz llamado .gz")
if hay("tar"):
    subprocess.run(["tar", "cf", os.path.join(d, "gnu.tar"), "."], cwd=src, check=True, env=dict(os.environ, COPYFILE_DISABLE="1"))
    saca_y_compara(os.path.join(d, "gnu.tar"), quitar="./")
    subprocess.run(["tar", "czf", os.path.join(d, "gnu.tgz"), "."], cwd=src, check=True, env=dict(os.environ, COPYFILE_DISABLE="1"))
    saca_y_compara(os.path.join(d, "gnu.tgz"), quitar="./")
# enlaces en tar: se listan y no se crean
p = os.path.join(d, "enl.tar")
with tarfile.open(p, "w") as t:
    ti = tarfile.TarInfo("enlace"); ti.type = tarfile.SYMTYPE; ti.linkname = "/etc/passwd"; t.addfile(ti)
    ti = tarfile.TarInfo("duro"); ti.type = tarfile.LNKTYPE; ti.linkname = "enlace"; t.addfile(ti)
    ti = tarfile.TarInfo("normal.txt"); ti.size = 3; t.addfile(ti, io.BytesIO(b"abc"))
o = out(run("lista", p))
ck("l 0 0 00000000 0 0 enlace" in o and "l 0 0 00000000 0 0 duro" in o and "f 3 3" in o, "enlaces en TAR: " + o)
q = run("saca", p, os.path.join(d, "o_enl"))
ck(q.returncode == 0 and not os.path.lexists(os.path.join(d, "o_enl/enlace")) and open(os.path.join(d, "o_enl/normal.txt")).read() == "abc", "enlaces no se crean")
# gzip de uno y de varios miembros
p = os.path.join(d, "datos.txt.gz")
with gzip.open(p, "wb") as f: f.write(texto)
q = run("saca", p, os.path.join(d, "o_gz"))
ck(q.returncode == 0 and open(os.path.join(d, "o_gz/datos.txt"), "rb").read() == texto, "gzip: " + out(q))
o = out(run("lista", p)); ck("f %d " % len(texto) in o and "datos.txt" in o, "gzip listado: " + o)
p = os.path.join(d, "multi.gz")
open(p, "wb").write(gzip.compress(b"primero ") + gzip.compress(b"segundo") + b"\x00" * 100)
q = run("saca", p, os.path.join(d, "o_multi"))
ck(q.returncode == 0 and open(os.path.join(d, "o_multi/multi"), "rb").read() == b"primero segundo", "gzip de varios miembros: " + out(q))

# ---------------------------------------------------------------- lo nuestro lo leen los demas
tops = sorted(x for x in os.listdir(src))
for lv in (0, 1, 6, 9):
    p = os.path.join(d, "nuestro_%d.zip" % lv)
    q = run("crea", "zip", p, lv, "-", src, *tops)
    ck(q.returncode == 0, "crea zip nivel %d: %s" % (lv, out(q)))
    with zipfile.ZipFile(p) as z:
        ck(z.testzip() is None, "zipfile: testzip nivel %d" % lv)
        got = {}
        for zi in z.infolist():
            got[zi.filename] = None if zi.is_dir() else z.read(zi)
        ck(got == ORIG, "zipfile lee lo nuestro (nivel %d): %s" % (lv, sorted(set(got) ^ set(ORIG))[:5]))
        ck(z.getinfo("foto.jpg").compress_type == zipfile.ZIP_STORED, "lo ya comprimido va guardado")
        ck(z.getinfo("ñandú/año ü.txt").flag_bits & 0x800, "nombres en UTF-8 con el bit 11")
    saca_y_compara(p)
    if hay("unzip"):
        t = subprocess.run(["unzip", "-tq", p], capture_output=True, text=True)
        ck(t.returncode == 0, "unzip -t nivel %d: %s" % (lv, t.stdout[-300:]))
ck(os.path.getsize(os.path.join(d, "nuestro_9.zip")) < os.path.getsize(os.path.join(d, "nuestro_0.zip")) // 2, "comprime")
if hay("zip"):
    ck(os.path.getsize(os.path.join(d, "nuestro_6.zip")) < os.path.getsize(os.path.join(d, "zip_n.zip")) * 1.05, "tan pequeno como el de zip (5%)")
p = os.path.join(d, "nuestro_aes.zip")
q = run("crea", "zip", p, 6, "Clave ñ 123", src, *tops)
ck(q.returncode == 0, "crea zip con AES")
saca_y_compara(p, "Clave ñ 123")
q = run("saca", p, os.path.join(d, "o_nmal"), "Clave n 123")
ck(q.returncode != 0 and "contraseña" in out(q), "lo nuestro con la clave mala")
if pyzipper:
    with pyzipper.AESZipFile(p) as z:
        z.setpassword("Clave ñ 123".encode())
        got = {zi.filename: (None if zi.is_dir() else z.read(zi)) for zi in z.infolist()}
        ck(got == ORIG, "pyzipper lee nuestro AES-256")
if hay("7z"):
    # SOMA_937_GITHUB_VERDE: el 7z del Mac de GitHub rechazaba la clave con "ñ" (no la pasa a UTF-8 como el 7-Zip de Linux).
    # Siempre: 7z lee nuestro AES con una clave ASCII. Con la "ñ" se le da un entorno UTF-8; si aun asi falla, solo en el Mac
    # es un aviso (es como ese 7z convierte la clave, no nuestro cifrado: en Linux el mismo archivo pasa y se exige).
    utf8 = dict(os.environ, LC_ALL="en_US.UTF-8" if sys.platform == "darwin" else "C.UTF-8")
    pa = os.path.join(d, "nuestro_aes_ascii.zip")
    q = run("crea", "zip", pa, 6, "Clave n 123", src, "texto.txt")
    ck(q.returncode == 0, "crea zip con AES y clave ASCII")
    t = subprocess.run(["7z", "t", "-pClave n 123", pa], capture_output=True, text=True, env=utf8)
    ck(t.returncode == 0, "7z prueba nuestro AES (clave ASCII): " + (t.stdout + t.stderr)[-300:])
    t = subprocess.run(["7z", "t", "-pClave ñ 123", p], capture_output=True, text=True, env=utf8)
    if t.returncode != 0 and sys.platform == "darwin":
        print("AVISO: el 7z de este Mac no acepta la clave con \u00f1 (como convierte la clave; con clave ASCII si lee nuestro AES)")
    else:
        ck(t.returncode == 0, "7z prueba nuestro AES (clave con \u00f1): " + (t.stdout + t.stderr)[-300:])
for fmt, modo in (("tar", "r:"), ("tgz", "r:gz")):
    p = os.path.join(d, "nuestro." + fmt)
    q = run("crea", fmt, p, 6, "-", src, *tops)
    ck(q.returncode == 0, "crea " + fmt + ": " + out(q))
    with tarfile.open(p, modo) as t:
        got = {}
        for ti in t.getmembers():
            got[ti.name + ("/" if ti.isdir() else "")] = None if ti.isdir() else t.extractfile(ti).read()
        ck(got == ORIG, "tarfile lee nuestro " + fmt + ": " + str(sorted(set(got) ^ set(ORIG))[:5]))
    saca_y_compara(p)
    if hay("tar"):
        t = subprocess.run(["tar", "tf", p], capture_output=True, text=True)
        ck(t.returncode == 0 and largo in t.stdout, "tar lista nuestro " + fmt)
p = os.path.join(d, "nuestro.gz")
q = run("crea", "gz", p, 9, "-", src, "texto.txt")
ck(q.returncode == 0 and gzip.decompress(open(p, "rb").read()) == texto, "gz nuestro con el gzip de Python")
ck(len(open(p, "rb").read()) < len(gzip.compress(texto, 9)) * 1.05, "gz nuestro tan pequeno como el de Python")

# ---------------------------------------------------------------- seguridad: rutas
for nombre, esperado in (("../../etc/passwd", "etc/passwd"), ("/etc/passwd", "etc/passwd"), ("C:\\Windows\\x.dll", "Windows/x.dll"),
                         ("a/./b/../c", "a/b/c"), ("con:dos*puntos?.txt", "con_dos_puntos_.txt"), ("..", ""), ("./", ""),
                         ("punto final. ", "punto final"), ("a\x01b", "a_b"), ("\u00f1/\u00e9", "\u00f1/\u00e9")):
    o = out(run("segura", nombre)).strip()
    ck(o.startswith("[" + esperado + "]"), "ruta segura %r -> %r (esperado %r)" % (nombre, o, esperado))
p = os.path.join(d, "malo.zip")
with zipfile.ZipFile(p, "w") as z:
    z.writestr("../../fuera.txt", b"no")
    z.writestr("/abs.txt", b"abs")
    z.writestr("bien.txt", b"si")
dest = os.path.join(d, "jaula", "dentro")
q = run("saca", p, dest)
ck(not os.path.exists(os.path.join(d, "jaula", "fuera.txt")) and not os.path.exists(os.path.join(d, "fuera.txt")), "zip-slip: nada fuera")
ck(open(os.path.join(dest, "fuera.txt")).read() == "no" and open(os.path.join(dest, "abs.txt")).read() == "abs", "zip-slip: dentro")

# ---------------------------------------------------------------- datos danados (ASan: sin romper nada)
base_zip = open(os.path.join(d, "nuestro_6.zip"), "rb").read()
base_tgz = open(os.path.join(d, "nuestro.tgz"), "rb").read()
base_tar = open(os.path.join(d, "nuestro.tar"), "rb").read()
rr = random.Random(7)
casos = 0
for nombre, datos in (("f.zip", base_zip), ("f.tgz", base_tgz), ("f.tar", base_tar)):
    for k in range(25):
        b = bytearray(datos)
        modo = k % 3
        if modo == 0:
            for _ in range(rr.randint(1, 20)): b[rr.randrange(len(b))] = rr.getrandbits(8)
        elif modo == 1:
            b = b[:rr.randrange(len(b))]
        else:
            i = rr.randrange(len(b)); b[i:i + 64] = bytes(rr.getrandbits(8) for _ in range(64))
        p = os.path.join(d, "x_" + nombre)
        open(p, "wb").write(bytes(b))
        for cmd in (["lista", p], ["saca", p, os.path.join(d, "o_x")]):
            q = run(*cmd)
            casos += 1
            ck(q.returncode in (0, 1) and b"ERROR: AddressSanitizer" not in q.stderr and b"runtime error" not in q.stderr,
               "danado %s %s: %d %s" % (nombre, cmd[0], q.returncode, q.stderr.decode(errors="replace")[-500:]))
        shutil.rmtree(os.path.join(d, "o_x"), ignore_errors=True)
# un ZIP que dice medir poco y descomprime mucho: se para
bomba = io.BytesIO()
with zipfile.ZipFile(bomba, "w", zipfile.ZIP_DEFLATED) as z: z.writestr("b.bin", b"\x00" * 5000000)
raw = bytearray(bomba.getvalue())
for sig in (b"PK\x01\x02", b"PK\x03\x04"):
    i = raw.find(sig)
    off = 24 if sig == b"PK\x01\x02" else 22
    raw[i + off:i + off + 4] = (1000).to_bytes(4, "little")
open(os.path.join(d, "bomba.zip"), "wb").write(raw)
q = run("saca", os.path.join(d, "bomba.zip"), os.path.join(d, "o_bomba"))
ck(q.returncode != 0 and os.path.getsize(os.path.join(d, "o_bomba/b.bin")) <= 2 * 1024 * 1024, "bomba: se para pronto")
# CRC mal
raw = bytearray(open(os.path.join(d, "py_store.zip"), "rb").read())
i = raw.find(b"linea 100:"); raw[i] ^= 1
open(os.path.join(d, "crc.zip"), "wb").write(raw)
q = run("saca", os.path.join(d, "crc.zip"), os.path.join(d, "o_crc"))
ck(q.returncode != 0 and "suma de comprobación" in out(q), "CRC mal: " + out(q)[-200:])

print("test_arc_460: %d comprobaciones (%d con datos danados), %d fallos" % (n, casos, fallos))
shutil.rmtree(d, ignore_errors=True)
sys.exit(1 if fallos else 0)
