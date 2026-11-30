#!/usr/bin/env python3
"""SOMA_428_NTFSW: revisa un volumen NTFS sin herramientas de fuera (como un chkdsk pequeno, de solo lectura).

    python3 tests/ntfs_revisa.py IMAGEN [carpeta ...]     (por defecto, todas las carpetas)

Lo que mira (lo que tocan src/core/ntfsw.c y El Minero al escribir):
  - el volumen no queda sucio; $MFTMirr igual que el principio de $MFT;
  - el mapa de $MFT y los registros en uso coinciden; cada registro tiene sus correcciones (USA) bien;
  - el indice $I30 de cada carpeta: arbol B+ en orden ($UpCase), todas las hojas a la misma altura, cada bloque marcado en su
    $BITMAP y ningun bloque marcado sin usar, cabeceras INDX bien; cada entrada apunta a un registro en uso, con la secuencia
    buena, y ese registro tiene un $FILE_NAME con el mismo nombre y esta carpeta como padre;
  - los tramos de los $DATA no residentes no se pisan entre si y estan marcados en $Bitmap (ntfsresize -i -n mira el resto).
revisa(img) devuelve la lista de quejas (vacia si todo esta bien)."""
import struct, sys


CUENTA = {"carpetas": 0, "entradas": 0, "bloques": 0}


def u16(b, o): return struct.unpack_from("<H", b, o)[0]
def u32(b, o): return struct.unpack_from("<I", b, o)[0]
def u64(b, o): return struct.unpack_from("<Q", b, o)[0]


class Vol:
    def __init__(self, img):
        self.f = open(img, "rb")
        bs = self.lee(0, 512)
        if bs[3:11] != b"NTFS    ": raise ValueError("no es NTFS")
        self.sec = u16(bs, 0x0B); self.cl = self.sec * bs[0x0D]
        self.ncl = u64(bs, 0x28) * self.sec // self.cl
        def tam(v): v = v - 256 if v > 127 else v; return self.cl * v if v > 0 else 1 << -v
        self.rs = tam(bs[0x40]); self.isz = tam(bs[0x44])
        self.mft_lcn = u64(bs, 0x30); self.mirr_lcn = u64(bs, 0x38)
        r0 = self.arregla(self.lee(self.mft_lcn * self.cl, self.rs), b"FILE")
        d = self.atrib(r0, 0x80)
        self.mft_runs = self.tramos(d)
        self.mft = self.lee_runs(self.mft_runs, u64(d, 0x30))
        self.nrec = len(self.mft) // self.rs
        up = self.datos(10)
        self.up = list(struct.unpack("<%dH" % (len(up) // 2), up))

    def lee(self, off, n):
        self.f.seek(off); b = self.f.read(n)
        return b + bytes(n - len(b))

    def arregla(self, b, magic):
        b = bytearray(b)
        if bytes(b[:4]) != magic: return None
        uo, uc = u16(b, 4), u16(b, 6)
        if uc < 1 or uo + 2 * uc > len(b) or (uc - 1) * 512 != len(b): return None
        usn = b[uo:uo + 2]
        for i in range(1, uc):
            if b[i * 512 - 2:i * 512] != usn: return None
            b[i * 512 - 2:i * 512] = b[uo + 2 * i:uo + 2 * i + 2]
        return b

    def tramos(self, a):
        o = u16(a, 0x20); vcn = u64(a, 0x10); lcn = 0; r = []
        while o < len(a) and a[o]:
            h = a[o]; nl, ol = h & 15, h >> 4
            ln = int.from_bytes(a[o + 1:o + 1 + nl], "little")
            if ol:
                lcn += int.from_bytes(a[o + 1 + nl:o + 1 + nl + ol], "little", signed=True); r.append((vcn, lcn, ln))
            else: r.append((vcn, None, ln))
            vcn += ln; o += 1 + nl + ol
        return r

    def lee_runs(self, runs, n):
        out = bytearray()
        for vcn, lcn, ln in runs:
            out += bytes(ln * self.cl) if lcn is None else self.lee(lcn * self.cl, ln * self.cl)
        return bytes(out[:n])

    def rec(self, k):
        if k >= self.nrec: return None
        return self.arregla(self.mft[k * self.rs:(k + 1) * self.rs], b"FILE")

    def atribs(self, r):
        o = u16(r, 0x14)
        while o + 8 <= len(r):
            t = u32(r, o)
            if t == 0xFFFFFFFF: return
            ln = u32(r, o + 4)
            if ln < 0x18 or o + ln > len(r): return
            nm = r[o + u16(r, o + 10):o + u16(r, o + 10) + 2 * r[o + 9]].decode("utf-16le", "replace")
            yield t, nm, bytes(r[o:o + ln])
            o += ln

    def atrib(self, r, tipo, nombre=""):
        for t, nm, a in self.atribs(r):
            if t == tipo and nm == nombre: return a
        return None

    def valor(self, a):
        if a[8]: return self.lee_runs(self.tramos(a), u64(a, 0x30))
        return a[u16(a, 0x14):u16(a, 0x14) + u32(a, 0x10)]

    def datos(self, k):
        return self.valor(self.atrib(self.rec(k), 0x80))

    def clave(self, nom):
        return [self.up[ord(c)] if ord(c) < len(self.up) else ord(c) for c in nom]


def nombre_fn(fn):
    return fn[0x42:0x42 + 2 * fn[0x40]].decode("utf-16le", "surrogatepass")


def revisa(img, carpetas=None):
    q = []
    v = Vol(img)
    vi = v.valor(v.atrib(v.rec(3), 0x70))
    if u16(vi, 10) & 1: q.append("el volumen queda sucio")
    mirr = v.datos(1)
    if mirr[:len(mirr)] != v.mft[:len(mirr)]: q.append("$MFTMirr distinto de $MFT")
    bm = v.valor(v.atrib(v.rec(0), 0xB0))
    en_uso = set()
    for k in range(v.nrec):
        raw = v.mft[k * v.rs:(k + 1) * v.rs]
        r = v.rec(k)
        bit = k // 8 < len(bm) and bm[k // 8] >> (k % 8) & 1
        usado = r is not None and u16(r, 0x16) & 1
        if raw[:4] == b"FILE" and r is None: q.append("registro %d: correcciones (USA) malas" % k)
        if k >= 16 and bool(bit) != bool(usado) and not (bit and r is None and k < 24):
            q.append("registro %d: en uso %d, en el mapa de $MFT %d" % (k, bool(usado), bool(bit)))
        if usado: en_uso.add(k)
    # los datos no residentes: no se pisan y estan en $Bitmap
    cbm = v.datos(6); dueno = {}
    for k in sorted(en_uso):
        r = v.rec(k)
        if u64(r, 0x20): continue
        for t, nm, a in v.atribs(r):
            if not a[8]: continue
            for vcn, lcn, ln in v.tramos(a):
                if lcn is None: continue
                if lcn + ln > v.ncl: q.append("registro %d: tramo fuera del volumen" % k); continue
                for c in range(lcn, lcn + ln):
                    if c in dueno and dueno[c] != k: q.append("cluster %d: de %d y de %d" % (c, dueno[c], k)); break
                    dueno[c] = k
                    if not cbm[c // 8] >> (c % 8) & 1: q.append("cluster %d (registro %d) libre en $Bitmap" % (c, k)); break
    # las carpetas
    todas = [k for k in sorted(en_uso) if u16(v.rec(k), 0x16) & 2 and not u64(v.rec(k), 0x20)]
    for k in (carpetas if carpetas is not None else todas):
        q += revisa_carpeta(v, k)
    return q


def revisa_carpeta(v, dk):
    q = []
    r = v.rec(dk)
    seq_d = u16(r, 0x10)
    ra = v.atrib(r, 0x90, "$I30")
    if ra is None: return ["carpeta %d: sin $INDEX_ROOT" % dk]
    ia = v.atrib(r, 0xA0, "$I30"); bma = v.atrib(r, 0xB0, "$I30")
    ia_runs = v.tramos(ia) if ia is not None else []
    ia_tam = u64(ia, 0x28) if ia is not None else 0
    bmi = v.valor(bma) if bma is not None else b""
    val = ra[u16(ra, 0x14):]
    isz = u32(val, 8); ivcn = v.cl if isz >= v.cl else 512
    ia_datos = v.lee_runs(ia_runs, ia_tam) if ia_runs else b""
    nombres = []; hojas = set(); vistos = set()

    def nodo(h, lim, prof, donde):
        eo, fin = u32(h, 0), u32(h, 4)
        if fin > lim or eo >= fin: q.append("carpeta %d %s: cabecera mala" % (dk, donde)); return
        o = eo; hijos = None
        while True:
            if o + 0x10 > fin: q.append("carpeta %d %s: sin entrada final" % (dk, donde)); return
            ln, kl, fl = u16(h, o + 8), u16(h, o + 10), u16(h, o + 12)
            if ln < 0x10 or o + ln > fin: q.append("carpeta %d %s: entrada mala" % (dk, donde)); return
            hijo = bool(fl & 1)
            if hijos is None: hijos = hijo
            elif hijos != hijo: q.append("carpeta %d %s: entradas con y sin hijo" % (dk, donde))
            if hijo: baja(u64(h, o + ln - 8), prof + 1)
            if fl & 2: break
            fn = h[o + 0x10:o + 0x10 + kl]; nm = nombre_fn(fn)
            nombres.append(nm)
            mref = u64(h, o); k, s = mref & 0xFFFFFFFFFFFF, mref >> 48
            rr = v.rec(k)
            if rr is None or not u16(rr, 0x16) & 1: q.append("carpeta %d: %r apunta a %d, que no esta en uso" % (dk, nm, k))
            elif u16(rr, 0x10) != s: q.append("carpeta %d: %r con secuencia %d y el registro tiene %d" % (dk, nm, s, u16(rr, 0x10)))
            else:
                ok = any(t == 0x30 and nombre_fn(v.valor(a)) == nm and u64(v.valor(a), 0) == dk | seq_d << 48 for t, _, a in v.atribs(rr))
                if not ok: q.append("carpeta %d: %r no tiene ese $FILE_NAME con esta carpeta de padre" % (dk, nm))
            o += ln
        if not hijos: hojas.add(prof)

    def baja(vcn, prof):
        off = vcn * ivcn
        if prof > 32 or vcn in vistos: q.append("carpeta %d: bucle en el indice" % dk); return
        vistos.add(vcn)
        if off + isz > len(ia_datos): q.append("carpeta %d: VCN %d fuera de $INDEX_ALLOCATION" % (dk, vcn)); return
        b = v.arregla(ia_datos[off:off + isz], b"INDX")
        if b is None: q.append("carpeta %d: bloque VCN %d sin INDX o con USA mala" % (dk, vcn)); return
        if u64(b, 0x10) != vcn: q.append("carpeta %d: bloque VCN %d dice %d" % (dk, vcn, u64(b, 0x10)))
        i = off // isz
        if not (i // 8 < len(bmi) and bmi[i // 8] >> (i % 8) & 1): q.append("carpeta %d: bloque VCN %d no marcado en $BITMAP" % (dk, vcn))
        nodo(b[0x18:], isz - 0x18, prof, "VCN %d" % vcn)

    nodo(val[16:], len(val) - 16, 0, "raiz")
    CUENTA["carpetas"] += 1; CUENTA["entradas"] += len(nombres); CUENTA["bloques"] += len(vistos)
    if len(hojas) > 1: q.append("carpeta %d: hojas a alturas distintas %s" % (dk, sorted(hojas)))
    for a, b in zip(nombres, nombres[1:]):
        ka, kb = v.clave(a), v.clave(b)
        if not ka < kb: q.append("carpeta %d: fuera de orden %r, %r" % (dk, a, b)); break
    for i in range(len(bmi) * 8):
        if bmi[i // 8] >> (i % 8) & 1 and i * isz < ia_tam and (i * isz) // ivcn not in vistos:
            q.append("carpeta %d: bloque %d marcado y sin usar" % (dk, i))
    return q



def entradas(v, dk):
    """(nombre, mref, nombre_fn) de la carpeta dk, en el orden del arbol"""
    r = v.rec(dk); ra = v.atrib(r, 0x90, "$I30"); ia = v.atrib(r, 0xA0, "$I30")
    val = ra[u16(ra, 0x14):]; isz = u32(val, 8); ivcn = v.cl if isz >= v.cl else 512
    ia_datos = v.lee_runs(v.tramos(ia), u64(ia, 0x28)) if ia is not None else b""
    out = []

    def nodo(h):
        o = u32(h, 0)
        while True:
            ln, kl, fl = u16(h, o + 8), u16(h, o + 10), u16(h, o + 12)
            if fl & 1:
                vcn = u64(h, o + ln - 8)
                nodo(v.arregla(ia_datos[vcn * ivcn:vcn * ivcn + isz], b"INDX")[0x18:])
            if fl & 2: return
            fn = h[o + 0x10:o + 0x10 + kl]
            out.append((nombre_fn(fn), u64(h, o) & 0xFFFFFFFFFFFF, fn))
            o += ln
    nodo(val[16:])
    return out


def lista(img, desde="/"):
    """{ruta: (carpeta, contenido o None, mtime unix)} de lo que cuelga de desde (solo nombres Win32/POSIX, sin los DOS)"""
    v = Vol(img); res = {}
    k = 5
    for parte in [x for x in desde.split("/") if x]:
        k = [m for n, m, fn in entradas(v, k) if n == parte and fn[0x41] != 2][0]

    def recorre(dk, ruta):
        for n, m, fn in entradas(v, dk):
            if fn[0x41] == 2 or m == dk or (dk == 5 and n.startswith("$")): continue
            r = v.rec(m); si = v.valor(v.atrib(r, 0x10))
            mt = u64(si, 8) // 10 ** 7 - 11644473600
            sub = ruta + "/" + n
            if u16(r, 0x16) & 2: res[sub] = (True, None, mt); recorre(m, sub)
            else: res[sub] = (False, v.valor(v.atrib(r, 0x80)), mt)
    recorre(k, "")
    return res


if __name__ == "__main__":
    qs = revisa(sys.argv[1], [int(x) for x in sys.argv[2:]] or None)
    for x in qs[:50]: print("QUEJA:", x)
    print(("bien" if not qs else "%d quejas" % len(qs)) + " (%(carpetas)d carpetas, %(entradas)d entradas, %(bloques)d bloques de indice)" % CUENTA)
    sys.exit(1 if qs else 0)
