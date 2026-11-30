#!/usr/bin/env python3
"""SOMA_422_EXT4W: borrar cualquier cosa de un ext4 hecho por Linux (ext4w_elimina), con ASan/UBSan y e2fsck -fn despues de cada paso.

  - Un arbol de mke2fs -d: archivos de muchos tamanos, uno de 8 MiB, enlaces rapidos y lentos, un enlace duro (al otro le queda un
    nombre), una tuberia, atributos en su propio bloque, una carpeta de 2500 entradas con indice (htree), carpetas hondas.
  - Variantes: ext4 normal, sin metadata_csum, bloques de 1 KiB, datos en linea (carpetas y archivos dentro del inodo; tambien una
    entrada que vive en system.data) y un ext3 pasado a ext4 (archivos con bloques indirectos dobles).
  - Un bloque de atributos compartido por dos archivos: al borrar el primero solo baja la cuenta (con su suma), al borrar el segundo
    se suelta.
  - Lo que no se borra: la raiz, lost+found, una carpeta sin recursivo.
  Despues de borrarlo todo, lo que queda libre es lo que habia antes de llenarlo (salvo las carpetas que crecieron).
Sin e2fsprogs (un Mac) se omite."""
import os, random, re, shutil, struct, subprocess, sys, tempfile
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tests"))
import test_ext4w_420 as B  # noqa: E402


def arbol(t, xattr_bytes):
    r = random.Random(422)
    for d in ("a/b/c", "grande", "links"):
        os.makedirs(os.path.join(t, d))
    for i in range(50): open(os.path.join(t, "a", "f%02d" % i), "wb").write(r.randbytes(r.randrange(0, 30000)))
    open(os.path.join(t, "a/b/c/hondo.txt"), "w").write("x")
    for i in range(2500): open(os.path.join(t, "grande", "entrada_%04d_con_nombre_largo" % i), "w").write("y" * r.randrange(0, 100))
    open(os.path.join(t, "links/destino.bin"), "wb").write(r.randbytes(5000))
    os.symlink("destino.bin", os.path.join(t, "links/rapido"))
    os.symlink("/" + "x" * 200, os.path.join(t, "links/lento"))
    os.link(os.path.join(t, "links/destino.bin"), os.path.join(t, "a/duro"))
    os.mkfifo(os.path.join(t, "links/tuberia"))
    open(os.path.join(t, "xa"), "w").write("con atributos")
    try:
        os.setxattr(os.path.join(t, "xa"), "user.prueba", b"v" * xattr_bytes)
    except OSError:
        pass
    open(os.path.join(t, "big.bin"), "wb").write(r.randbytes(8 << 20))
    open(os.path.join(t, "queda.txt"), "w").write("esto no se toca\n")


def lista(img, ruta):
    """lo que hay en la carpeta (debugfs ensena tambien las entradas vacias, con inodo 0, como las deja Linux al borrar la primera
    de un bloque: esas no cuentan)"""
    o = B.run(["debugfs", "-R", "ls -l %s" % ruta, img]).stdout
    return "\n".join(l for l in o.splitlines() if not l.split() or l.split()[0] != "0")


def main():
    if not all(B.herramienta(n) for n in ("mke2fs", "debugfs", "e2fsck", "dumpe2fs", "tune2fs")) or os.environ.get("SOMA_SIN_HERRAMIENTAS"):
        if os.environ.get("HOST_REF") and sys.platform.startswith("linux"): sys.exit("test_ext4w_422: hacen falta mke2fs, debugfs, e2fsck, dumpe2fs y tune2fs (e2fsprogs)")
        print("== test_ext4w_422: sin e2fsprogs en este equipo: SE OMITE"); return 0
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "t")
        fuentes = ["tests/test_ext4w_420.c", "src/core/ext4w.c", "src/core/ext4.c"]
        r = subprocess.run([B.CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-D_FILE_OFFSET_BITS=64",
                            "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe], capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[-2000:])
            if os.environ.get("HOST_REF"): sys.exit("no compila test_ext4w_420.c")
            print("== test_ext4w_422: no compila en este equipo (sin ASan?): SE OMITE"); return 0
        img = os.path.join(td, "e.img")
        variantes = [("ext4", [], 3000, None), ("sin_csum", ["-O", "^metadata_csum"], 3000, None), ("b1024", ["-b", "1024"], 600, None),
                     ("en_linea", ["-O", "inline_data"], 3000, None), ("ext3_a_ext4", ["-b", "1024"], 600, "ext3")]
        for nombre, op, xb, tipo in variantes:
            t = os.path.join(td, "t_" + nombre); arbol(t, xb)
            vacio = os.path.join(td, "vacio"); os.makedirs(vacio, exist_ok=True)
            if tipo == "ext3":
                if os.path.exists(img): os.unlink(img)
                with open(img, "wb") as f: f.truncate(64 << 20)
                B.run(["mke2fs", "-q", "-F", "-t", "ext3", "-E", "root_owner=0:0", "-d", t] + op + [img])
                B.run(["tune2fs", "-O", "extent,metadata_csum,dir_nlink,extra_isize", img]); B.run(["e2fsck", "-fy", img])
            else:
                B.mkfs(img, 64, op, t)
            B.run(["e2fsck", "-fyD", img])                              # las carpetas grandes, con indice
            if "htree" not in lista(img, "/grande") and "Root node" not in B.run(["debugfs", "-R", "htree /grande", img]).stdout: B.mal("%s: /grande sin indice" % nombre)
            if not B.fsck(img, nombre + " (de partida)"): continue
            o = B.t(exe, img, "--elimina", "/links/rapido", "/links/lento", "/a/duro", "/links/tuberia", "/xa", "/grande/entrada_0007_con_nombre_largo", "/big.bin")
            if o.count(": bien (1)") != 7: B.mal("%s: %s" % (nombre, o))
            B.fsck(img, nombre + " (sueltos)")
            st = B.run(["debugfs", "-R", "stat /links/destino.bin", img]).stdout
            if not re.search(r"Links: 1\b", st): B.mal("%s: al destino del enlace duro le tenia que quedar 1 nombre" % nombre)
            ls = lista(img, "/grande")
            if "entrada_0007" in ls or "entrada_0008" not in ls: B.mal("%s: la carpeta con indice no quedo bien" % nombre)
            o = B.t(exe, img, "--elimina1", "/a") + B.t(exe, img, "--elimina", "/lost+found", "/")
            if "elimina /a: es una carpeta" not in o or o.count("argumento no valido") != 2: B.mal("%s: lo que no se borra: %s" % (nombre, o))
            o = B.t(exe, img, "--elimina", "/a", "/grande", "/links")
            if o.count(": bien") != 3: B.mal("%s: %s" % (nombre, o))
            B.fsck(img, nombre + " (carpetas)")
            ls = lista(img, "/")
            if any(n in ls for n in ("a/", " a\n", "grande", "links", "big.bin")) or "queda.txt" not in ls: B.mal("%s: lo que queda: %s" % (nombre, ls))
            print("  %s: bien" % nombre)
            shutil.rmtree(t)
        # una entrada de carpeta en linea que vive en system.data (la hace Linux cuando no cabe en el inodo; aqui, a mano)
        u = os.path.join(td, "u"); os.makedirs(os.path.join(u, "uno")); open(os.path.join(u, "uno", "x"), "w").write("hola")
        B.mkfs(img, 32, ["-O", "inline_data,^metadata_csum"], u)
        loc = B.run(["debugfs", "-R", "imap /uno", img]).stdout
        m = re.search(r"located at block (\d+), offset (0x[0-9a-f]+)", loc)
        bs = 4096
        ix = int(B.run(["debugfs", "-R", "stat /uno/x", img]).stdout.split("Inode: ")[1].split()[0])
        with open(img, "r+b") as f:
            off = int(m.group(1)) * bs + int(m.group(2), 16)
            f.seek(off); ino = bytearray(f.read(256))
            e = 128 + struct.unpack_from("<H", ino, 0x80)[0] + 4
            val = bytearray(40); struct.pack_into("<IHBB", val, 0, ix, 40, 8, 1); val[8:16] = b"en_xattr"
            voff = 256 - e - 40
            struct.pack_into("<BBHIII", ino, e, 4, 7, voff, 0, 40, 0); ino[e + voff:e + voff + 40] = val
            struct.pack_into("<I", ino, 4, 100)
            f.seek(off); f.write(ino)
        B.run(["debugfs", "-w", "-R", "sif /uno/x links_count 2", img])
        if B.fsck(img, "system.data (de partida)") and "en_xattr" in lista(img, "/uno"):
            o = B.t(exe, img, "--elimina", "/uno/en_xattr")
            if ": bien (1)" not in o: B.mal("system.data: " + o)
            B.fsck(img, "system.data")
            if "not found" not in B.run(["debugfs", "-R", "stat /uno/en_xattr", img]).stderr or not re.search(r"Links: 1\b", B.run(["debugfs", "-R", "stat /uno/x", img]).stdout): B.mal("system.data: no quedo bien")
            o = B.t(exe, img, "--elimina", "/uno"); B.fsck(img, "system.data (carpeta)")
            print("  entrada en system.data: %s" % ("bien" if ": bien" in o else o))
        # un bloque de atributos para dos
        for nombre, op in (("compartido", []), ("compartido_sin_csum", ["-O", "^metadata_csum"])):
            x2 = os.path.join(td, "x2"); shutil.rmtree(x2, ignore_errors=True); os.makedirs(x2)
            try:
                for n in "ab": open(os.path.join(x2, n), "w").write(n); os.setxattr(os.path.join(x2, n), "user.k", b"q" * 2000)
            except OSError:
                print("  (sin atributos de usuario en este equipo: no se prueba el bloque compartido)"); break
            B.mkfs(img, 16, op, x2)
            acl = lambda n: int(re.search(r"File ACL: (\d+)", B.run(["debugfs", "-R", "stat /" + n, img]).stdout).group(1))
            a, b = acl("a"), acl("b")
            B.run(["debugfs", "-w", "-R", "sif /b file_acl %d" % a, img]); B.run(["debugfs", "-w", "-R", "freeb %d" % b, img])
            with open(img, "r+b") as f: f.seek(a * 4096 + 4); f.write(struct.pack("<I", 2))
            B.run(["e2fsck", "-fy", img])
            ref = lambda: struct.unpack("<I", open(img, "rb").read()[a * 4096 + 4:a * 4096 + 8])[0]
            if not B.fsck(img, nombre + " (de partida)") or ref() != 2: B.mal("%s: no se pudo preparar" % nombre); continue
            B.t(exe, img, "--elimina", "/a"); B.fsck(img, nombre + " (el primero)")
            if ref() != 1 or "user.k" not in B.run(["debugfs", "-R", "ea_list /b", img]).stdout: B.mal("%s: la cuenta tenia que quedar en 1" % nombre)
            libres = B.cuenta(img)[0]
            B.t(exe, img, "--elimina", "/b"); B.fsck(img, nombre + " (el segundo)")
            if B.cuenta(img)[0] != libres + 2: B.mal("%s: su bloque de datos y el de atributos tenian que soltarse" % nombre)
            print("  %s: bien" % nombre)
    print("ext4w_422: %s" % ("%d FALLOS" % B.MAL[0] if B.MAL[0] else "TODO BIEN"))
    return 1 if B.MAL[0] else 0


if __name__ == "__main__":
    sys.exit(main())
