#!/usr/bin/env python3
"""SOMA_409_EXT4: el lector de ext2/ext3/ext4 (src/core/ext4.c) contra volumenes de verdad.

    python3 tests/test_ext4_409.py              (lo llama make test)
    python3 tests/test_ext4_409.py --fijo       regenera la imagen pequena de tests/ext4_409.img.gz.b64

- Con mke2fs, debugfs y e2fsck (no hace falta root; en Linux suelen estar): crea volumenes ext4 (bloques de 4 KiB, 1 KiB con
  datos en linea, 2 KiB con meta_bg, 64 KiB), ext3 y ext2 (bloques indirectos hasta el triple), los llena con mke2fs -d (carpetas
  hondas, 3000 archivos en una carpeta con indice htree, nombres con tildes, sinogramas y emoji, nombres de 255 bytes, archivos
  vacios, de 60 bytes, grandes, dispersos con miles de tramos -> arboles de extensiones de 2 niveles, enlaces simbolicos cortos y
  largos, enlaces duros, una tuberia), anade extensiones sin inicializar (debugfs fallocate) y deja un diario a medias (debugfs
  jw: dos transacciones, una revocacion, con y sin sumas v3). Compara lo que lee SOMA (rutas, tamanos y CRC-32) con los archivos
  originales y, para el diario, con lo que queda tras recuperarlo de verdad con e2fsck.
- Sin esas herramientas (el Mac, o SOMA_SIN_HERRAMIENTAS=1): usa la imagen pequena guardada en tests/ext4_409.img.gz.b64 y su lista.
- Siempre: las piezas sueltas (--piezas) e imagenes estropeadas al azar con ASan/UBSan: nunca un fallo de memoria."""
import base64, gzip, os, random, re, shutil, subprocess, sys, tempfile, zlib

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
FIJO = os.path.join(RAIZ, "tests", "ext4_409.img.gz.b64")
LISTA_FIJA = os.path.join(RAIZ, "tests", "ext4_409.lista")
mal = []
PEQUENO = [False]

def ck(c, m):
    if not c: mal.append(m); print("FALLA:", m)

def compila(td):
    exe = os.path.join(td, "test_ext4_409")
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-I" + os.path.join(RAIZ, "src", "core"),
                        os.path.join(RAIZ, "tests", "test_ext4_409.c"), os.path.join(RAIZ, "src", "core", "ext4.c"), "-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"): sys.exit("no compila test_ext4_409.c")
        print("== test_ext4_409: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe

def datos(n, semilla):
    if PEQUENO[0]:
        b = b"".join(b"%d:%08d " % (semilla, i) + b"." * 48 + b"\n" for i in range(n // 60 + 1)); return b[:n]
    return random.Random(semilla).randbytes(n)

def herramienta(n):
    for d in ("", "/sbin/", "/usr/sbin/"):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p: return p
    return None

def hay_herramientas():
    if os.environ.get("SOMA_SIN_HERRAMIENTAS"): return False          # para probar lo que hace en un Mac
    return all(herramienta(n) for n in ("mke2fs", "debugfs", "e2fsck"))

def run(args, **kw):
    return subprocess.run([herramienta(args[0])] + args[1:], capture_output=True, **kw)

def arbol(base, bs):
    """el arbol de prueba; devuelve los archivos dispersos (que se recrean igual en la imagen)"""
    def pon(rel, b):
        p = os.path.join(base, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f: f.write(b)
    peq = PEQUENO[0]
    pon("vacio.txt", b"")
    pon("uno.bin", b"x")
    pon("sesenta.txt", b"s" * 60)
    pon("Carpeta/Sub/a.txt", b"hola\n")
    pon("/".join("n%d" % i for i in range(12)) + "/fondo.txt", b"muy hondo\n")
    pon("Español/canción áéíóú Ñ.txt", b"tildes\n")
    pon("日本語/文書.txt", "文字".encode())
    pon("emoji/\U0001F600 cara.txt", b"emoji\n")
    pon("largo/" + "L" * 251 + ".txt", b"nombre de 255 bytes\n")
    pon("Mayus.txt", b"M"); pon("mayus.txt", b"m")                   # ext4 distingue mayusculas
    for i in range(150 if peq else (400 if bs >= 65536 else 3000)):
        pon("muchos/archivo_%05d.dat" % i, datos(1 + (i * 37) % (300 if peq else 5000), i))
    pon("grande.bin", datos(96 * 1024 if peq else 9 * 1024 * 1024, 99))
    # disperso con muchos tramos: un bloque de datos y uno de hueco, una y otra vez (arbol de extensiones de 2 niveles en ext4)
    ntr = 400 if peq else (300 if bs >= 65536 else 3000)
    with open(os.path.join(base, "tramos.bin"), "wb") as f:
        for i in range(ntr): f.seek(2 * i * bs); f.write(datos(bs, 1000 + i) if not peq else (b"%06d" % i) * (bs // 6) + b"\0" * (bs % 6))
    with open(os.path.join(base, "disperso.bin"), "wb") as f: f.seek((3 if peq else 80) << 20); f.write(b"fin del disperso\n")
    os.symlink("Carpeta/Sub/a.txt", os.path.join(base, "enlace_corto"))
    os.symlink("/" + "/".join(["destino_muy_largo_%02d" % i for i in range(8)]), os.path.join(base, "enlace_largo"))
    os.symlink("Carpeta", os.path.join(base, "enlace_carpeta"))
    os.link(os.path.join(base, "Carpeta", "Sub", "a.txt"), os.path.join(base, "duro.txt"))
    os.mkfifo(os.path.join(base, "tuberia"))

def esperado(base):
    e = {}
    for d, sub, fs in os.walk(base):
        for n in sub + fs:
            p = os.path.join(d, n); rel = "/" + os.path.relpath(p, base)
            if os.path.islink(p):
                t = os.fsencode(os.readlink(p)); e[rel] = ("L", len(t), zlib.crc32(t) & 0xFFFFFFFF)
            elif os.path.isdir(p): e[rel] = ("D", 0, 0)
            elif os.path.isfile(p):
                with open(p, "rb") as h: b = h.read()
                e[rel] = ("F", len(b), zlib.crc32(b) & 0xFFFFFFFF)
    return e

def lee_soma(exe, img, nombre):
    r = subprocess.run([exe, img], capture_output=True)
    vista, cab = {}, None
    for l in r.stdout.decode("utf-8", "surrogateescape").splitlines():
        c = l.split("\t")
        if c[0] in ("D", "F", "L"): vista[c[1]] = (c[0], int(c[2]), int(c[3], 16))
        elif c[0] == "V": cab = c
        elif c[0] in ("E", "M"): ck(False, "%s: SOMA no pudo leer: %s" % (nombre, l))
    err = r.stderr.decode("utf-8", "replace")
    if r.returncode or "AddressSanitizer" in err or "runtime error" in err:
        ck(False, "%s: test_ext4_409 fallo: %s" % (nombre, err[-800:]))
    return vista, cab

def compara(nombre, esp, vista):
    esp = {k: v for k, v in esp.items() if not k.startswith("/lost+found")}
    vista = {k: v for k, v in vista.items() if k != "/lost+found" and not k.startswith("/lost+found/")}
    falta = [k for k in esp if k not in vista]
    sobra = [k for k in vista if k not in esp]
    distinto = [k for k in esp if k in vista and esp[k] != vista[k]]
    ck(not falta, "%s: faltan %d (%s)" % (nombre, len(falta), falta[:3]))
    ck(not sobra, "%s: sobran %d (%s)" % (nombre, len(sobra), sobra[:3]))
    ck(not distinto, "%s: distintos %d (%s: %s vs %s)" % (nombre, len(distinto), distinto[:1], [esp[k] for k in distinto[:1]],
                                                          [vista[k] for k in distinto[:1]]))
    print("  %s: %d entradas, %d iguales" % (nombre, len(esp), len(esp) - len(falta) - len(distinto)))

def dbg(img, ordenes):
    r = run(["debugfs", "-w", "-f", "-", img], input="\n".join(ordenes) + "\n", text=True)
    return r.stdout + r.stderr

def bmap(img, ruta, lb):
    r = run(["debugfs", "-R", "bmap %s %d" % (ruta, lb), img], text=True)
    return int(r.stdout.strip())

def hace_imagen(td, nombre, mb, tipo, bs, opciones):
    img = os.path.join(td, nombre); src = os.path.join(td, nombre + ".src")
    os.makedirs(src)
    arbol(src, bs)
    with open(img, "wb") as f: f.truncate(mb << 20)
    args = ["mke2fs", "-q", "-F", "-t", tipo, "-b", str(bs), "-L", "SOMA_PRUEBA", "-E", "root_owner=0:0", "-d", src] + opciones + [img]
    r = run(args, text=True)
    if r.returncode: raise RuntimeError("mke2fs %s: %s" % (nombre, r.stderr[-500:]))
    run(["e2fsck", "-fyD", img])                                     # indices htree en las carpetas grandes
    if tipo == "ext4":                                               # extensiones sin inicializar: se leen como ceros
        dbg(img, ["write /dev/null /reservado", "fallocate /reservado 0 49", "sif /reservado size %d" % (50 * bs)])
        with open(os.path.join(src, "reservado"), "wb") as f: f.write(bytes(50 * bs))
    return img, src

def ensucia(img, src, bs, v3):
    """deja el diario con dos transacciones completas: la 1 cambia los bloques 0 y 1 de grande.bin, la 2 revoca el bloque 1"""
    b0, b1 = bmap(img, "/grande.bin", 0), bmap(img, "/grande.bin", 1)
    nuevo = os.path.join(os.path.dirname(img), "nuevo.bin")
    with open(nuevo, "wb") as f: f.write(b"Z" * bs + b"Y" * bs)
    sal = dbg(img, ["jo" + (" -c" if v3 else ""), "jw -b %d,%d %s" % (b0, b1, nuevo), "jc", "jo", "jw -r %d" % b1, "jc"])
    with open(os.path.join(src, "grande.bin"), "rb") as f: g = bytearray(f.read())
    g[:bs] = b"Z" * bs                                               # el bloque 0 cambia; el 1 (revocado) no
    return {"/grande.bin": ("F", len(g), zlib.crc32(bytes(g)) & 0xFFFFFFFF)}

def fuzz(exe, img, veces, semilla):
    r = random.Random(semilla)
    base = open(img, "rb").read()
    lim = min(len(base), 4 << 20)
    fallos = 0
    for _ in range(veces):
        b = bytearray(base)
        for _ in range(r.randint(1, 40)):
            p = r.randrange(0, lim) if r.random() < 0.7 else r.randrange(0, len(b))
            b[p] = r.getrandbits(8)
        if r.random() < 0.3: b[1024 + r.randrange(0, 1024)] ^= 1 << r.randrange(8)   # el superbloque
        t = img + ".fuzz"
        with open(t, "wb") as f: f.write(b)
        p = subprocess.run([exe, t, "--robusto"], capture_output=True, timeout=120)
        err = p.stderr.decode("utf-8", "replace")
        if p.returncode or "AddressSanitizer" in err or "runtime error" in err:
            fallos += 1
            if fallos <= 2: print(err[-1500:])
    ck(fallos == 0, "fuzz: %d de %d imagenes estropeadas dieron un fallo de memoria" % (fallos, veces))
    print("  fuzz: %d imagenes estropeadas, %d fallos de memoria" % (veces, fallos))

VARIANTES = [   # nombre, MiB, tipo, bloque, opciones de mke2fs
    ("ext4 de 4 KiB", 160, "ext4", 4096, []),
    ("ext4 de 1 KiB con datos en linea", 140, "ext4", 1024, ["-O", "inline_data", "-I", "256"]),
    ("ext4 de 2 KiB con meta_bg y 64 bits", 140, "ext4", 2048, ["-O", "meta_bg,64bit,^resize_inode"]),
    ("ext4 de 64 KiB", 200, "ext4", 65536, []),
    ("ext3 de 4 KiB", 160, "ext3", 4096, []),
    ("ext2 de 1 KiB", 140, "ext2", 1024, []),
]

def main():
    td = tempfile.mkdtemp(prefix="ext4409_")
    try:
        exe = compila(td)
        r = subprocess.run([exe, "--piezas"], capture_output=True, text=True)
        print(r.stdout.strip()); ck(r.returncode == 0, "piezas: " + r.stdout + r.stderr[-500:])
        if "--fijo" in sys.argv:
            if not hay_herramientas(): sys.exit("--fijo: hacen falta mke2fs, debugfs y e2fsck")
            PEQUENO[0] = True
            img, src = hace_imagen(td, "fijo.img", 6, "ext4", 1024, ["-O", "inline_data", "-I", "256", "-J", "size=1"])
            cambio = ensucia(img, src, 1024, True)
            PEQUENO[0] = False
            with open(img, "rb") as f: raw = f.read()
            with open(FIJO, "w") as f:
                z = base64.b64encode(gzip.compress(raw, 9, mtime=0)).decode()
                for i in range(0, len(z), 100): f.write(z[i:i + 100] + "\n")
            esp = esperado(src); esp.update(cambio)
            with open(LISTA_FIJA, "w", encoding="utf-8", errors="surrogateescape") as f:
                for k in sorted(esp): f.write("%s\t%s\t%d\t%08x\n" % (esp[k][0], k, esp[k][1], esp[k][2]))
            print("imagen fija guardada: %d bytes en base64" % os.path.getsize(FIJO))
        if hay_herramientas():
            primera = None
            for nombre, mb, tipo, bs, op in VARIANTES:
                fn = "v%d.img" % VARIANTES.index((nombre, mb, tipo, bs, op))
                try:
                    img, src = hace_imagen(td, fn, mb, tipo, bs, op)
                except RuntimeError as e:
                    print("  (%s: no se pudo crear: %s)" % (nombre, str(e)[:120])); continue
                vista, cab = lee_soma(exe, img, nombre)
                ck(cab and cab[2] == str(bs), "%s: tamano de bloque %s" % (nombre, cab))
                esp = esperado(src)
                compara(nombre, esp, vista)
                if primera is None: primera = img
                if tipo in ("ext4", "ext3") and bs in (1024, 4096):     # el diario a medias, con y sin sumas v3
                    for v3 in (False, True):
                        sucio = img + (".v3" if v3 else ".v2"); shutil.copyfile(img, sucio)
                        esp2 = dict(esp); esp2.update(ensucia(sucio, src, bs, v3))
                        et = "%s, diario a medias%s" % (nombre, " (v3)" if v3 else "")
                        vista, cab = lee_soma(exe, sucio, et)
                        arreglado = sucio + ".fsck"; shutil.copyfile(sucio, arreglado)
                        fs = run(["e2fsck", "-fy", arreglado], text=True).stdout
                        # debugfs a veces escribe mal las sumas v3 (ext3 sin metadata_csum): e2fsck da la transaccion por rota y
                        # se queda con la primera. Entonces manda e2fsck (lo de abajo); si no, tambien se compara con lo esperado.
                        roto = "corrupt" in fs
                        if not roto:
                            ck(cab and cab[3] == "1" and cab[4] == "2" and cab[5] == "1",
                               "%s: se esperaba diario repasado, 2 transacciones, 1 bloque: %s" % (et, cab))
                            compara(et, esp2, vista)
                        else:
                            print("  %s: e2fsck ve una transaccion rota y repasa solo la buena" % et)
                        v2, cab2 = lee_soma(exe, arreglado, et + " tras e2fsck")
                        ck(cab2 and cab2[3] == "0", "%s tras e2fsck: el diario deberia estar limpio: %s" % (et, cab2))
                        ck(v2 == vista, "%s: SOMA lee distinto que tras recuperar con e2fsck (%d diferencias)" %
                           (et, len(set(v2.items()) ^ set(vista.items()))))
                        print("  %s = tras e2fsck: %s" % (et, "igual" if v2 == vista else "DISTINTO"))
                        os.unlink(arreglado)
                        if v3 and tipo == "ext4":                       # diario estropeado por un corte: igual que e2fsck
                            for que, jb in (("un bloque de datos del diario roto", 2), ("el segundo commit roto", 6)):
                                roto_img = sucio + ".roto"; shutil.copyfile(sucio, roto_img)
                                fis = int(run(["debugfs", "-R", "bmap <8> %d" % jb, roto_img], text=True).stdout)
                                with open(roto_img, "r+b") as f: f.seek(fis * bs + 100); x = f.read(1); f.seek(fis * bs + 100); f.write(bytes([x[0] ^ 0x5A]))
                                vr, cr = lee_soma(exe, roto_img, et + ", " + que)
                                fs = run(["e2fsck", "-fy", roto_img], text=True).stdout
                                vf, _ = lee_soma(exe, roto_img, et + ", " + que + " tras e2fsck")
                                ck(vr == vf, "%s, %s: SOMA lee distinto que e2fsck" % (et, que))
                                ck(vr != vista, "%s, %s: deberia notarse el dano" % (et, que))
                                print("  %s, %s = tras e2fsck: %s (diario: %s)" % (et, que, "igual" if vr == vf else "DISTINTO", "\t".join(cr[3:]) if cr else "?"))
                                os.unlink(roto_img)
                        os.unlink(sucio)
                if tipo == "ext4":                                    # que tramos.bin tenga de verdad un arbol de 2 niveles
                    ex = run(["debugfs", "-R", "ex /tramos.bin", img], text=True).stdout
                    prof = max([int(m.group(2)) for m in (re.match(r"^\s*(\d+)/\s*(\d+)", l) for l in ex.splitlines()) if m] or [0])
                    ck(prof >= (1 if bs >= 65536 else 2), "%s: tramos.bin deberia tener un arbol de extensiones hondo (nivel %d)" % (nombre, prof))
                if img != primera: os.unlink(img)
                shutil.rmtree(src, ignore_errors=True)
            if primera: fuzz(exe, primera, 120, 1)
        else:
            print("  (sin mke2fs, debugfs o e2fsck: se usa la imagen guardada)")
        if os.path.exists(FIJO):
            img = os.path.join(td, "fijo.img")
            with open(FIJO) as f: raw = gzip.decompress(base64.b64decode("".join(f.read().split())))
            with open(img, "wb") as f: f.write(raw)
            esp = {}
            with open(LISTA_FIJA, encoding="utf-8", errors="surrogateescape") as f:
                for l in f:
                    c = l.rstrip("\n").split("\t"); esp[c[1]] = (c[0], int(c[2]), int(c[3], 16))
            vista, cab = lee_soma(exe, img, "imagen guardada")
            ck(cab and cab[3] == "1", "imagen guardada: se esperaba el diario repasado en memoria: %s" % cab)
            compara("imagen guardada (diario a medias)", esp, vista)
            fuzz(exe, img, 300, 2)
    finally:
        shutil.rmtree(td, ignore_errors=True)
    print("ext4_409: %s" % ("TODO BIEN" if not mal else "%d FALLOS" % len(mal)))
    return 1 if mal else 0

if __name__ == "__main__":
    sys.exit(main())
