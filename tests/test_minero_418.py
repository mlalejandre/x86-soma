#!/usr/bin/env python3
"""SOMA_418_MINERO: buscar archivos por su firma (src/core/minero_firmas.c) con ASan/UBSan.

  - Un disco de 48 MiB de basura al azar con archivos de verdad dentro, cada uno en un sector cualquiera: JPEG (con una miniatura
    dentro, que no debe cortar la foto), PNG, GIF, BMP, PDF (con una actualizacion: dos %%EOF), ZIP, DOCX, XLSX, ODT, MP4 y MOV.
    Todos hechos aqui mismo (sin PIL ni nada de fuera). Cada uno tiene que salir donde empieza, con su tamano exacto, BUENO y
    con el mismo contenido; y recuperarlos tiene que dejarlos iguales.
  - Una foto partida en dos trozos (no seguida): no tiene que salir como BUENA con otro contenido... salvo mala suerte con la
    basura (pasa tambien con PhotoRec); solo se mira que empiece donde debe.
  - Si este equipo tiene mkfs.vfat y mtools: un FAT32 con esos archivos y formateado otra vez encima: tienen que salir todos.
  - 30 discos de basura con firmas falsas: que no casque."""
import io, os, random, shutil, struct, subprocess, sys, tempfile, zipfile, zlib
sys.dont_write_bytecode = True

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
mal = []


def ck(c, m):
    if not c:
        mal.append(m); print("FALLA:", m)


def compila(td):
    exe = os.path.join(td, "t")
    fuentes = ["tests/test_minero_418.c", "src/core/minero_firmas.c", "src/core/minero_rec.c", "src/core/minero_core.c", "src/core/ntfs.c",
               "src/core/ext4.c", "src/core/fat.c", "src/core/exfat.c"]
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"):
            sys.exit("no compila test_minero_418.c")
        print("== test_minero_418: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe


def corre(exe, *a):
    r = subprocess.run([exe] + [str(x) for x in a], capture_output=True, timeout=600)
    err = r.stderr.decode("utf-8", "replace")
    if "AddressSanitizer" in err or "runtime error" in err:
        ck(False, "%s: %s" % (" ".join(map(str, a[:3])), err[-1500:]))
    return r.stdout.decode("utf-8", "replace")


# ---------------------------------------------------------------- archivos de cada tipo, hechos a mano
def seg(m, datos):
    return bytes([0xFF, m]) + struct.pack(">H", len(datos) + 2) + datos


def entropia(rnd, n):
    out = bytearray()
    while len(out) < n:
        b = rnd.randrange(256)
        out.append(b)
        if b == 0xFF:
            out.append(0)
        if rnd.random() < 0.002:
            out += bytes([0xFF, 0xD0 + rnd.randrange(8)])
    return bytes(out)


def jpeg(rnd, n, miniatura=True):
    app0 = seg(0xE0, b"JFIF\0\x01\x01\0\0\x01\0\x01\0\0")
    mini = jpeg(rnd, 2000, False) if miniatura else b""
    app1 = seg(0xE1, b"Exif\0\0" + b"MM\0*" + rnd.randbytes(40) + mini)       # una foto pequena dentro: su FFD9 no corta
    dqt = seg(0xDB, b"\0" + rnd.randbytes(64))
    sof = seg(0xC0, bytes([8, 0, 16, 0, 16, 3, 1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1]))
    dht = seg(0xC4, b"\0" + bytes([0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0]) + bytes(range(12)))
    sos = seg(0xDA, bytes([3, 1, 0, 2, 0x11, 3, 0x11, 0, 0x3F, 0]))
    return b"\xFF\xD8" + app0 + app1 + dqt + sof + dht + sos + entropia(rnd, n) + b"\xFF\xD9"


def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))


def png(rnd, w, h):
    filas = b"".join(b"\0" + rnd.randbytes(w * 3) for _ in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"tEXt", b"Comment\0El Minero")
            + chunk(b"IDAT", zlib.compress(filas)) + chunk(b"IEND", b""))


def subbloques(d):
    out = bytearray()
    for i in range(0, len(d), 255):
        p = d[i:i + 255]; out.append(len(p)); out += p
    return bytes(out) + b"\0"


def gif(rnd, n):
    cab = b"GIF89a" + struct.pack("<HH", 16, 16) + bytes([0x80, 0, 0]) + rnd.randbytes(6)
    com = b"\x21\xFE" + subbloques(rnd.randbytes(n // 2))
    img = b"\x2C" + struct.pack("<HHHH", 0, 0, 16, 16) + b"\0" + b"\x02" + subbloques(rnd.randbytes(n // 2))
    return cab + com + img + b"\x3B"


def bmp(rnd, w, h):
    pix = rnd.randbytes(((w * 3 + 3) // 4 * 4) * h)
    return b"BM" + struct.pack("<IHHI", 54 + len(pix), 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(pix), 2835, 2835, 0, 0) + pix


def pdf(rnd, n):
    cuerpo = b"%PDF-1.4\n%\xe2\xe3\xcf\xd3\n1 0 obj\n<< /Type /Catalog >>\nendobj\n" + bytes(rnd.choice(b"abcdefghij \n") for _ in range(n))
    return cuerpo + b"\ntrailer\n<<>>\n%%EOF\n" + b"2 0 obj\n<< /Mas 1 >>\nendobj\n" + rnd.randbytes(3000).hex().encode() + b"\n%%EOF\n"


def zipea(miembros, guardado_primero=None):
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        if guardado_primero:
            z.writestr(zipfile.ZipInfo(guardado_primero[0]), guardado_primero[1], compress_type=zipfile.ZIP_STORED)
        for n, d in miembros:
            z.writestr(n, d, compress_type=zipfile.ZIP_DEFLATED)
    return b.getvalue()


def caja(t, d):
    return struct.pack(">I", len(d) + 8) + t + d


def mp4(rnd, n, marca=b"isom"):
    return caja(b"ftyp", marca + b"\0\0\x02\0" + marca) + caja(b"moov", caja(b"mvhd", rnd.randbytes(100))) + caja(b"free", b"") + caja(b"mdat", rnd.randbytes(n))


def muestras(rnd):
    m = [
        ("jpg", jpeg(rnd, 300000)), ("jpg", jpeg(rnd, 5000)), ("png", png(rnd, 120, 80)), ("gif", gif(rnd, 20000)), ("bmp", bmp(rnd, 61, 40)),
        ("pdf", pdf(rnd, 40000)),
        ("zip", zipea([("hola.txt", rnd.randbytes(9000)), ("carpeta/otro.bin", rnd.randbytes(30000))])),
        ("docx", zipea([("[Content_Types].xml", b"<Types/>"), ("_rels/.rels", b"<R/>"), ("word/document.xml", rnd.randbytes(20000))])),
        ("xlsx", zipea([("[Content_Types].xml", b"<Types/>"), ("xl/workbook.xml", rnd.randbytes(15000))])),
        ("odt", zipea([("content.xml", rnd.randbytes(12000))], ("mimetype", b"application/vnd.oasis.opendocument.text"))),
        ("mp4", mp4(rnd, 200000)), ("mov", mp4(rnd, 90000, b"qt  ")),
    ]
    return m


def lee_lista(o):
    v = {}
    for l in o.splitlines():
        p = l.split("\t")
        if len(p) == 4:
            v[p[3]] = (p[0], int(p[1]), p[2])
    return v


def main():
    with tempfile.TemporaryDirectory() as td:
        exe = compila(td)
        rnd = random.Random(418)
        disco = bytearray(rnd.randbytes(48 << 20))
        m = muestras(rnd)
        puestos, sec = [], 2048
        for ext, d in m:
            sec += rnd.randrange(1, 4000)
            disco[sec * 512:sec * 512 + len(d)] = d
            puestos.append((ext, sec, d)); sec += (len(d) + 511) // 512
        # una foto partida: la mitad aqui y la otra lejos (con basura entre medias)
        roto = jpeg(rnd, 200000)
        sec += 777; disco[sec * 512:sec * 512 + 100000] = roto[:100000]; sec_roto = sec
        sec += 5000; disco[sec * 512:sec * 512 + len(roto) - 100000] = roto[100000:]
        img = os.path.join(td, "disco.img"); open(img, "wb").write(disco)
        v = lee_lista(corre(exe, img, "--firmas", ""))
        bien = 0
        for ext, s, d in puestos:
            r = "/%s/f%07d.%s" % (ext, s, ext)
            x = v.get(r)
            ok = x is not None and x[0] == "bueno" and x[1] == len(d) and x[2] == "%08x" % zlib.crc32(d)
            ck(ok, "%s en el sector %d: %s" % (ext, s, x)); bien += ok
        print("  %d archivos de %d tipos en 48 MiB de basura: %d encontrados enteros, BUENOS e iguales" % (len(puestos), len(set(e for e, _, _ in puestos)), bien))
        x = v.get("/jpg/f%07d.jpg" % sec_roto)
        ck(x is None or x[0] != "bueno" or x[2] != "%08x" % zlib.crc32(roto), "la foto partida no puede salir entera")
        print("  la foto partida: %s" % ("no sale" if x is None else "sale como %s (%d bytes de %d)" % (x[0], x[1], len(roto))))
        # solo un tipo
        v2 = lee_lista(corre(exe, img, "--firmas", "pdf,docx"))
        ck(all(k.startswith("/pdf/") or k.startswith("/docx/") or k.startswith("/zip/") or k.startswith("/xlsx/") or k.startswith("/odt/") for k in v2) and any(k.startswith("/pdf/") for k in v2), "filtro de tipos: %s" % sorted(v2)[:6])
        # recuperar
        dst = os.path.join(td, "rec"); os.makedirs(dst)
        o = corre(exe, img, "--recupera", dst)
        ck(o.startswith("R 0") and " errores 0 " in o, "recuperar: " + o)
        iguales = sum(1 for ext, s, d in puestos if os.path.exists(os.path.join(dst, "Firmas", ext, "f%07d.%s" % (s, ext))) and open(os.path.join(dst, "Firmas", ext, "f%07d.%s" % (s, ext)), "rb").read() == d)
        ck(iguales == len(puestos), "recuperados iguales: %d de %d" % (iguales, len(puestos)))
        print("  recuperados: %d iguales al original, cada tipo en su carpeta" % iguales)
        # un FAT32 formateado encima
        if shutil.which("mkfs.vfat") and shutil.which("mcopy"):
            f = os.path.join(td, "fat.img")
            with open(f, "wb") as h: h.truncate(40 << 20)
            subprocess.run(["mkfs.vfat", "-F", "32", f], check=True, capture_output=True)
            for i, (ext, s, d) in enumerate(puestos):
                p = os.path.join(td, "m%02d.%s" % (i, ext)); open(p, "wb").write(d)
                subprocess.run(["mcopy", "-i", f, p, "::/"], check=True, capture_output=True, env=dict(os.environ, MTOOLS_SKIP_CHECK="1"))
            subprocess.run(["mkfs.vfat", "-F", "32", f], check=True, capture_output=True)       # formatear otra vez: las entradas se van
            v3 = lee_lista(corre(exe, f, "--firmas", ""))
            crcs = {x[2] for x in v3.values() if x[0] == "bueno"}
            hallados = sum(1 for _, _, d in puestos if "%08x" % zlib.crc32(d) in crcs)
            ck(hallados == len(puestos), "FAT32 formateado: %d de %d" % (hallados, len(puestos)))
            print("  FAT32 formateado otra vez encima: %d de %d encontrados iguales" % (hallados, len(puestos)))
        # basura con firmas falsas
        for k in range(30):
            b = bytearray(rnd.randbytes(2 << 20))
            for _ in range(200):
                s = rnd.randrange(len(b) // 512) * 512
                b[s:s + 12] = rnd.choice([b"\xFF\xD8\xFF\xE0", b"\x89PNG\r\n\x1a\n", b"GIF89a", b"BM\0\0\0\0\0\0\0\0", b"%PDF-1.7", b"PK\x03\x04", b"\0\0\0\x18ftypisom"]) + rnd.randbytes(4)
                if rnd.random() < 0.3:
                    d = rnd.choice(m)[1]; c = rnd.randrange(1, len(d)); b[s:s + c] = d[:c]
            e = os.path.join(td, "basura.img"); open(e, "wb").write(b)
            corre(exe, e, "--robusto")
        print("  30 discos de basura con firmas falsas y archivos cortados: sin casque")
    if mal:
        print("minero_418: %d FALLOS" % len(mal)); return 1
    print("minero_418: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
