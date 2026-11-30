#!/usr/bin/env python3
"""SOMA_408_NTFS: el lector de NTFS (src/core/ntfs.c) contra volumenes de verdad.

    python3 tests/test_ntfs_408.py              (lo llama make test)
    python3 tests/test_ntfs_408.py --fijo       regenera la imagen pequena de tests/ntfs_408.img.gz.b64 (hace falta root)

- Con mkntfs, ntfs-3g y FUSE (root): crea dos volumenes (cluster de 4096 y de 512), los llena con el NTFS de Linux (carpetas
  hondas, una carpeta con 700 archivos, nombres con tildes, sinogramas y emoji, nombres de 200 caracteres, archivos vacios y
  residentes, uno grande, dos fragmentados entre si, uno disperso, uno comprimido con LZNT1 y un enlace duro) y compara lo que
  lee SOMA (rutas, tamanos y CRC-32) con los archivos originales.
- Sin esas herramientas (la CI de GitHub, el Mac): usa la imagen pequena guardada en tests/ntfs_408.img.gz.b64 y su lista.
- Siempre: las piezas sueltas (--piezas) y 300 imagenes estropeadas al azar: nunca un fallo de memoria (ASan/UBSan)."""
import base64, gzip, os, random, shutil, subprocess, sys, tempfile, zlib

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
FIJO = os.path.join(RAIZ, "tests", "ntfs_408.img.gz.b64")
LISTA_FIJA = os.path.join(RAIZ, "tests", "ntfs_408.lista")
mal = []

def ck(c, m):
    if not c: mal.append(m); print("FALLA:", m)

def compila(td):
    exe = os.path.join(td, "test_ntfs_408")
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-I" + os.path.join(RAIZ, "src", "core"),
                        os.path.join(RAIZ, "tests", "test_ntfs_408.c"), os.path.join(RAIZ, "src", "core", "ntfs.c"), "-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"): sys.exit("no compila test_ntfs_408.c")
        print("== test_ntfs_408: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe

PEQUENO = [False]                                                   # la imagen guardada: datos que se comprimen bien

def datos(n, semilla):
    if PEQUENO[0]:
        b = b"".join(b"%d:%08d " % (semilla, i) + b"." * 48 + b"\n" for i in range(n // 60 + 1)); return b[:n]
    r = random.Random(semilla)
    return bytes(r.getrandbits(8) for _ in range(n)) if n < 4096 else r.randbytes(n)

def arbol(base, pequeno=False):
    """crea el arbol de prueba en base; devuelve {ruta: (tam, crc)} y las carpetas"""
    esper = {}
    def pon(rel, b):
        p = os.path.join(base, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f: f.write(b)
    pon("vacio.txt", b"")
    pon("uno.bin", b"x")
    pon("residente.txt", b"hola NTFS " * 40)
    pon("Carpeta/Sub/a.txt", b"hola\n")
    hondo = "/".join("n%d" % i for i in range(12))
    pon(hondo + "/fondo.txt", b"muy hondo\n")
    pon("Español/canción áéíóú Ñ.txt", b"tildes\n")
    pon("日本語/文書.txt", "文字".encode())
    pon("emoji/\U0001F600 cara.txt", b"emoji\n")
    pon("largo/" + "L" * 200 + ".txt", b"nombre largo\n")
    nmuchos = 60 if pequeno else 700
    for i in range(nmuchos):
        pon("muchos/archivo_%04d.dat" % i, datos(100 + (i * 37) % 3000, i))
    pon("grande.bin", datos(64 * 1024 if pequeno else 5 * 1024 * 1024, 99))
    return esper

def esperado(base):
    e = {}
    for d, sub, fs in os.walk(base):
        for s in sub:
            rel = os.path.relpath(os.path.join(d, s), base); e["/" + rel] = ("D", 0, 0)
        for f in fs:
            p = os.path.join(d, f); rel = os.path.relpath(p, base)
            with open(p, "rb") as h: b = h.read()
            e["/" + rel] = ("F", len(b), zlib.crc32(b) & 0xFFFFFFFF)
    return e

def lee_soma(exe, img):
    r = subprocess.run([exe, img], capture_output=True, text=True, errors="replace")
    vista = {}
    for l in r.stdout.splitlines():
        c = l.split("\t")
        if c[0] in ("D", "F"): vista[c[1]] = (c[0], int(c[2]), int(c[3], 16))
        elif c[0] in ("E", "M"): ck(False, "SOMA no pudo leer: " + l)
    if r.returncode or "ERROR: AddressSanitizer" in r.stderr or "runtime error" in r.stderr:
        ck(False, "test_ntfs_408 fallo: " + r.stderr[-800:])
    return vista, r.stdout

def compara(nombre, esp, vista):
    falta = [k for k in esp if k not in vista]
    sobra = [k for k in vista if k not in esp]
    distinto = [k for k in esp if k in vista and esp[k] != vista[k]]
    ck(not falta, "%s: faltan %d (%s)" % (nombre, len(falta), falta[:3]))
    ck(not sobra, "%s: sobran %d (%s)" % (nombre, len(sobra), sobra[:3]))
    ck(not distinto, "%s: distintos %d (%s: %s vs %s)" % (nombre, len(distinto), distinto[:1], [esp[k] for k in distinto[:1]], [vista[k] for k in distinto[:1]]))
    print("  %s: %d entradas, %d iguales" % (nombre, len(esp), len(esp) - len(falta) - len(distinto)))

_hay = []

def hay_herramientas():
    """root, mkntfs, ntfs-3g y FUSE, y ademas se puede montar de verdad (un contenedor puede tener /dev/fuse sin permiso)"""
    if _hay: return _hay[0]
    ok = bool(hasattr(os, "geteuid") and os.geteuid() == 0 and shutil.which("mkntfs") and shutil.which("ntfs-3g")
              and os.path.exists("/dev/fuse") and shutil.which("umount"))
    if ok:
        td = tempfile.mkdtemp(prefix="ntfs408p_")
        try:
            img = os.path.join(td, "p.img"); mnt = os.path.join(td, "m"); os.makedirs(mnt)
            with open(img, "wb") as f: f.truncate(8 << 20)
            ok = (subprocess.run(["mkntfs", "-q", "-F", "-f", img], capture_output=True).returncode == 0 and
                  subprocess.run(["ntfs-3g", img, mnt], capture_output=True).returncode == 0)
            if ok:
                ok = os.path.ismount(mnt)
                subprocess.run(["umount", mnt], capture_output=True)
        finally:
            shutil.rmtree(td, ignore_errors=True)
    _hay.append(ok)
    return ok

def hace_imagen(td, nombre, mb, cluster, pequeno):
    img = os.path.join(td, nombre); src = os.path.join(td, nombre + ".src"); mnt = os.path.join(td, nombre + ".mnt")
    os.makedirs(src); os.makedirs(mnt)
    arbol(src, pequeno)
    with open(img, "wb") as f: f.truncate(mb << 20)
    subprocess.run(["mkntfs", "-q", "-F", "-f", "-L", "SOMA_PRUEBA", "-c", str(cluster), img], check=True, capture_output=True)
    subprocess.run(["ntfs-3g", img, mnt, "-o", "compression"], check=True, capture_output=True)
    try:
        for d, sub, fs in os.walk(src):                                   # el arbol tal cual
            rel = os.path.relpath(d, src)
            os.makedirs(os.path.join(mnt, rel), exist_ok=True)
            for f in fs: shutil.copyfile(os.path.join(d, f), os.path.join(mnt, rel, f))
        # comprimido: la carpeta con el atributo 0x800 (los archivos nuevos dentro se comprimen con LZNT1)
        os.makedirs(os.path.join(mnt, "comprimido"))
        os.setxattr(os.path.join(mnt, "comprimido"), "system.ntfs_attrib_be", (0x800).to_bytes(4, "big"))
        texto = ("Linea de texto que se repite y comprime bien, numero %06d\n" * 1).encode()
        bc = b"".join(texto.replace(b"%06d", b"%06d" % i) for i in range(600 if pequeno else 20000))
        for dst in (os.path.join(mnt, "comprimido", "texto.txt"), os.path.join(src, "comprimido", "texto.txt")):
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, "wb") as f: f.write(bc)
        # fragmentados: dos archivos que crecen a la vez
        a, b = datos((16 if pequeno else 64) * 1024, 7), datos((16 if pequeno else 64) * 1024, 8)
        for base in (mnt, src):
            fa = open(os.path.join(base, "frag_a.bin"), "wb"); fb = open(os.path.join(base, "frag_b.bin"), "wb")
            for i in range(0, len(a), 4096 if cluster >= 4096 else 512):
                k = 4096 if cluster >= 4096 else 512
                fa.write(a[i:i + k]); fa.flush(); os.fsync(fa.fileno()); fb.write(b[i:i + k]); fb.flush(); os.fsync(fb.fileno())
            fa.close(); fb.close()
        # muy fragmentado: 900 archivos de un cluster, se borra uno de cada dos y un archivo grande llena los huecos (cientos de
        # tramos: no caben en el registro y aparece $ATTRIBUTE_LIST)
        nrel = 60 if pequeno else 900
        os.makedirs(os.path.join(mnt, "relleno"))
        for i in range(nrel):
            with open(os.path.join(mnt, "relleno", "r%04d" % i), "wb") as f: f.write(b"r" * cluster); f.flush(); os.fsync(f.fileno())
        for i in range(1, nrel, 2): shutil.copyfile(os.path.join(mnt, "relleno", "r%04d" % i), os.path.join(src, "relleno", "r%04d" % i)) if os.makedirs(os.path.join(src, "relleno"), exist_ok=True) is None else None
        open(os.path.join(mnt, "muy_fragmentado.bin"), "wb").close()               # el registro del MFT antes de llenar
        lleno = os.path.join(mnt, "lleno.tmp")                            # el resto del volumen, para que solo queden los huecos
        fd = os.open(lleno, os.O_WRONLY | os.O_CREAT, 0o644)
        for trozo in (1 << 20, cluster):
            try:
                while os.write(fd, b"\1" * trozo) == trozo: pass
            except OSError: pass
        os.ftruncate(fd, max(0, os.fstat(fd).st_size - 64 * 1024)); os.close(fd)           # un poco de aire para los metadatos
        for i in range(0, nrel, 2): os.unlink(os.path.join(mnt, "relleno", "r%04d" % i))
        trozos = datos(cluster * (nrel // 3), 11)
        fd = os.open(os.path.join(mnt, "muy_fragmentado.bin"), os.O_WRONLY)
        try:
            for i in range(0, len(trozos), cluster):
                if os.write(fd, trozos[i:i + cluster]) != cluster: break
                os.fsync(fd)
        except OSError: pass                                                       # lo que quepa: la referencia es lo escrito
        os.close(fd)
        os.unlink(lleno)
        escrito = os.path.getsize(os.path.join(mnt, "muy_fragmentado.bin"))
        with open(os.path.join(src, "muy_fragmentado.bin"), "wb") as f: f.write(trozos[:escrito])
        # disperso: 8 MiB con datos solo al final
        for base in (mnt, src):
            with open(os.path.join(base, "disperso.bin"), "wb") as f: f.seek((2 if pequeno else 8) << 20); f.write(b"fin del disperso\n")
        # enlace duro
        os.link(os.path.join(mnt, "residente.txt"), os.path.join(mnt, "Carpeta", "enlace.txt"))
        # muchos nombres para un mismo archivo: los $FILE_NAME no caben en un registro y aparece $ATTRIBUTE_LIST
        os.makedirs(os.path.join(mnt, "nombres")); os.makedirs(os.path.join(src, "nombres"))
        bn = datos(40 * 1024 if pequeno else 300 * 1024, 12)
        for base in (mnt, src):
            with open(os.path.join(base, "nombres", "original.bin"), "wb") as f: f.write(bn)
        for i in range(8):
            nom = ("enlace_%d_" % i) + "x" * 200 + ".bin"
            os.link(os.path.join(mnt, "nombres", "original.bin"), os.path.join(mnt, "nombres", nom))
            shutil.copyfile(os.path.join(src, "nombres", "original.bin"), os.path.join(src, "nombres", nom))
        shutil.copyfile(os.path.join(src, "residente.txt"), os.path.join(src, "Carpeta", "enlace.txt"))
    finally:
        subprocess.run(["umount", mnt], capture_output=True)
    return img, src

def fuzz(exe, img, veces, semilla):
    r = random.Random(semilla)
    base = open(img, "rb").read()
    lim = min(len(base), 16 << 20)
    fallos_mem = 0
    for i in range(veces):
        b = bytearray(base)
        for _ in range(r.randint(1, 40)):
            if r.random() < 0.5: p = r.randrange(0, lim)
            else: p = r.randrange(0, min(len(b), 1 << 20))
            b[p] = r.getrandbits(8)
        if r.random() < 0.2: b[r.randrange(0, 512)] ^= 0xFF
        t = img + ".fuzz"
        with open(t, "wb") as f: f.write(b)
        p = subprocess.run([exe, t, "--robusto"], capture_output=True, text=True, errors="replace", timeout=120)
        if p.returncode or "AddressSanitizer" in p.stderr or "runtime error" in p.stderr:
            fallos_mem += 1
            if fallos_mem <= 2: print(p.stderr[-1500:])
    ck(fallos_mem == 0, "fuzz: %d de %d imagenes estropeadas dieron un fallo de memoria" % (fallos_mem, veces))
    print("  fuzz: %d imagenes estropeadas, %d fallos de memoria" % (veces, fallos_mem))

def main():
    td = tempfile.mkdtemp(prefix="ntfs408_")
    try:
        exe = compila(td)
        r = subprocess.run([exe, "--piezas"], capture_output=True, text=True)
        print(r.stdout.strip()); ck(r.returncode == 0, "piezas: " + r.stdout + r.stderr[-500:])
        if "--fijo" in sys.argv:
            if not hay_herramientas(): sys.exit("--fijo: hace falta root, mkntfs, ntfs-3g y FUSE")
            PEQUENO[0] = True
            img, src = hace_imagen(td, "fijo.img", 8, 4096, True)
            PEQUENO[0] = False
            with open(img, "rb") as f: raw = bytearray(f.read())
            # $UpCase (128 KiB que genera mkntfs y casi no se comprime): SOMA no lo lee, se guarda a ceros
            ident = b"".join(i.to_bytes(2, "little") for i in range(0x61))
            u = raw.find(ident)
            if u >= 0 and u % 512 == 0: raw[u:u + 0x20000] = bytes(0x20000)
            raw = bytes(raw)
            with open(FIJO, "w") as f:
                z = base64.b64encode(gzip.compress(raw, 9, mtime=0)).decode()
                for i in range(0, len(z), 100): f.write(z[i:i + 100] + "\n")
            esp = esperado(src)
            with open(LISTA_FIJA, "w", encoding="utf-8") as f:
                for k in sorted(esp): f.write("%s\t%s\t%d\t%08x\n" % (esp[k][0], k, esp[k][1], esp[k][2]))
            print("imagen fija guardada: %d bytes en base64" % os.path.getsize(FIJO))
        if hay_herramientas():
            for nombre, mb, cl in (("c4096.img", 64, 4096), ("c512.img", 48, 512)):
                img, src = hace_imagen(td, nombre, mb, cl, False)
                vista, _ = lee_soma(exe, img)
                compara("NTFS de mkntfs, cluster %d" % cl, esperado(src), vista)
            fuzz(exe, os.path.join(td, "c4096.img"), 150, 1)
        else:
            print("  (sin root, mkntfs, ntfs-3g o FUSE: se usa la imagen guardada)")
        if os.path.exists(FIJO):
            img = os.path.join(td, "fijo.img")
            with open(FIJO) as f: raw = gzip.decompress(base64.b64decode("".join(f.read().split())))
            with open(img, "wb") as f: f.write(raw)
            esp = {}
            with open(LISTA_FIJA, encoding="utf-8") as f:
                for l in f:
                    c = l.rstrip("\n").split("\t"); esp[c[1]] = (c[0], int(c[2]), int(c[3], 16))
            vista, _ = lee_soma(exe, img)
            compara("imagen guardada", esp, vista)
            fuzz(exe, img, 300, 2)
    finally:
        shutil.rmtree(td, ignore_errors=True)
    print("ntfs_408: %s" % ("TODO BIEN" if not mal else "%d FALLOS" % len(mal)))
    return 1 if mal else 0

if __name__ == "__main__":
    sys.exit(main())
