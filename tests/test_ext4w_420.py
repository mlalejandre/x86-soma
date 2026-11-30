#!/usr/bin/env python3
"""SOMA_420_EXT4W: escribir en ext4 con cuidado (src/core/ext4w.c), con ASan/UBSan, comprobado con e2fsck -fn y debugfs.

  - En 9 variantes de mke2fs (4 KiB, sin metadata_csum, sin uninit_bg, 1 KiB, sin 64bit, inodos de 128, sin flex_bg, sin diario,
    2 KiB) se copia un arbol (carpetas, nombres en UTF-8, vacio, 9 MiB, una carpeta con 300 entradas que crece): e2fsck -fn
    sin quejas, lo que saca debugfs es identico y la fecha de modificacion es la del original. Despues se borran archivos y se
    llena hasta que no cabe (el ultimo, a medias, se borra): e2fsck sigue sin quejas y lo reservado para root queda libre.
  - Grupos pequenos con mapas sin inicializar (BLOCK_UNINIT / INODE_UNINIT) y un disco muy troceado (arbol de extensiones de
    profundidad 1 y 2).
  - Lo que no se toca: diario pendiente, montado, con errores, ext3, cuotas, MMP, suma del superbloque mala; carpetas con
    indice (htree) o en linea (inline_data) no se usan, pero sus vecinas si.
Sin mke2fs/debugfs/e2fsck (un Mac) se omite."""
import os, random, re, shutil, subprocess, sys, tempfile
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
MAL = [0]


def herramienta(n):
    for d in ("", "/sbin/", "/usr/sbin/"):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p: return p
    return None


def run(args, **kw):
    return subprocess.run([herramienta(args[0])] + args[1:], capture_output=True, text=True, **kw)


def mal(que):
    MAL[0] += 1; print("FALLA:", que)


def mkfs(img, mib, opciones, src=None):
    if os.path.exists(img): os.unlink(img)
    with open(img, "wb") as f: f.truncate(mib << 20)
    r = run(["mke2fs", "-q", "-F", "-t", "ext4", "-E", "root_owner=0:0"] + opciones + (["-d", src] if src else []) + [img])
    if r.returncode: raise RuntimeError("mke2fs %s: %s" % (opciones, r.stderr[-400:]))


def fsck(img, que):
    r = run(["e2fsck", "-fn", img])
    if r.returncode: mal("%s: e2fsck -fn %d\n%s" % (que, r.returncode, r.stdout[-1500:]))
    return r.returncode == 0


def t(exe, img, *args):
    p = subprocess.run([exe, img] + list(args), capture_output=True, text=True, timeout=900)
    if "AddressSanitizer" in p.stderr or "runtime error" in p.stderr: mal("%s %s: %s" % (img, args, p.stderr[-1500:]))
    return p.stdout


def igual(img, ruta, src, td, que):
    out = os.path.join(td, "out")
    shutil.rmtree(out, ignore_errors=True); os.mkdir(out)
    run(["debugfs", "-R", "rdump %s %s" % (ruta, out), img])
    dst = os.path.join(out, os.path.basename(ruta))
    for base, dirs, files in os.walk(src):
        for n in files:
            a = os.path.join(base, n); b = os.path.join(dst, os.path.relpath(a, src))
            if not os.path.exists(b): mal("%s: falta %s" % (que, b)); return False
            if open(a, "rb").read() != open(b, "rb").read(): mal("%s: distinto %s" % (que, b)); return False
            if int(os.stat(a).st_mtime) != int(os.stat(b).st_mtime): mal("%s: fecha %s" % (que, b)); return False
    shutil.rmtree(out, ignore_errors=True)
    return True


def cuenta(img):
    r = run(["dumpe2fs", "-h", img])
    v = dict(re.findall(r"^(Free blocks|Reserved block count):\s+(\d+)", r.stdout, re.M))
    return int(v.get("Free blocks", 0)), int(v.get("Reserved block count", 0))


def arbol(src):
    r = random.Random(420)
    os.makedirs(os.path.join(src, "sub", "más"))
    for i in range(30): open(os.path.join(src, "f%02d.txt" % i), "wb").write(r.randbytes(r.randrange(0, 20000)))
    open(os.path.join(src, "grande.bin"), "wb").write(r.randbytes(9 << 20))
    open(os.path.join(src, "sub", "más", "año ñ.txt"), "wb").write(b"hola")
    open(os.path.join(src, "vacio"), "wb").close()
    for i in range(300): open(os.path.join(src, "sub", "n%03d_nombre_bastante_largo_para_llenar_bloques.dat" % i), "wb").write(r.randbytes(100))
    for base, dirs, files in os.walk(src):
        for n in files: os.utime(os.path.join(base, n), (1552000000 + r.randrange(10 ** 6),) * 2)


def troceado(td, exe, bs, mib, nfich, tam, que):
    """un disco lleno de archivos pequenos de los que se borra uno si y otro no: lo que se escribe sale muy troceado"""
    frag = os.path.join(td, "frag"); shutil.rmtree(frag, ignore_errors=True); os.makedirs(os.path.join(frag, "d"))
    for i in range(nfich): open(os.path.join(frag, "d", "%04d" % i), "wb").write(b"x" * 4096)
    img = os.path.join(td, "frag.img")
    mkfs(img, mib, ["-b", str(bs), "-m", "0"], frag)
    relleno = os.path.join(td, "relleno")                              # lo que queda libre se ocupa: solo quedan los huecos de los borrados
    open(relleno, "wb").write(b"\x01" * (max(cuenta(img)[0] - 80, 1) * bs))
    cmd = os.path.join(td, "rm.cmd")
    open(cmd, "w").write("write %s /relleno\n" % relleno + "".join("rm /d/%04d\n" % i for i in range(0, nfich, 2)))
    run(["debugfs", "-w", "-f", cmd, img])
    os.unlink(relleno)
    big = os.path.join(td, "big"); shutil.rmtree(big, ignore_errors=True); os.mkdir(big)
    open(os.path.join(big, "troceado.bin"), "wb").write(random.Random(bs).randbytes(tam))
    o = t(exe, img, "--copia", big, "/big")
    if "R 0 bien errores 0" not in o: mal("%s: %s" % (que, o[-500:]))
    fsck(img, que)
    igual(img, "/big", big, td, que)
    ex = run(["debugfs", "-R", "ex /big/troceado.bin", img]).stdout
    prof = max([int(m) for m in re.findall(r"^\s*\d+/\s*(\d+)", ex, re.M)] or [0])
    print("  %s: %d trozos, profundidad %d" % (que, len(re.findall(r"^\s*(\d+)/\s*\1\s", ex, re.M)), prof))
    o = t(exe, img, "--borra", "/big/troceado.bin")
    if "bien" not in o: mal("%s borra: %s" % (que, o))
    fsck(img, que + " (borrado)")
    o = t(exe, img, "--llena", "/lleno")
    if "R -31" not in o: mal("%s llena: %s" % (que, o))
    fsck(img, que + " (lleno)")
    shutil.rmtree(frag, ignore_errors=True); shutil.rmtree(big, ignore_errors=True); os.unlink(img)
    return prof


VARIANTES = [
    ("ext4", []), ("sin_csum", ["-O", "^metadata_csum"]), ("sin_uninit", ["-O", "^metadata_csum,^uninit_bg"]), ("b1024", ["-b", "1024"]),
    ("b1024_32bit", ["-b", "1024", "-O", "^64bit"]), ("i128", ["-I", "128"]), ("sin_flex", ["-O", "^flex_bg"]),
    ("sin_diario", ["-O", "^has_journal"]), ("b2048", ["-b", "2048", "-O", "^flex_bg,^64bit"]),
]


def main():
    if not all(herramienta(n) for n in ("mke2fs", "debugfs", "e2fsck", "dumpe2fs")) or os.environ.get("SOMA_SIN_HERRAMIENTAS"):
        if os.environ.get("HOST_REF") and sys.platform.startswith("linux"): sys.exit("test_ext4w_420: hacen falta mke2fs, debugfs, e2fsck y dumpe2fs (e2fsprogs)")
        print("== test_ext4w_420: sin e2fsprogs en este equipo: SE OMITE"); return 0
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "t")
        fuentes = ["tests/test_ext4w_420.c", "src/core/ext4w.c", "src/core/ext4.c"]
        r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-D_FILE_OFFSET_BITS=64",
                            "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe], capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[-2000:])
            if os.environ.get("HOST_REF"): sys.exit("no compila test_ext4w_420.c")
            print("== test_ext4w_420: no compila en este equipo (sin ASan?): SE OMITE"); return 0
        src = os.path.join(td, "src"); arbol(src)
        img = os.path.join(td, "e.img")
        for nombre, op in VARIANTES:
            mkfs(img, 48, op)
            o = t(exe, img, "--copia", src, "/rescate")
            if "R 0 bien errores 0" not in o: mal("%s copia: %s" % (nombre, o[-800:]))
            ok = fsck(img, nombre) and igual(img, "/rescate", src, td, nombre)
            o = t(exe, img, "--borra", "/rescate/grande.bin", "/rescate/f03.txt", "/rescate/sub/n150_nombre_bastante_largo_para_llenar_bloques.dat")
            if o.count(": bien") != 3: mal("%s borra: %s" % (nombre, o))
            ls = run(["debugfs", "-R", "ls /rescate", img]).stdout
            if "grande.bin" in ls or "f03.txt" in ls: mal("%s: sigue lo borrado" % nombre)
            fsck(img, nombre + " (borrado)")
            o = t(exe, img, "--llena", "/lleno")
            if "R -31" not in o or "a medias, borrado: bien" not in o: mal("%s llena: %s" % (nombre, o[-500:]))
            fsck(img, nombre + " (lleno)")
            libres, res = cuenta(img)
            if libres < res: mal("%s: se comio lo reservado para root (%d < %d)" % (nombre, libres, res))
            print("  %s: %s, lleno con %d bloques libres (%d reservados)" % (nombre, "bien" if ok else "MAL", libres, res))
        for nombre, op in (("grupos_8M", ["-g", "2048", "-O", "^flex_bg"]), ("grupos_8M_flex", ["-g", "2048"]), ("grupos_8M_b1024", ["-g", "8192", "-b", "1024", "-O", "^flex_bg"])):
            mkfs(img, 200, op)
            big = os.path.join(td, "big"); os.makedirs(big, exist_ok=True)
            open(os.path.join(big, "grande.bin"), "wb").write(random.Random(7).randbytes(40 << 20))
            uninit = run(["dumpe2fs", img]).stdout.count("BLOCK_UNINIT")
            for d, s in (("/big", big), ("/src", src)):
                o = t(exe, img, "--copia", s, d)
                if "R 0 bien errores 0" not in o: mal("%s copia: %s" % (nombre, o[-500:]))
            fsck(img, nombre); igual(img, "/big", big, td, nombre); igual(img, "/src", src, td, nombre)
            print("  %s: bien (%d grupos sin inicializar al empezar, %d al acabar)" % (nombre, uninit, run(["dumpe2fs", img]).stdout.count("BLOCK_UNINIT")))
            shutil.rmtree(big)
        if troceado(td, exe, 4096, 40, 3000, 5 << 20, "troceado_4k") < 1: mal("troceado_4k: deberia salir con hojas")
        if troceado(td, exe, 1024, 20, 3000, 5 << 20, "troceado_1k") < 2: mal("troceado_1k: deberia salir con profundidad 2")
        # lo que no se toca
        casos = [
            ("diario pendiente", [], "feature needs_recovery", "diario"), ("montado", [], "ssv state 0", "montado"),
            ("con errores", [], "ssv state 3", "errores"), ("ext3", ["-t", "ext3"], None, "ext3"), ("cuotas", ["-O", "quota"], None, "cuotas"),
            ("mmp", ["-O", "mmp"], None, "MMP"),
        ]
        for que, op, cmd, espera in casos:
            if op[:1] == ["-t"]:
                if os.path.exists(img): os.unlink(img)
                with open(img, "wb") as f: f.truncate(32 << 20)
                run(["mke2fs", "-q", "-F"] + op + [img])
            else: mkfs(img, 32, op)
            if cmd: run(["debugfs", "-w", "-R", cmd, img])
            o = t(exe, img, "--abre").strip()
            print("  %s: %s" % (que, o))
            if not o.startswith("NO") or espera not in o: mal("%s: %s" % (que, o))
        mkfs(img, 32, [])
        if t(exe, img, "--abre").strip() != "SI": mal("limpio: no se abre")
        with open(img, "r+b") as f: f.seek(1024 + 0x3FC); f.write(b"\0\0\0\0")
        o = t(exe, img, "--abre").strip(); print("  suma del superbloque mala: %s" % o)
        if "suma" not in o: mal("suma sb: %s" % o)
        hd = os.path.join(td, "hd"); os.makedirs(os.path.join(hd, "grande")); os.makedirs(os.path.join(hd, "peq"))
        for i in range(400): open(os.path.join(hd, "grande", "%04d_nombre_largo_largo" % i), "w").close()
        open(os.path.join(hd, "peq", "a"), "w").write("x")
        mkfs(img, 32, [], hd); run(["e2fsck", "-fyD", img])
        if "Root node dump" not in run(["debugfs", "-R", "htree /grande", img]).stdout: mal("htree: mke2fs/e2fsck no hizo el indice")
        o = t(exe, img, "--mkdir", "/grande/nueva") + t(exe, img, "--mkdir", "/peq/nueva")
        print("  " + o.strip().replace("\n", "\n  "))
        if "/grande/nueva: en esa carpeta no" not in o or "/peq/nueva: bien" not in o: mal("htree: " + o)
        fsck(img, "htree")
        mkfs(img, 32, ["-O", "inline_data"], hd)
        o = t(exe, img, "--mkdir", "/peq/nueva") + t(exe, img, "--mkdir", "/otra") + t(exe, img, "--mkdir", "/otra/x")
        print("  " + o.strip().replace("\n", "\n  "))
        if "/peq/nueva: en esa carpeta no" not in o or "/otra/x: bien" not in o: mal("inline: " + o)
        fsck(img, "inline_data")
    print("ext4w_420: %s" % ("%d FALLOS" % MAL[0] if MAL[0] else "TODO BIEN"))
    return 1 if MAL[0] else 0


if __name__ == "__main__":
    sys.exit(main())
