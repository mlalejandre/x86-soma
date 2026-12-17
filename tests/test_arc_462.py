"""SOMA_462_RAR: RAR en el Compresor (extraer RAR 5 y RAR 2.9/3.x/4.x).
  - los descompresores por trozos (tests/arc_dec_462.c): los flujos de las muestras (LZ de RAR 5 y de RAR 3, PPMd, con filtros)
    con trozos al azar, el estado (y el monton de PPMd) copiado entre llamadas y la ventana recortada; y con el estado estropeado
  - la capa del sistema (arc.c, tests/arc_sis_461.c) con las muestras de tests/arc_462_muestras.py (hechas con rar 5.50): RAR 4
    con LZ, PPMd (orden y memoria), solido mezclando PPMd y LZ, filtros E8, Delta, audio, RGB e Itanium, AES-128 (datos y
    cabeceras), nombres en Unicode; RAR 5 con LZ, solido, filtros E8 y Delta, AES-256 (datos y cabeceras), BLAKE2sp (y su HMAC
    con contrasena); contrasena mala y sin contrasena; autoextraible; datos danados (ASan)
  - si esta `rar` en el equipo, ademas archivos nuevos hechos con el (RAR 5; y RAR 4 si sabe) con datos al azar
    python3 tests/test_arc_462.py"""
import base64, os, random, shutil, struct, subprocess, sys, tempfile
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.dont_write_bytecode = True                     # (sin __pycache__ en tests/)
sys.path.insert(0, os.path.join(RAIZ, "tests"))
from arc_462_muestras import MUESTRAS, hazlo, texto, exe, wav
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="arc462_")
INC = ["-Itests", "-Isrc", "-Isrc/core", "-Isrc/drivers", "-Isrc/fs", "-Isrc/net", "-Isrc/ui", "-Isrc/apps", "-Isrc/agent", "-Isrc/lang", "-Isrc/arch/x86_64", "-Isrc/fonts", "-Isrc/icons"]
DEC = ["tests/arc_dec_462.c", "src/apps/arc_vdec.c", "src/apps/arc_lzma.c", "src/apps/arc_bz2.c", "src/apps/zstd_dec.c", "src/apps/arc_rardec.c", "src/apps/arc_ppmd.c"]
SIS = ["tests/arc_sis_461.c", "src/apps/arc.c", "src/apps/arc_motor.c", "src/apps/arc_core.c", "src/apps/arc_ops.c", "src/apps/arc_inflate.c", "src/apps/arc_deflate.c",
       "src/apps/arc_flujos.c", "src/apps/arc_util.c", "src/apps/arc_7z.c", "src/apps/arc_vdec.c", "src/apps/arc_lzma.c", "src/apps/arc_bz2.c",
       "src/apps/zstd_dec.c", "src/apps/arc_rar.c", "src/apps/arc_rardec.c", "src/apps/arc_ppmd.c", "src/core/crypto.c", "src/core/tlscrypto.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
def compila(fuentes, exe_, extra):
    base = [cc, "-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-DPLATFORM_X86", "-DWEB_HOST_TEST"] + INC
    r = subprocess.run(base + san + fuentes + extra + ["-o", exe_], cwd=RAIZ, capture_output=True, text=True)
    if r.returncode:
        r = subprocess.run(base + fuentes + extra + ["-o", exe_], cwd=RAIZ, capture_output=True, text=True)
    ck(r.returncode == 0, "compila " + exe_ + ": " + r.stderr[:800])
    return r.returncode == 0
dec = os.path.join(d, "arc_dec"); sis = os.path.join(d, "arc_sis")
if not (compila(DEC, dec, []) and compila(SIS, sis, ["-lpthread"])):
    print("test_arc_462: %d comprobaciones, %d fallos" % (n, fallos)); sys.exit(1)
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a, timeout=900):
    return subprocess.run([str(x) for x in a], cwd=d, capture_output=True, env=env, timeout=timeout)
def out(p): return p.stdout.decode("utf-8", "replace") + p.stderr.decode("utf-8", "replace")[-800:]
U = os.path.join(d, "raiz", "usuario"); os.makedirs(U)
def lee(p): return open(p, "rb").read()
def saca(nombre, clave=None):
    dest = os.path.join(U, "o"); shutil.rmtree(dest, ignore_errors=True)
    q = run(sis, "saca", os.path.join(d, "raiz"), "/usuario/" + nombre, "/usuario/o", *([clave] if clave else []))
    return q, dest
def lista(nombre, clave=None):
    return run(sis, "lista", os.path.join(d, "raiz"), "/usuario/" + nombre, *([clave] if clave else []))
def compara(nombre, dest, archivos):
    for fn, dato in archivos:
        p = os.path.join(dest, fn)
        ck(os.path.exists(p) and lee(p) == dato, "%s: %s no es igual" % (nombre, fn))

# ---------------------------------------------------------------- las muestras (hechas con rar 5.50)
DATOS = {}
for nm, (clave, files, b64) in sorted(MUESTRAS.items()):
    raw = base64.b64decode(b64)
    DATOS[nm] = raw
    open(os.path.join(U, nm + ".rar"), "wb").write(raw)
    esperado = [(fn, hazlo(spec)) for fn, spec in files]
    ls = out(lista(nm + ".rar", clave))
    ck("formato RAR" in ls and all((" " + fn) in ls for fn, _ in esperado), nm + ": la lista " + ls[:500])
    q, dest = saca(nm + ".rar", clave)
    ck(q.returncode == 0, nm + ": extraer " + out(q))
    compara(nm, dest, esperado)
    if clave:
        q, dest = saca(nm + ".rar", "otra")
        ck(q.returncode != 0 and "contrase" in out(q), nm + ": con la contrasena mala " + out(q))
        q, dest = saca(nm + ".rar")
        ck(q.returncode != 0 and "contrase" in out(q), nm + ": sin contrasena " + out(q))
        if "_cab" in nm:
            ck(lista(nm + ".rar").returncode != 0, nm + ": los nombres cifrados: sin contrasena no se lista")
# un autoextraible (un programa delante)
open(os.path.join(U, "auto.exe"), "wb").write(b"MZ" + bytes(70000) + DATOS["r5_lz"])
q, dest = saca("auto.exe")
ck(q.returncode == 0 and lee(os.path.join(dest, "a.txt")) == hazlo(("texto", 20, 8000)), "autoextraible: " + out(q))

# ---------------------------------------------------------------- los flujos, con el descompresor solo
def vi(b, p):
    v = 0; s = 0
    while True:
        c = b[p]; p += 1; v |= (c & 0x7f) << s; s += 7
        if not c & 0x80: return v, p
def flujos5(b):
    p = 8; res = []
    while p < len(b):
        size, q = vi(b, p + 4); hend = q + size
        ty, q = vi(b, q); fl, q = vi(b, q); dat = 0
        if fl & 1: _, q = vi(b, q)
        if fl & 2: dat, q = vi(b, q)
        if ty == 2:
            ff, q = vi(b, q); unp, q = vi(b, q); _, q = vi(b, q)
            if ff & 2: q += 4
            if ff & 4: q += 4
            ci, q = vi(b, q); _, q = vi(b, q); nl, q = vi(b, q)
            res.append((b[q:q + nl].decode(), b[hend:hend + dat], unp, 0x20000 << ((ci >> 10) & 15), (ci >> 7) & 7, (ci >> 6) & 1))
        if ty == 5: break
        p = hend + dat
    return res
def flujos4(b):
    p = 7; res = []
    while p + 7 <= len(b):
        crc, ty, fl, hs = struct.unpack("<HBHH", b[p:p + 7]); add = 0
        if ty == 0x74:
            pack, unp = struct.unpack("<II", b[p + 7:p + 15]); ns = struct.unpack("<H", b[p + 26:p + 28])[0]
            nm = b[p + 32:p + 32 + ns].split(b"\0")[0].decode("latin-1").replace("\\", "/")
            res.append((nm, b[p + hs:p + hs + pack], unp, 0x10000 << ((fl & 0xE0) >> 5), b[p + 25] - 0x30, (fl >> 4) & 1)); add = pack
        elif ty == 0x7b: break
        elif fl & 0x8000: add = struct.unpack("<I", b[p + 7:p + 11])[0]
        p += hs + add
    return res
for nm, ver, que in (("r4_ppm", 3, "a.txt"), ("r4_ppm_o", 3, "a.txt"), ("r4_lz", 3, "d/b.txt"), ("r4_lz", 3, "a.txt"), ("r5_lz", 5, "d/b.txt"),
                     ("r5_lz", 5, "a.txt"), ("r4_e8", 3, "p.exe"), ("r5_e8", 5, "p.exe"), ("r4_delta", 3, "d.bin"), ("r4_rgb", 3, "i.bmp")):
    fl = (flujos5 if ver == 5 else flujos4)(DATOS[nm])
    hay = [f for f in fl if f[0] == que and f[4] != 0]
    ck(len(hay) == 1, "%s: el flujo de %s" % (nm, que))
    if not hay: continue
    _, dato, unp, dic, met, sol = hay[0]
    open(os.path.join(d, "c"), "wb").write(dato)
    q = run(dec, "rar%d" % ver, dic, unp, os.path.join(d, "c"), os.path.join(d, "o"))
    esp = dict((fn, spec) for fn, spec in MUESTRAS[nm][1])[que]
    if nm.endswith(("_e8", "_delta", "_rgb")):
        ck(q.returncode == 0 and len(lee(os.path.join(d, "o"))) == unp and "filtros=0" not in out(q), "%s: el descompresor solo (con filtros) %s" % (nm, out(q)))
    else:
        ck(q.returncode == 0 and lee(os.path.join(d, "o")) == hazlo(esp), "%s/%s: el descompresor solo %s" % (nm, que, out(q)))
    if que in ("a.txt", "d/b.txt") and nm in ("r4_ppm", "r4_lz", "r5_lz"):
        q = run(dec, "estado", "rar%d" % ver, dic, unp, os.path.join(d, "c"))
        ck(q.returncode == 0 and b"AddressSanitizer" not in q.stderr and b"runtime error" not in q.stderr, "%s: el estado estropeado %s" % (nm, out(q)))

# ---------------------------------------------------------------- con el rar del equipo, si esta
rar = shutil.which("rar")
if rar:
    rnd = random.Random(462)
    sabe4 = subprocess.run([rar, "a", "-ma4", "-inul", os.path.join(d, "p4.rar"), os.path.join(RAIZ, "README.md")], capture_output=True).returncode == 0
    n0 = n
    src = os.path.join(d, "src")
    for k, (opts, clave) in enumerate([(["-ma5", "-s"], None), (["-ma5", "-m5", "-md1m"], None), (["-ma5", "-hpñu", "-s"], "ñu"), (["-ma5", "-htb", "-pzz"], "zz"),
                                       (["-ma5", "-mce+", "-s"], None), (["-ma5", "-m1"], None), (["-ma5", "-m0", "-pzz"], "zz")] +
                                      ([(["-ma4", "-s", "-mct"], None), (["-ma4", "-mc10:8t+", "-pzz"], "zz"), (["-ma4", "-hpzz", "-mce+ ", "-s"], "zz")] if sabe4 else [])):
        shutil.rmtree(src, ignore_errors=True); os.makedirs(os.path.join(src, "c"))
        arch = [("t.txt", texto(rnd.randrange(1000), rnd.randrange(1, 400000))), ("c/p.exe", exe(rnd.randrange(1000), rnd.randrange(1, 200000))),
                ("s.wav", wav(rnd.randrange(1000), rnd.randrange(100, 200000))), ("c/r.bin", bytes(rnd.getrandbits(8) for _ in range(rnd.randrange(0, 30000)))),
                ("v.txt", b"")]
        for fn, dato in arch: open(os.path.join(src, fn), "wb").write(dato)
        a = os.path.join(U, "rar%d.rar" % k)
        q = subprocess.run([rar, "a", "-inul", "-r", "-ep1"] + [o.strip() for o in opts] + [a, src + "/"], capture_output=True)
        if q.returncode: print("== rar no ha podido con", opts); continue
        q, dest = saca("rar%d.rar" % k, clave)
        ck(q.returncode == 0, "rar %s: %s" % (opts, out(q)))
        compara("rar %s" % opts, dest, arch)
    # varios volumenes: se dice que no
    shutil.rmtree(src, ignore_errors=True); os.makedirs(src)
    open(os.path.join(src, "g.bin"), "wb").write(bytes(rnd.getrandbits(8) for _ in range(300000)))
    q = subprocess.run([rar, "a", "-inul", "-ep1", "-v100k", os.path.join(U, "vol.rar"), src + "/"], capture_output=True)
    vs = sorted(x for x in os.listdir(U) if x.startswith("vol"))
    if vs:
        q, _ = saca(vs[0])
        ck(q.returncode != 0 and "vol" in out(q), "varios volumenes: " + out(q))
    print("== con %s: %d comprobaciones%s" % (rar, n - n0, "" if sabe4 else " (no sabe hacer RAR 4)"))
else:
    print("== sin rar: solo las muestras")

# ---------------------------------------------------------------- danados (ASan)
rr = random.Random(9); casos = 0
for nm in sorted(DATOS):
    dato = DATOS[nm]; clave = MUESTRAS[nm][0] or "x"
    for k in range(5):
        b = bytearray(dato)
        if k % 3 == 0:
            for _ in range(rr.randrange(1, 12)): b[rr.randrange(len(b))] = rr.getrandbits(8)
        elif k % 3 == 1: b = b[:rr.randrange(len(b))]
        else:
            p = rr.randrange(len(b)); b[p:p + 40] = bytes(rr.getrandbits(8) for _ in range(40))
        open(os.path.join(U, "x.rar"), "wb").write(bytes(b))
        for cmd in (["lista", os.path.join(d, "raiz"), "/usuario/x.rar", clave], ["saca", os.path.join(d, "raiz"), "/usuario/x.rar", "/usuario/ox", clave]):
            q = run(sis, *cmd); casos += 1
            ck(q.returncode in (0, 1) and b"AddressSanitizer" not in q.stderr and b"runtime error" not in q.stderr, "danado %s %d %s: %s" % (nm, k, cmd[0], q.stderr[-600:]))
        shutil.rmtree(os.path.join(U, "ox"), ignore_errors=True)

print("test_arc_462: %d comprobaciones (%d con datos danados), %d fallos" % (n, casos, fallos))
shutil.rmtree(d, ignore_errors=True)
sys.exit(1 if fallos else 0)
