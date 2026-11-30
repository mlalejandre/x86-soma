#!/usr/bin/env python3
"""SOMA_424_MINERO: mas tipos al buscar por firmas (src/core/minero_firmas.c), con ASan/UBSan.

  - En un disco de 48 MiB de basura al azar, archivos de verdad de cada tipo nuevo, cada uno en un sector cualquiera: WAV, AVI,
    WebP (con un trozo de tamano impar), TIFF (II y MM, con tiras e IFD de Exif), CR2, NEF, DNG, DOC y XLS (OLE2; uno con el nombre en el segundo sector del directorio), SQLite (de
    sqlite3), 7z, MP3 (ID3v2, tramas con y sin relleno e ID3v1), Ogg Vorbis y Opus, WebM y MKV, y PSD (RLE). Todos hechos aqui
    mismo. Cada uno tiene que salir donde empieza, con su nombre, su tamano exacto, BUENO y con el mismo contenido.
  - Un MKV con el segmento de tamano desconocido: sale con su tamano, pero DUDOSO.
  - Los nombres de los tipos y los grupos (fotos, documentos, videos, musica) eligen bien.
  - 30 discos de basura con firmas falsas de los tipos nuevos y archivos cortados: que no casque.
Usa el mismo programa que tests/test_minero_418.py."""
import io, os, random, sqlite3, struct, sys, tempfile, wave, zlib
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tests"))
import test_minero_418 as B  # noqa: E402


def ck(c, m):
    B.ck(c, m)


# ---------------------------------------------------------------- RIFF
def trozo(t, d):
    return t + struct.pack("<I", len(d)) + d + (b"\0" if len(d) & 1 else b"")


def riff(forma, d):
    return b"RIFF" + struct.pack("<I", len(d) + 4) + forma + d


def wav(rnd, n):
    b = io.BytesIO()
    with wave.open(b, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(rnd.randbytes(n * 4))
    return b.getvalue()


def avi(rnd):
    hdrl = trozo(b"LIST", b"hdrl" + trozo(b"avih", rnd.randbytes(56)) + trozo(b"LIST", b"strl" + trozo(b"strh", rnd.randbytes(56)) + trozo(b"strf", rnd.randbytes(40))))
    movi = trozo(b"LIST", b"movi" + b"".join(trozo(b"00dc", rnd.randbytes(rnd.randrange(500, 9000))) for _ in range(40)))
    return riff(b"AVI ", hdrl + movi + trozo(b"idx1", rnd.randbytes(16 * 40)))


def webp(rnd):
    return riff(b"WEBP", trozo(b"VP8L", rnd.randbytes(30001)) + trozo(b"EXIF", rnd.randbytes(99)))


# ---------------------------------------------------------------- TIFF y RAW
def tiff(rnd, be=False, cr2=False, marca=None, dng=False):
    e = ">" if be else "<"
    tiras = [rnd.randbytes(rnd.randrange(3000, 9000)) for _ in range(3)]
    cab_len = 16 if cr2 else 8
    datos = bytearray(cab_len)
    def pon(b):
        o = len(datos); datos.extend(b)
        if len(datos) & 1: datos.append(0)
        return o
    marca_off = pon(marca + b"\0") if marca else 0
    exif_ifd_pos = None
    ofs = [pon(t) for t in tiras]
    so = pon(struct.pack(e + "3I", *ofs)); sc = pon(struct.pack(e + "3I", *[len(t) for t in tiras]))
    nota = pon(rnd.randbytes(300))
    # IFD de Exif: un comentario largo
    exif = len(datos)
    datos.extend(struct.pack(e + "H", 1) + struct.pack(e + "HHII", 37510, 7, 300, nota) + struct.pack(e + "I", 0))
    entradas = [(256, 3, 1, 64), (257, 3, 1, 48), (258, 3, 1, 8), (259, 3, 1, 1), (262, 3, 1, 1), (273, 4, 3, so), (277, 3, 1, 1),
                (278, 3, 1, 16), (279, 4, 3, sc), (34665, 4, 1, exif)]
    if marca: entradas.append((271, 2, len(marca) + 1, marca_off))
    if dng: entradas.append((50706, 1, 4, 0x00000401 if not be else 0x01040000))
    entradas.sort()
    ifd = len(datos)
    datos.extend(struct.pack(e + "H", len(entradas)))
    for tag, tipo, n, v in entradas:
        if tipo == 3 and n == 1:
            datos.extend(struct.pack(e + "HHI", tag, tipo, n) + struct.pack(e + "HH", v, 0))
        else:
            datos.extend(struct.pack(e + "HHII", tag, tipo, n, v))
    datos.extend(struct.pack(e + "I", 0))
    datos[0:8] = (b"MM" if be else b"II") + struct.pack(e + "HI", 42, ifd)
    if cr2: datos[8:16] = b"CR\x02\0" + struct.pack(e + "I", 0)
    return bytes(datos)


# ---------------------------------------------------------------- OLE2
def ole(rnd, nombre, n, otros=0):
    """otros: entradas de relleno antes del flujo (con 4 o mas, su nombre cae en el segundo sector del directorio)"""
    ss = 512
    flujo = rnd.randbytes(n)
    nsec = (n + ss - 1) // ss
    nd = 2 if otros >= 3 else 1
    fat = [0xFFFFFFFD] + ([2, 0xFFFFFFFE] if nd == 2 else [0xFFFFFFFE]) + [nd + 2 + i for i in range(nsec - 1)] + [0xFFFFFFFE]
    fat += [0xFFFFFFFF] * (ss // 4 - len(fat))
    def entrada(nom, tipo, hijo, ini, tam):
        u = nom.encode("utf-16-le") + b"\0\0"
        return (u.ljust(64, b"\0") + struct.pack("<HBB", len(u), tipo, 1) + struct.pack("<III", 0xFFFFFFFF, 0xFFFFFFFF, hijo)
                + bytes(16) + struct.pack("<I", 0) + bytes(16) + struct.pack("<IIi", ini, tam, 0))
    ents = [entrada("Root Entry", 5, 1, 0xFFFFFFFE, 0)] + [entrada("\x05Relleno%d" % i, 2, 0xFFFFFFFF, 0xFFFFFFFE, 0) for i in range(otros)]
    ents.append(entrada(nombre, 2, 0xFFFFFFFF, nd + 1, n))
    dirs = b"".join(ents).ljust(nd * ss, b"\0")
    cab = bytearray(512)
    cab[0:8] = b"\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"
    struct.pack_into("<HHHHH", cab, 0x18, 0x3E, 3, 0xFFFE, 9, 6)
    struct.pack_into("<IIIIIIII", cab, 0x2C, 1, 1, 0, 4096, 0xFFFFFFFE, 0, 0xFFFFFFFE, 0)
    struct.pack_into("<I", cab, 0x4C, 0)
    for i in range(1, 109): struct.pack_into("<I", cab, 0x4C + i * 4, 0xFFFFFFFF)
    return bytes(cab) + struct.pack("<%dI" % (ss // 4), *fat) + dirs + flujo.ljust(nsec * ss, b"\0")


# ---------------------------------------------------------------- SQLite, 7z
def sqlite_db(td, rnd):
    p = os.path.join(td, "x.sqlite")
    c = sqlite3.connect(p)
    c.execute("create table t (a integer, b blob)")
    c.executemany("insert into t values (?, ?)", [(i, rnd.randbytes(rnd.randrange(10, 900))) for i in range(600)])
    c.commit(); c.close()
    return open(p, "rb").read()


def siete(rnd):
    datos = rnd.randbytes(50000); sig = b"\x01\x04\x06" + rnd.randbytes(77)
    cola = struct.pack("<QQI", len(datos), len(sig), zlib.crc32(sig))
    return b"7z\xBC\xAF\x27\x1C\0\x04" + struct.pack("<I", zlib.crc32(cola)) + cola + datos + sig


# ---------------------------------------------------------------- MP3, Ogg
def mp3(rnd):
    marcos = b"TIT2" + struct.pack(">I", 12) + b"\0\0" + b"\0El Minero!!" + bytes(300)
    n = len(marcos)
    tam = bytes([(n >> 21) & 127, (n >> 14) & 127, (n >> 7) & 127, n & 127])
    out = b"ID3\x03\0\0" + tam + marcos
    for i in range(300):
        pad = i % 3 == 0
        long_ = 144000 * 128 // 44100 + pad
        out += bytes([0xFF, 0xFB, 0x90 | (2 if pad else 0), 0x64]) + rnd.randbytes(long_ - 4)
    return out + b"TAG" + rnd.randbytes(125)


def crc_ogg(d):
    c = 0
    for b in d:
        c ^= b << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if c & 0x80000000 else (c << 1) & 0xFFFFFFFF
    return c


def pagina(tipo, serie, n, datos):
    segs = []
    r = len(datos)
    while r >= 255: segs.append(255); r -= 255
    segs.append(r)
    p = bytearray(b"OggS\0" + bytes([tipo]) + struct.pack("<qII", n * 1000, serie, n) + b"\0\0\0\0" + bytes([len(segs)]) + bytes(segs) + datos)
    struct.pack_into("<I", p, 22, crc_ogg(p))
    return bytes(p)


def ogg(rnd, opus=False):
    primero = (b"OpusHead\x01\x02" + rnd.randbytes(9)) if opus else (b"\x01vorbis" + rnd.randbytes(23))
    out = pagina(2, 77, 0, primero)
    for i in range(1, 30): out += pagina(0, 77, i, rnd.randbytes(rnd.randrange(100, 4000)))
    return out + pagina(4, 77, 30, rnd.randbytes(500))


# ---------------------------------------------------------------- Matroska, PSD
def vtam(n, ancho=8):
    return bytes([1 << (8 - ancho)]) + n.to_bytes(ancho - 1, "big") if ancho > 1 else bytes([0x80 | n])


def ebml(id_, d, ancho=8):
    return id_ + vtam(len(d), ancho) + d


def mkv(rnd, doc=b"webm", desconocido=False):
    cab = ebml(b"\x1A\x45\xDF\xA3", ebml(b"\x42\x86", b"\x01", 1) + ebml(b"\x42\x82", doc, 1) + ebml(b"\x42\x87", b"\x04", 1), 1)
    hijos = ebml(b"\x15\x49\xA9\x66", rnd.randbytes(60), 2) + b"".join(ebml(b"\x1F\x43\xB6\x75", rnd.randbytes(rnd.randrange(2000, 30000)), 4) for _ in range(12))
    hijos += ebml(b"\x1C\x53\xBB\x6B", rnd.randbytes(200), 2)
    seg = b"\x18\x53\x80\x67" + (b"\x01\xFF\xFF\xFF\xFF\xFF\xFF\xFF" if desconocido else vtam(len(hijos))) + hijos
    return cab + seg


def psd(rnd):
    ch, h, w = 3, 40, 50
    cab = b"8BPS" + struct.pack(">H", 1) + bytes(6) + struct.pack(">HIIHH", ch, h, w, 8, 3)
    recursos = rnd.randbytes(222)
    filas = [rnd.randbytes(rnd.randrange(20, 70)) for _ in range(ch * h)]
    return cab + struct.pack(">I", 0) + struct.pack(">I", len(recursos)) + recursos + struct.pack(">I", 0) + struct.pack(">H", 1) + b"".join(struct.pack(">H", len(f)) for f in filas) + b"".join(filas)


def muestras(rnd, td):
    return [
        ("wav", wav(rnd, 20000)), ("avi", avi(rnd)), ("webp", webp(rnd)),
        ("tif", tiff(rnd)), ("tif", tiff(rnd, be=True)), ("cr2", tiff(rnd, cr2=True, marca=b"Canon")), ("nef", tiff(rnd, marca=b"NIKON CORPORATION")),
        ("dng", tiff(rnd, marca=b"Leica", dng=True)),
        ("doc", ole(rnd, "WordDocument", 9000)), ("xls", ole(rnd, "Workbook", 15000)), ("doc", ole(rnd, "WordDocument", 7000, otros=5)),
        ("sqlite", sqlite_db(td, rnd)), ("7z", siete(rnd)), ("mp3", mp3(rnd)), ("ogg", ogg(rnd)), ("opus", ogg(rnd, True)),
        ("webm", mkv(rnd)), ("mkv", mkv(rnd, b"matroska")), ("psd", psd(rnd)),
    ]


def main():
    with tempfile.TemporaryDirectory() as td:
        exe = B.compila(td)
        rnd = random.Random(424)
        disco = bytearray(rnd.randbytes(48 << 20))
        m = muestras(rnd, td)
        puestos, sec = [], 2048
        for ext, d in m:
            sec += rnd.randrange(1, 4000)
            disco[sec * 512:sec * 512 + len(d)] = d
            puestos.append((ext, sec, d)); sec += (len(d) + 511) // 512
        desc = mkv(rnd, b"matroska", True)
        sec += 999; disco[sec * 512:sec * 512 + len(desc)] = desc; sec_desc = sec
        img = os.path.join(td, "disco.img"); open(img, "wb").write(disco)
        v = B.lee_lista(B.corre(exe, img, "--firmas", ""))
        bien = 0
        for ext, s, d in puestos:
            r = "/%s/f%07d.%s" % (ext, s, ext)
            x = v.get(r)
            ok = x is not None and x[0] == "bueno" and x[1] == len(d) and x[2] == "%08x" % zlib.crc32(d)
            if not ok:
                otros = [k for k in v if ("f%07d." % s) in k]
                ck(False, "%s en el sector %d: %s (con ese sector: %s)" % (ext, s, x, [(k, v[k]) for k in otros]))
            bien += ok
        print("  %d archivos de %d tipos nuevos en 48 MiB de basura: %d encontrados enteros, con su nombre, BUENOS e iguales" % (len(puestos), len(set(e for e, _, _ in puestos)), bien))
        x = v.get("/mkv/f%07d.mkv" % sec_desc)
        ck(x is not None and x[0] == "dudoso" and x[1] == len(desc) and x[2] == "%08x" % zlib.crc32(desc), "MKV de tamano desconocido: %s" % (x,))
        print("  MKV con el segmento de tamano desconocido: %s" % ("sale entero, como DUDOSO" if x and x[0] == "dudoso" else x))
        # grupos y nombres
        for filtro, deben, no in (("musica", {"mp3", "ogg", "opus", "wav"}, {"jpg", "pdf", "doc"}), ("raw", {"tif", "cr2", "nef", "dng"}, {"mp3"}),
                                  ("doc,sqlite", {"doc", "xls", "sqlite"}, {"wav"}), ("videos", {"avi", "webm", "mkv"}, {"tif"}), ("fotos", {"tif", "cr2", "psd", "webp"}, {"7z"})):
            vv = B.lee_lista(B.corre(exe, img, "--firmas", filtro))
            exts = {k.split("/")[1] for k in vv}
            ck(deben <= exts and not (no & exts), "filtro %s: %s" % (filtro, sorted(exts)))
        print("  los grupos (musica, raw, videos, fotos...) y los nombres eligen bien")
        # basura con firmas falsas
        falsas = [b"RIFF\0\0\x10\0WAVE", b"RIFF\0\0\x10\0AVI ", b"II*\0\x08\0\0\0", b"MM\0*\0\0\0\x08", b"\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1", b"SQLite format 3\0",
                  b"7z\xBC\xAF\x27\x1C\0\x04", b"ID3\x03\0\0\0\0\0\x10", b"OggS\0\x02", b"\x1A\x45\xDF\xA3\x9F", b"8BPS\0\x01"]
        for k in range(30):
            b = bytearray(rnd.randbytes(2 << 20))
            for _ in range(200):
                s = rnd.randrange(len(b) // 512) * 512
                b[s:s + 16] = (rnd.choice(falsas) + rnd.randbytes(16))[:16]
                if rnd.random() < 0.3:
                    d = rnd.choice(m)[1]; c = rnd.randrange(1, len(d)); b[s:s + c] = d[:c]
            e = os.path.join(td, "basura.img"); open(e, "wb").write(b)
            B.corre(exe, e, "--robusto")
        print("  30 discos de basura con firmas falsas y archivos cortados: sin casque")
    if B.mal:
        print("minero_424: %d FALLOS" % len(B.mal)); return 1
    print("minero_424: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
