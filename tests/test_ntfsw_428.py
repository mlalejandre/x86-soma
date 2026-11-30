#!/usr/bin/env python3
"""SOMA_428_NTFSW: escribir en NTFS con cuidado (src/core/ntfsw.c), con ASan/UBSan, contra volumenes hechos con mkntfs.

  - Con clusters de 512, 1024, 4096 y 65536 bytes se copia un arbol (carpetas hondas, nombres con tildes, sinogramas y emoji,
    vacio, residentes y no residentes justo en el borde, 9 MiB, una carpeta con 400 entradas): el arbol que sale es identico
    (contenido y fecha) leido de tres maneras: tests/ntfs_revisa.py (Python, sin nada de fuera), el lector de SOMA
    (tests/test_ntfs_408.c) y ntfscat/ntfsls de ntfs-3g. Ademas tests/ntfs_revisa.py no se queja (indices en orden, mapas,
    $MFTMirr, volumen limpio) y ntfsfix -n y ntfsresize -i -n (que cuenta los clusters) tampoco.
  - 6000 archivos en una carpeta (el arbol del indice se parte y baja; el $MFT crece) y dos archivos escritos a la vez de cluster
    en cluster (muy troceados): uno pequeno sale bien; uno de 2 MiB no cabe en el registro y se descarta sin dejar nada.
  - Se llena hasta que no cabe: el ultimo, a medias, se descarta y queda libre lo que se guarda para Windows.
  - Lo que no se toca: sucio, diario con cosas pendientes (mirando la mas nueva de sus dos paginas de reinicio), hibernado; nombres que Windows no admite, nombres que ya estan
    (tambien con otras mayusculas), carpetas que no existen, carpetas comprimidas, cifradas o enlaces; y si algo existe.
  - Con root y FUSE (no en la CI): tambien montado con ntfs-3g, y escribiendo en una carpeta de 800 archivos hecha por ntfs-3g.
Sin mkntfs/ntfscat/ntfsls/ntfsfix/ntfsresize (un Mac) se omite."""
import os, random, shutil, struct, subprocess, sys, tempfile, zlib
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tests"))
import ntfs_revisa as R
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
MAL = [0]
HERRAMIENTAS = ("mkntfs", "ntfscat", "ntfsls", "ntfsfix", "ntfsresize")


def herramienta(n):
    for d in ("", "/sbin/", "/usr/sbin/"):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p: return p
    return None


def run(args, **kw):
    return subprocess.run([herramienta(args[0])] + args[1:], capture_output=True, **kw)


def mal(que):
    MAL[0] += 1; print("FALLA:", que)


def mkfs(img, mib, cluster=4096):
    if os.path.exists(img): os.unlink(img)
    with open(img, "wb") as f: f.truncate(mib << 20)
    r = run(["mkntfs", "-q", "-F", "-f", "-c", str(cluster), img])
    if r.returncode: raise RuntimeError("mkntfs: %s" % r.stderr[-400:])


def t(exe, img, *args):
    p = subprocess.run([exe, img] + list(args), capture_output=True, text=True, timeout=900)
    if "AddressSanitizer" in p.stderr or "runtime error" in p.stderr: mal("%s %s: %s" % (img, args, p.stderr[-1500:]))
    return p.stdout


def sano(img, que):
    """ntfs_revisa, ntfsfix -n y ntfsresize -i -n (cuenta los clusters de todo)"""
    q = R.revisa(img)
    for x in q[:10]: mal("%s: %s" % (que, x))
    r = run(["ntfsfix", "-n", img], text=True)
    if r.returncode or "successfully" not in r.stdout: mal("%s: ntfsfix -n\n%s" % (que, (r.stdout + r.stderr)[-800:]))
    r = run(["ntfsresize", "-i", "-f", "-n", img], text=True)
    if r.returncode or "rror" in r.stdout + r.stderr: mal("%s: ntfsresize -i\n%s" % (que, (r.stdout + r.stderr)[-800:]))
    return not q


def arbol(src):
    r = random.Random(428)
    os.makedirs(os.path.join(src, "sub", "más", "hondo", "más", "aún"))
    for i, n in enumerate([0, 1, 100, 599, 600, 601, 700, 4095, 4096, 4097, 20000, 65535, 65536, 65537, 100000, 300000]):
        open(os.path.join(src, "f%02d.txt" % i), "wb").write(r.randbytes(n))
    open(os.path.join(src, "grande.bin"), "wb").write(r.randbytes(9 << 20))
    open(os.path.join(src, "sub", "más", "hondo", "año ñ €.txt"), "wb").write(b"hola")
    open(os.path.join(src, "sub", "漢字 😀.txt"), "wb").write(b"unicode")
    open(os.path.join(src, "sub", "más", "hondo", "más", "aún", "x" * 200 + ".txt"), "wb").write(b"largo")
    for i in range(400):
        open(os.path.join(src, "sub", "n%03d_nombre_bastante_largo_para_llenar_bloques.dat" % i), "wb").write(r.randbytes(r.randrange(0, 3000)))
    for base, dirs, files in os.walk(src):
        for n in files: os.utime(os.path.join(base, n), (1552000000 + r.randrange(10 ** 6),) * 2)


def igual(img, ruta, src, lector, que, ntfscat=False):
    """el arbol de ruta, leido por ntfs_revisa (contenido y fecha), por el lector de SOMA y, si se pide, por ntfscat/ntfsls"""
    esp = {}
    for base, dirs, files in os.walk(src):
        for n in dirs: esp["/" + os.path.relpath(os.path.join(base, n), src)] = None
        for n in files: esp["/" + os.path.relpath(os.path.join(base, n), src)] = os.path.join(base, n)
    l = R.lista(img, ruta)
    if set(l) != set(esp): mal("%s: sobran %s, faltan %s" % (que, sorted(set(l) - set(esp))[:5], sorted(set(esp) - set(l))[:5])); return False
    for p, h in esp.items():
        d, c, mt = l[p]
        if (h is None) != d: mal("%s: %s carpeta o no" % (que, p)); return False
        if h and (open(h, "rb").read() != c or int(os.stat(h).st_mtime) != mt): mal("%s: %s distinto (contenido o fecha)" % (que, p)); return False
    som = {}
    for linea in subprocess.run([lector, img], capture_output=True, text=True).stdout.splitlines():
        c = linea.split("\t")
        if len(c) == 4 and c[1].startswith(ruta + "/"): som[c[1][len(ruta):]] = c
    for p, h in esp.items():
        c = som.get(p)
        if c is None: mal("%s: el lector de SOMA no ve %s" % (que, p)); return False
        if h and (int(c[2]) != os.path.getsize(h) or c[3] != "%08x" % (zlib.crc32(open(h, "rb").read()) & 0xFFFFFFFF)):
            mal("%s: el lector de SOMA lee distinto %s" % (que, p)); return False
    if ntfscat:
        for p, h in esp.items():
            if h and run(["ntfscat", img, ruta + p]).stdout != open(h, "rb").read(): mal("%s: ntfscat %s distinto" % (que, p)); return False
            if h is None:
                ls = set(run(["ntfsls", "-p", ruta + p, img], text=True).stdout.split("\n")) - {"", ".", ".."}
                if ls != set(os.listdir(src + p)): mal("%s: ntfsls %s distinto" % (que, p)); return False
    return True


def cambia_registro(img, k, cambia):
    """cambia el registro k del $MFT (y de $MFTMirr si esta alli) con sus correcciones (USA)"""
    v = R.Vol(img)
    off = k * v.rs; pos = []
    for vcn, lcn, ln in v.mft_runs:
        if off < ln * v.cl: pos.append(lcn * v.cl + off); break
        off -= ln * v.cl
    if k < 4: pos.append(v.mirr_lcn * v.cl + k * v.rs)
    b = v.rec(k); cambia(b, v)
    uo, uc = R.u16(b, 4), R.u16(b, 6); usn = bytes(b[uo:uo + 2])
    for i in range(1, uc):
        b[uo + 2 * i:uo + 2 * i + 2] = b[i * 512 - 2:i * 512]; b[i * 512 - 2:i * 512] = usn
    v.f.close()
    with open(img, "r+b") as f:
        for p in pos: f.seek(p); f.write(b)


def sucio(b, v):
    for tp, nm, a in v.atribs(b):
        if tp == 0x70:
            o = bytes(b).index(a) + R.u16(a, 0x14) + 10
            b[o] |= 1


def diario(img, paginas):
    """las dos paginas de reinicio de $LogFile: [(lsn, flags), ...] (flags 2 = limpio; sin clientes en uso = 0)"""
    v = R.Vol(img); lg = v.atrib(v.rec(2), 0x80); lcn = v.tramos(lg)[0][1]; v.f.close()
    with open(img, "r+b") as f:
        for i, (lsn, flags) in enumerate(paginas):
            p = bytearray(4096); p[0:4] = b"RSTR"; struct.pack_into("<HHQIIHHH", p, 4, 0x1E, 9, 0, 4096, 4096, 0x30, 1, 1)
            struct.pack_into("<QHHHH", p, 0x30, lsn, 1, 0xFFFF, 0, flags)
            f.seek(lcn * v.cl + i * 4096); f.write(p)


def hay_fuse():
    if not (hasattr(os, "geteuid") and os.geteuid() == 0 and shutil.which("ntfs-3g") and os.path.exists("/dev/fuse")): return False
    td = tempfile.mkdtemp(prefix="ntfsw428p_")
    try:
        img = os.path.join(td, "p.img"); mnt = os.path.join(td, "m"); os.makedirs(mnt); mkfs(img, 8)
        ok = subprocess.run(["ntfs-3g", img, mnt], capture_output=True).returncode == 0 and os.path.ismount(mnt)
        subprocess.run(["umount", mnt], capture_output=True)
        return ok
    finally:
        shutil.rmtree(td, ignore_errors=True)


def con_fuse(td, exe, lector, src):
    img = os.path.join(td, "f.img"); mnt = os.path.join(td, "mnt"); os.makedirs(mnt, exist_ok=True)
    mkfs(img, 96)
    subprocess.run(["ntfs-3g", img, mnt], check=True, capture_output=True)
    try:
        os.makedirs(os.path.join(mnt, "linux"))
        for i in range(800): open(os.path.join(mnt, "linux", "de_linux_%04d.txt" % i), "w").write("%d\n" % i)
    finally:
        subprocess.run(["umount", mnt], capture_output=True)
    o = t(exe, img, "--muchos", "/linux/soma", "300") + t(exe, img, "--copia", src, "/linux/rescate")
    if "R 0 bien hechos 300" not in o or "R 0 bien errores 0" not in o: mal("fuse: %s" % o[-500:])
    for i in range(0, 800, 7):
        if t(exe, img, "--pon", "/linux/de_linux_%04d.txt" % i, os.devnull).strip().endswith("bien"): mal("fuse: pisa uno de Linux")
    o = "".join(t(exe, img, "--pon", "/linux/z%03d.bin" % i, os.path.join(src, "f%02d.txt" % (i % 16))) for i in range(200))
    if o.count(": bien") != 200: mal("fuse: entre los de Linux: %s" % o[-300:])
    sano(img, "fuse")
    subprocess.run(["ntfs-3g", "-o", "ro", img, mnt], check=True, capture_output=True)
    try:
        ls = os.listdir(os.path.join(mnt, "linux"))
        if len(ls) != 800 + 2 + 200: mal("fuse: ntfs-3g ve %d en /linux" % len(ls))
        for i in range(800):
            if open(os.path.join(mnt, "linux", "de_linux_%04d.txt" % i)).read() != "%d\n" % i: mal("fuse: estropeado de_linux_%04d" % i); break
        r = subprocess.run(["diff", "-r", src, os.path.join(mnt, "linux", "rescate")], capture_output=True, text=True)
        if r.returncode: mal("fuse: diff -r\n" + r.stdout[-800:])
    finally:
        subprocess.run(["umount", mnt], capture_output=True)
    print("  con FUSE: una carpeta de ntfs-3g con 800, y 502 mas de SOMA: bien")


def main():
    if not all(herramienta(n) for n in HERRAMIENTAS) or os.environ.get("SOMA_SIN_HERRAMIENTAS"):
        if os.environ.get("HOST_REF") and sys.platform.startswith("linux"): sys.exit("test_ntfsw_428: hacen falta %s (ntfs-3g)" % ", ".join(HERRAMIENTAS))
        print("== test_ntfsw_428: sin las herramientas de ntfs-3g en este equipo: SE OMITE"); return 0
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "t"); lector = os.path.join(td, "l")
        for salida, fuentes in ((exe, ["tests/test_ntfsw_428.c", "src/core/ntfsw.c", "src/core/ntfs.c"]), (lector, ["tests/test_ntfs_408.c", "src/core/ntfs.c"])):
            r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-D_FILE_OFFSET_BITS=64",
                                "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", salida], capture_output=True, text=True)
            if r.returncode:
                print(r.stderr[-2000:])
                if os.environ.get("HOST_REF"): sys.exit("no compila " + fuentes[0])
                print("== test_ntfsw_428: no compila en este equipo (sin ASan?): SE OMITE"); return 0
        src = os.path.join(td, "src"); arbol(src)
        img = os.path.join(td, "n.img")
        for cl in (4096, 512, 1024, 65536):
            mkfs(img, 96, cl)
            o = t(exe, img, "--copia", src, "/rescate")
            if "R 0 bien errores 0" not in o: mal("cluster %d copia: %s" % (cl, o[-800:]))
            ok = sano(img, "cluster %d" % cl) and igual(img, "/rescate", src, lector, "cluster %d" % cl, ntfscat=cl == 4096)
            print("  cluster de %d: %s" % (cl, "bien" if ok else "MAL"))
        # una escritura que falla (un cable, un sector malo): el volumen se queda marcado como sucio y no se vuelve a escribir en el
        peq = os.path.join(td, "peq"); os.makedirs(os.path.join(peq, "d"))
        for i in range(60): open(os.path.join(peq, "d", "p%02d_%s.txt" % (i, "x" * 60)), "wb").write(bytes([i]) * (i * 97))
        mkfs(img, 16); limpio = img + ".limpio"; shutil.copy(img, limpio)
        o = t(exe, img, "--copia", peq, "/p", "1")
        total = int(o.split("escrituras ")[1].split()[0]) if "escrituras " in o else 0
        if "R 0 bien errores 0" not in o or total < 50: mal("falla: copia sin fallos: " + o[-300:])
        probados = sucios = 0
        for n in sorted(set([1, 2, 3, total - 1, total] + random.Random(1).sample(range(4, total - 1), 40))):
            shutil.copy(limpio, img)
            o = t(exe, img, "--copia", peq, "/p", "1", str(n))
            if " roto" not in o: mal("falla %d/%d: no se entera: %s" % (n, total, o[-300:]))
            if t(exe, img, "--abre").startswith("NO"): sucios += 1
            elif R.revisa(img): mal("falla %d/%d: ni sucio ni bien: %s" % (n, total, R.revisa(img)[:3]))
            probados += 1
        os.unlink(limpio)
        print("  una escritura que falla (%d de %d sitios): queda sucio (%d) o sin tocar" % (probados, total, sucios))
        # muchos en una carpeta, y troceados
        mkfs(img, 128)
        o = t(exe, img, "--muchos", "/muchos", "6000")
        if "R 0 bien hechos 6000" not in o: mal("muchos: " + o[-300:])
        v = R.Vol(img); ent = R.entradas(v, [m for n, m, fn in R.entradas(v, 5) if n == "muchos"][0])
        mft = len(v.tramos(v.atrib(v.rec(0), 0x80))); v.f.close()
        if len(ent) != 6000: mal("muchos: %d entradas" % len(ent))
        o = t(exe, img, "--entrelaza", "/tr1", "96") + t(exe, img, "--entrelaza", "/tr2", "2048")
        if o.count(": bien") != 2 or o.count("troceado") != 2: mal("entrelaza: " + o)
        v = R.Vol(img)
        for x in (0, 1):
            d = R.lista(img, "/tr1")["/%s.bin" % "ab"[x]][1]
            if d != bytes(((i >> 9) * 131 + i * 7 + x * 61) & 255 for i in range(96 * 1024)): mal("entrelaza: %s.bin distinto" % "ab"[x])
        tr = R.entradas(v, [m for n, m, fn in R.entradas(v, 5) if n == "tr1"][0])
        trozos = len(v.tramos(v.atrib(v.rec(tr[0][1]), 0x80))); v.f.close()
        if trozos < 20: mal("entrelaza: solo %d trozos" % trozos)
        if R.lista(img, "/tr2"): mal("entrelaza: queda algo de lo descartado en /tr2")
        sano(img, "muchos y troceados")
        print("  6000 en una carpeta (el $MFT en %d trozos) y troceados (%d trozos; el de 2 MiB, descartado): bien" % (mft, trozos))
        # lleno
        for cl in (4096, 512):
            mkfs(img, 48, cl)
            o = t(exe, img, "--llena", "/lleno")
            if "R -41" not in o or "a medias, descartado" not in o: mal("llena %d: %s" % (cl, o[-300:]))
            sano(img, "lleno %d" % cl)
            v = R.Vol(img); bm = v.datos(6)
            libres = sum(1 for c in range(v.ncl) if not bm[c // 8] >> (c % 8) & 1); v.f.close()
            guarda = min(v.ncl // 50, (64 << 20) // v.cl)
            if libres < guarda: mal("llena %d: se comio lo de Windows (%d < %d)" % (cl, libres, guarda))
            print("  lleno (cluster de %d): %d clusters libres, %d guardados para Windows" % (cl, libres, guarda))
        # lo que no se toca
        mkfs(img, 32)
        if t(exe, img, "--abre").strip() != "SI": mal("limpio: no se abre")
        hib = os.path.join(td, "hib")
        for cab, espera in ((b"HIBR", "NO"), (b"hibr", "NO"), (b"\0\0\0\0", "SI"), (b"wake", "SI")):
            mkfs(img, 32)
            open(hib, "wb").write(cab + bytes(8188))
            t(exe, img, "--pon", "/hiberfil.sys", hib)
            o = t(exe, img, "--abre").strip()
            if not o.startswith(espera) or (espera == "NO" and "hibernado" not in o): mal("hiberfil %r: %s" % (cab, o))
        print("  hibernado (HIBR/hibr): NO; hiberfil.sys a ceros o de otra cosa: SI")
        mkfs(img, 32); cambia_registro(img, 3, sucio)
        o = t(exe, img, "--abre").strip(); print("  sucio: " + o)
        if not o.startswith("NO") or "sucio" not in o: mal("sucio: " + o)
        for paginas, espera, que in ((((5, 0),), "NO", "pendiente"), (((5, 2),), "SI", "limpio"), (((5, 2), (9, 0)), "NO", "la nueva pendiente"),
                                     (((9, 0), (5, 2)), "NO", "la nueva pendiente (primera)"), (((5, 0), (9, 2)), "SI", "la nueva limpia"),
                                     (((9, 2), (5, 0)), "SI", "la nueva limpia (primera)")):
            mkfs(img, 32); diario(img, paginas)
            o = t(exe, img, "--abre").strip(); print("  diario, %s: %s" % (que, o))
            if not o.startswith(espera): mal("diario %s: %s" % (que, o))
        mkfs(img, 32)
        uno = os.path.join(td, "uno"); open(uno, "wb").write(b"1")
        casos = [("--pon", "/x.txt", "bien"), ("--pon", "/X.TXT", "ya hay"), ("--pon", "/x.txt", "ya hay"), ("--mkdir", "/d", "bien"),
                 ("--mkdir", "/d", "bien"), ("--mkdir", "/x.txt", "ya hay"), ("--pon", "/a:b", "no lo admite"), ("--pon", "/fin.", "no lo admite"),
                 ("--pon", "/fin ", "no lo admite"), ("--pon", "/a\tb", "no lo admite"), ("--pon", "/no/x", "no existe"), ("--pon", "/x.txt/y", "no es una carpeta"),
                 ("--pon", "/d/" + "n" * 255, "bien"), ("--pon", "/d/" + "n" * 256, "no lo admite"), ("--pon", "/d/ñ😀", "bien")]
        for modo, ruta, espera in casos:
            o = t(exe, img, modo, ruta, uno) if modo == "--pon" else t(exe, img, modo, ruta)
            if espera not in o: mal("%s %s: %s (se esperaba %r)" % (modo, ruta, o.strip(), espera))
        o = t(exe, img, "--existe", "/x.txt", "/X.TXT", "/d", "/D/", "/d/ñ😀", "/nada", "/x.txt/y", "/d/nada", "/")
        par = [tuple(int(x) for x in l.rsplit(": ", 1)[-1].split()) for l in o.splitlines()]
        if [x[0] for x in par] != [1, 1, 2, 2, 1, 0, 0, 0, 2] or [x[1] for x in par][:6:4] != [1, 1] or par[5][1] >= 0:
            mal("existe y registro: " + o)
        sano(img, "nombres")
        print("  nombres y rutas: %d casos" % len(casos))
        for bit, que in ((0x400, "enlace (reparse)"), (0x800, "comprimida"), (0x4000, "cifrada")):
            mkfs(img, 32); t(exe, img, "--mkdir", "/c")
            v = R.Vol(img); k = [m for n, m, fn in R.entradas(v, 5) if n == "c"][0]; v.f.close()

            def marca(b, v, bit=bit):
                for tp, nm, a in v.atribs(b):
                    if tp == 0x10: o = bytes(b).index(a) + R.u16(a, 0x14) + 32; b[o:o + 4] = struct.pack("<I", R.u32(b, o) | bit)
            cambia_registro(img, k, marca)
            o = t(exe, img, "--pon", "/c/x", uno) + t(exe, img, "--mkdir", "/c/y")
            if o.count("en esa carpeta no se puede escribir") != 2: mal("carpeta %s: %s" % (que, o))
        print("  carpetas que no se tocan (enlace, comprimida, cifrada): bien")
        if hay_fuse(): con_fuse(td, exe, lector, src)
        else: print("  (sin root o FUSE: no se monta con ntfs-3g)")
    print("== test_ntfsw_428: %s" % ("BIEN" if not MAL[0] else "%d FALLOS" % MAL[0]))
    return 1 if MAL[0] else 0


if __name__ == "__main__":
    sys.exit(main())
