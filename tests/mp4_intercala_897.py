#!/usr/bin/env python3
"""SOMA_897_VIDEO_ENTERO: rehace un MP4 (un solo mdat) cambiando donde va el sonido dentro del archivo, para probar el
reproductor con archivos mal intercalados como los que dejaba la grabacion de pantalla tras un silencio largo:
    retraso=None -> todo el sonido al final del archivo
    retraso=s    -> cada trozo de sonido justo despues de la imagen de s segundos mas tarde
Solo mueve bytes y corrige las tablas stco: ffmpeg lo sigue decodificando igual.
    python3 tests/mp4_intercala_897.py entrada.mp4 salida.mp4 [segundos]"""
import struct
import sys
def boxes(b, a, e):
    while a < e:
        n, t = struct.unpack('>I4s', b[a:a+8]); h = 8
        if n == 1: n = struct.unpack('>Q', b[a+8:a+16])[0]; h = 16
        if n == 0: n = e - a
        yield t.decode('latin1'), a, a + h, a + n; a += n
def find(b, a, e, path):
    for t, s, d, f in boxes(b, a, e):
        if t == path[0]:
            return (s, d, f) if len(path) == 1 else find(b, d, f, path[1:])
def trak_info(b, d, f):
    stbl = find(b, d, f, ['mdia', 'minf', 'stbl']); _, sd, sf = stbl
    hdlr = find(b, d, f, ['mdia', 'hdlr']); kind = b[hdlr[1]+8:hdlr[1]+12].decode()
    mdhd = find(b, d, f, ['mdia', 'mdhd']); v = b[mdhd[1]]; ts = struct.unpack('>I', b[mdhd[1]+(20 if v else 12):][:4])[0]
    stco = find(b, sd, sf, ['stco']); n = struct.unpack('>I', b[stco[1]+4:stco[1]+8])[0]
    offs = list(struct.unpack('>%dI' % n, b[stco[1]+8:stco[1]+8+4*n]))
    stsz = find(b, sd, sf, ['stsz']); ss, cnt = struct.unpack('>II', b[stsz[1]+4:stsz[1]+12])
    sizes = [ss] * cnt if ss else list(struct.unpack('>%dI' % cnt, b[stsz[1]+12:stsz[1]+12+4*cnt]))
    stsc = find(b, sd, sf, ['stsc']); m = struct.unpack('>I', b[stsc[1]+4:stsc[1]+8])[0]
    ent = [struct.unpack('>III', b[stsc[1]+8+12*i:stsc[1]+20+12*i]) for i in range(m)]
    stts = find(b, sd, sf, ['stts']); k = struct.unpack('>I', b[stts[1]+4:stts[1]+8])[0]
    durs = []
    for i in range(k):
        c, dd = struct.unpack('>II', b[stts[1]+8+8*i:stts[1]+16+8*i]); durs += [dd] * c
    per = []
    for ci in range(n):
        spc = [e[1] for e in ent if e[0] <= ci + 1][-1]; per.append(spc)
    chunks = []; si = 0; t = 0
    for ci in range(n):
        sz = sum(sizes[si:si+per[ci]]); tt = t / ts
        for j in range(per[ci]): t += durs[si + j] if si + j < len(durs) else 0
        chunks.append([offs[ci], sz, tt]); si += per[ci]
    return kind, stco[1] + 8, chunks


def reordena(src, dst, ret=None):
    b = bytearray(open(src, 'rb').read())
    moov = find(b, 0, len(b), ['moov']); mdat = find(b, 0, len(b), ['mdat'])
    tr = [trak_info(b, d, f) for t, s, d, f in boxes(b, moov[1], moov[2]) if t == 'trak']
    vid = [x for x in tr if x[0] == 'vide'][0]; aud = [x for x in tr if x[0] == 'soun'][0]
    orden = [(c[2], 0, i) for i, c in enumerate(vid[2])]
    for i, c in enumerate(aud[2]):
        orden.append((1e9 + c[2] if ret is None else c[2] + ret, 1, i))
    orden.sort()
    out = bytearray(b[:mdat[1]]); nuevo = {}
    for _, k, i in orden:
        t_ = vid if k == 0 else aud; o, sz, _t = t_[2][i]; nuevo[(k, i)] = len(out); out += b[o:o + sz]
    if len(out) != mdat[2]:
        raise ValueError('el mdat no esta hecho solo de los trozos de las dos pistas')
    out += b[mdat[2]:]
    for k, t_ in ((0, vid), (1, aud)):
        for i in range(len(t_[2])):
            struct.pack_into('>I', out, t_[1] + 4 * i, nuevo[(k, i)])
    open(dst, 'wb').write(out)
    return len(vid[2]), len(aud[2])


if __name__ == '__main__':
    print(reordena(sys.argv[1], sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else None))
