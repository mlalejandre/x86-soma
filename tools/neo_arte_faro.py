#!/usr/bin/env python3
"""SOMA_1420_NEOGEO_AVENTURA: los dibujos, las canciones y los niveles del juego de muestra, «El faro dormido» (src/apps/neo_motor/aventura). Es de SOMA: la
historia, los personajes y la musica estan hechos aqui, con formas sueltas (circulos, palos y poligonos) y sin copiar a nadie.
    python3 tools/neo_arte_faro.py            vuelve a hacerlo todo"""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import neo_arte as A
from neo_arte import png, junta, lienzo, pega, espejo
T = 'aventura/'; N = (24, 20, 37); BL = (255, 255, 255)
def mez(a, b, k): return tuple(int(a[i] + (b[i] - a[i]) * k) for i in range(3))
def tri(c, l=.32, s=.34): return (c, mez(c, (255, 250, 225), l), mez(c, (22, 16, 60), s))       # el color, con luz y en sombra
class F:                                                   # un dibujo hecho con formas
    def __init__(s, w, h): s.w, s.h, s.p = w, h, lienzo(w, h)
    def _p(s, x, y, c):
        if 0 <= x < s.w and 0 <= y < s.h: s.p[y][x] = c
    def el(s, cx, cy, rx, ry, c, b=None, ang=0):           # c: un color o los tres de tri(). b: el borde
        co, se = math.cos(ang), math.sin(ang); R = max(rx, ry) + 2
        for y in range(int(cy - R), int(cy + R) + 1):
            for x in range(int(cx - R), int(cx + R) + 1):
                X, Y = x + .5 - cx, y + .5 - cy; u, v = (X * co + Y * se), (-X * se + Y * co)
                if b and (u / (rx + 1)) ** 2 + (v / (ry + 1)) ** 2 < 1: s._p(x, y, b)
                if (u / rx) ** 2 + (v / ry) ** 2 < 1:
                    k = (X / rx + Y / ry * 1.3); s._p(x, y, c if isinstance(c[0], int) else c[1] if k < -.75 else c[2] if k > .72 else c[0])
        return s
    def palo(s, x0, y0, x1, y1, r0, r1, c, b=None):
        R = max(r0, r1) + 2; dx, dy = x1 - x0, y1 - y0; L = dx * dx + dy * dy or 1e-6
        for paso in ((1, 0) if b else (0,)):
            for y in range(int(min(y0, y1) - R), int(max(y0, y1) + R) + 1):
                for x in range(int(min(x0, x1) - R), int(max(x0, x1) + R) + 1):
                    X, Y = x + .5, y + .5; t = max(0, min(1, ((X - x0) * dx + (Y - y0) * dy) / L)); ex, ey = X - x0 - t * dx, Y - y0 - t * dy; r = r0 + (r1 - r0) * t
                    if ex * ex + ey * ey < (r + paso) ** 2: s._p(x, y, b if paso else c if isinstance(c[0], int) else c[1] if (ex + ey) / (r + .01) < -.8 else c[2] if (ex + ey) / (r + .01) > .55 else c[0])
        return s
    def pol(s, pt, c, b=None, dentro=0):                   # dentro: solo encima de lo que ya hay
        ys = [p[1] for p in pt]; xs = [p[0] for p in pt]; den = set()
        for y in range(int(min(ys)) - 1, int(max(ys)) + 2):
            for x in range(int(min(xs)) - 1, int(max(xs)) + 2):
                X, Y, d = x + .5, y + .5, False
                for i in range(len(pt)):
                    (xa, ya), (xb, yb) = pt[i], pt[i - 1]
                    if (ya > Y) != (yb > Y) and X < (xb - xa) * (Y - ya) / (yb - ya) + xa: d = not d
                if d: den.add((x, y))
        for x, y in den:
            if b:
                for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if (x + i, y + j) not in den: s._p(x + i, y + j, b)
        for x, y in den:
            if not dentro or (0 <= x < s.w and 0 <= y < s.h and s.p[y][x]): s._p(x, y, c)
        return s
    def caja(s, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w): s._p(i, j, c)
        return s
    def borde(s, c=N):
        q = [(x, y) for y in range(s.h) for x in range(s.w) if not s.p[y][x] and any(0 <= x + i < s.w and 0 <= y + j < s.h and s.p[y + j][x + i] and s.p[y + j][x + i] != 'x' for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for x, y in q: s.p[y][x] = c
        return s
def hoja(r, *f): png(T + 'graficos/' + r + '.png', junta(*[(x.p if isinstance(x, F) else x) for x in f]))
def reduce(a, n, fijos=()):                                # como mucho n colores: los que menos salen, al que mas se les parece
    k = {}
    for q in a:
        for c in q:
            if c: k[c] = k.get(c, 0) + 1
    de = {}
    while len(k) > n:
        c = min((x for x in k if x not in fijos), key=lambda x: k[x]); m = min((x for x in k if x != c), key=lambda x: sum((x[i] - c[i]) ** 2 * (3, 6, 1)[i] for i in range(3))); k[m] += k.pop(c); de[c] = m
    def ve(c):
        while c in de: c = de[c]
        return c
    return [[c and ve(c) for c in q] for q in a]
# ---------------------------------------------------------------- Nora y Teo
PIEL = tri((244, 190, 148), .3, .22)
def nino(k, pose):
    """pose: b (sube y baja), inc (hacia delante), pd y pt (muslo y espinilla de cada pierna, en grados), br (los brazos), bu (la bufanda), cara"""
    chubas, luzc, sombc = k['abrigo']; bufa, _, bufs = k['bufanda']; pelo, pell, _ = k['pelo']; pan = k['pantalon']; bota = k['bota']; f = F(48, 48); P = dict(b=0, inc=0, p1=(8, 0), p2=(-8, 0), b1=(25, 20), b2=(-20, 15), bu=0, cara='', luz=0); P.update(pose)
    cx, ca = 23, 34 - P['b']; ho = lambda x, y, l, g: (x + l * math.sin(math.radians(g)), y + l * math.cos(math.radians(g)))
    cu = (cx + P['inc'], ca - 9); ca_ = (cu[0] + P['inc'] * .4 + 1, cu[1] - 9)
    def pierna(q, osc):
        r = ho(cx + (1.5 if not osc else -1), ca, 5, q[0]); t = ho(r[0], r[1], 5.4, q[0] - q[1]); f.palo(cx + (1.5 if not osc else -1), ca, r[0], r[1], 2.6, 2.4, mez(pan, N, .3) if osc else pan, N); f.palo(r[0], r[1], t[0], t[1], 2.4, 2.4, bota, N); f.el(t[0] + 1.4, t[1] + .6, 3.6, 2.4, bota, N); f.palo(r[0], r[1], t[0], t[1], 1.8, 1.8, bota)
    def brazo(q, osc, luz):
        c = sombc if osc else chubas; e = ho(cu[0] + (-1 if osc else 1), cu[1] + 1.5, 4.6, q[0]); m = ho(e[0], e[1], 4.6, q[0] + q[1]); f.palo(cu[0] + (-1 if osc else 1), cu[1] + 1.5, e[0], e[1], 2.2, 2, c, N); f.palo(e[0], e[1], m[0], m[1], 2, 1.8, c, N); f.palo(cu[0] + (-1 if osc else 1), cu[1] + 1.5, e[0], e[1], 1.8, 1.8, c); f.el(m[0], m[1], 1.9, 1.9, PIEL[0], N)
        if luz:
            x, y = m; f.caja(int(x) - 1, int(y) + 1, 3, 1, N); f.caja(int(x) - 3, int(y) + 2, 7, 7, N); f.caja(int(x) - 2, int(y) + 3, 5, 5, (255, 214, 84)); f.caja(int(x) - 1, int(y) + 4, 3, 3, BL if P['luz'] else (255, 240, 170)); f.caja(int(x) - 2, int(y) + 9, 5, 1, N)
    brazo(P['b2'], 1, 0); pierna(P['p2'], 1)
    w = P['bu']; pt = [(cu[0] - 1, cu[1] - 1.5), (cu[0] - 8, cu[1] - 1 + w), (cu[0] - 15, cu[1] + 1 - w * 1.2), (cu[0] - 14.5, cu[1] + 4 - w * 1.2), (cu[0] - 8, cu[1] + 3 + w), (cu[0] - 1, cu[1] + 2)]; f.pol(pt, bufs, N)
    pierna(P['p1'], 0)
    f.pol([(cu[0] - 5, cu[1]), (cu[0] + 5, cu[1]), (cx + 6.5, ca + 2.5), (cx - 6.5, ca + 2.5)], chubas, N); f.pol([(cu[0] - 5, cu[1] + 1), (cu[0] - 2.4, cu[1] + 1), (cx - 3, ca + 2.4), (cx - 6.3, ca + 2.4)], luzc); f.pol([(cu[0] + 3, cu[1] + 1), (cu[0] + 5, cu[1] + 1), (cx + 6.3, ca + 2.4), (cx + 3.4, ca + 2.4)], sombc)
    f._p(int(cx + 1), int(ca - 3), (255, 214, 84)); f._p(int(cx + 1), int(ca), (255, 214, 84))
    # la cabeza
    x, y = ca_; k['detras'](f, x, y, w); f.el(x, y, 9, 8.6, PIEL, N); k['peinado'](f, x, y, w)
    if P['cara'] == 'x':
        for i in range(3):
            for ox in (1, 6): f._p(int(x) + ox + i - 1, int(y) + 1 + i - 1, N); f._p(int(x) + ox + 1 - i, int(y) + 1 + i - 1, N)
    elif P['cara'] == '-': f.caja(int(x), int(y) + 1, 3, 1, N); f.caja(int(x) + 5, int(y) + 1, 3, 1, N)
    else: f.caja(int(x) + 1, int(y) - 1, 2, 4, N); f.caja(int(x) + 6, int(y) - 1, 2, 4, N); f._p(int(x) + 1, int(y) - 1, BL); f._p(int(x) + 6, int(y) - 1, BL)
    f._p(int(x) - 1, int(y) + 4, (236, 130, 120)); f._p(int(x), int(y) + 4, (236, 130, 120))
    if P['cara'] == 'o': f.caja(int(x) + 3, int(y) + 4, 3, 2, N)
    elif P['cara'] != 'x': f.caja(int(x) + 3, int(y) + 5, 3, 1, (150, 70, 70))
    f.palo(cu[0] - 4.4, cu[1] - .6, cu[0] + 5, cu[1] - .4, 2.1, 2.1, bufa, N); f.palo(cu[0] - 4, cu[1] - 1, cu[0] + 4, cu[1] - .8, 1.6, 1.6, bufa); brazo(P['b1'], 0, 1); return f
def pelo_nora(f, x, y, w):
    c = NORA['pelo']; f.pol([(x - 9.5, y + 3), (x - 9.6, y - 3), (x - 6, y - 9), (x, y - 10.4), (x + 6, y - 9), (x + 9.4, y - 4), (x + 8, y - 3), (x + 4, y - 5.4), (x - 1, y - 3.4), (x - 4.6, y - 1.4), (x - 5, y + 5), (x - 8, y + 6)], c[0], N); f.pol([(x - 5, y - 7), (x, y - 9.4), (x + 4, y - 8.4), (x - 1, y - 7)], c[1])
def mono_nora(f, x, y, w): f.el(x - 8.6, y - 7 + w * .3, 4.4, 4.2, NORA['pelo'][:2] + (NORA['pelo'][0],), N)
def gorro_teo(f, x, y, w):
    c = TEO['gorro']; f.pol([(x - 9, y + 4), (x - 9.4, y - 2), (x - 5, y - 2), (x - 5, y + 3)], TEO['pelo'][0], N); f.pol([(x - 9.6, y - 2), (x - 9, y - 7), (x - 4, y - 11), (x + 3, y - 11), (x + 8, y - 7), (x + 9.4, y - 3)], c[0], N); f.pol([(x - 5, y - 8), (x - 2, y - 10.4), (x + 3, y - 10.2), (x - 1, y - 8)], c[1]); f.pol([(x - 10, y - 1.6), (x - 10, y - 5), (x + 10, y - 5.6), (x + 10, y - 2)], c[2], N)
def pompon_teo(f, x, y, w): f.el(x - 2, y - 12, 3, 2.8, BL, N)
NORA = dict(abrigo=tri((36, 142, 148)), bufanda=tri((238, 112, 54), .2, .28), pelo=tri((112, 48, 44), .25, .3), pantalon=(58, 62, 104), bota=(226, 226, 236), peinado=pelo_nora, detras=mono_nora)
TEO = dict(abrigo=tri((214, 160, 44)), bufanda=tri((70, 110, 190), .2, .28), pelo=tri((60, 44, 40), .25, .3), gorro=((176, 54, 60), (222, 110, 100), (130, 36, 52)), pantalon=(74, 60, 52), bota=(120, 78, 50), peinado=gorro_teo, detras=pompon_teo)
def poses(k):
    a = [dict(), dict(b=1, bu=1), dict(cara='-')]          # 0-2 quieto
    for i in range(6):                                     # 3-8 anda
        t = i * math.pi / 3; s = math.sin(t); c = math.cos(t); a.append(dict(b=1 if i % 3 == 1 else 0, inc=1.5, p1=(34 * s, 34 * max(0, -c) + 6), p2=(-34 * s, 34 * max(0, c) + 6), b1=(30 - 20 * s, 34), b2=(-10 + 36 * s, 26), bu=2 * math.sin(t * 2)))
    a += [dict(b=2, inc=1, p1=(52, 74), p2=(-14, 26), b1=(110, 16), b2=(-60, 10), bu=3), dict(b=2, p1=(26, 40), p2=(-28, 34), b1=(135, 10), b2=(-120, 10), bu=-5, cara='o')]          # 9 salta, 10 cae
    a += [dict(inc=1.5, p1=(26, 10), p2=(-24, 4), b1=(92, 0), b2=(-34, 20), luz=1, bu=1), dict(inc=.5, p1=(20, 8), p2=(-20, 4), b1=(80, 14), b2=(-30, 20), bu=2)]          # 11 y 12 ataca
    a += [dict(inc=-3, p1=(34, 20), p2=(6, 30), b1=(70, 30), b2=(-80, 10), cara='x', bu=-3)]          # 13 herido
    r = [nino(k, p) for p in a]
    c = nino(k, dict(cara='x', p1=(10, 0), p2=(-6, 0), b1=(20, 0), b2=(-20, 0))); g = lienzo(48, 48)   # 14 en el suelo: la misma, tumbada
    for y in range(48):
        for x in range(48):
            if c.p[y][x] and 0 <= 47 - (47 - y) < 48: g[min(47, x + 12)][y] = c.p[y][x]
    return r + [g]
for k, q in (('nora', NORA), ('teo', TEO)): png(T + 'graficos/%s.png' % k, reduce(junta(*[(x.p if isinstance(x, F) else x) for x in poses(q)]), 15, (N, BL)))
# ---------------------------------------------------------------- la abuela Brisa, y los carteles
def abuela(b):
    f = F(48, 48); v = tri((110, 84, 150)); pl = tri((214, 214, 226), .5, .25); de = (236, 232, 240)
    f.palo(35, 22, 37, 46, 1.4, 1.4, (134, 88, 54), N); f.el(35, 20, 2.6, 2.2, (134, 88, 54), N)
    f.pol([(17, 24 + b), (31, 24 + b), (36, 46), (12, 46)], v[0], N); f.pol([(17, 25 + b), (20, 25 + b), (17, 46), (12.4, 46)], v[1]); f.pol([(22, 27 + b), (31, 27 + b), (33, 45), (21, 45)], de); f.palo(30, 28 + b, 35, 31 + b, 2.2, 2, v, N); f.el(36, 31, 2, 2, PIEL[0], N)
    f.el(13.5, 7 + b, 5, 4.8, pl, N); f.el(23, 15 + b, 9.6, 9, PIEL, N); f.pol([(13, 18 + b), (13, 10 + b), (18, 5 + b), (26, 4.4 + b), (32, 9 + b), (32, 12 + b), (26, 9 + b), (19, 11 + b), (17, 19 + b)], pl[0], N); f.pol([(18, 7 + b), (24, 5.4 + b), (27, 6.6 + b), (20, 8.6 + b)], BL)
    for x in (23, 29): f.caja(x, 14 + b, 4, 1, (120, 90, 60)); f.caja(x, 17 + b, 4, 1, (120, 90, 60)); f.caja(x + 1, 15 + b, 2, 2, N)
    f.caja(26, 20 + b, 3, 1, (150, 70, 70)); f.palo(17, 24 + b, 31, 24 + b, 2.2, 2.2, tri((206, 84, 110)), N); return f
hoja('abuela', abuela(0), abuela(1))
def cartel():
    f = F(32, 32); m = tri((176, 118, 66)); f.palo(16, 14, 16, 31, 2, 2, m, N); f.pol([(3, 4), (27, 4), (31, 11), (27, 18), (3, 18)], m[0], N); f.caja(4, 5, 23, 2, m[1]); f.caja(4, 16, 23, 2, m[2])
    for y, w in ((8, 14), (11, 18), (14, 10)): f.caja(7, y, w, 1, (92, 56, 36))
    return f
hoja('cartel', cartel())
# ---------------------------------------------------------------- los enemigos
def cangrejo(k):
    f = F(48, 32); r = tri((222, 78, 58)); d = [0, 1.5, 0, -1.5][k]
    for i, x in enumerate((13, 18, 30, 35)):
        l = -1 if i < 2 else 1; o = d if i % 2 else -d; f.palo(x, 23, x + l * 4 + o * .6, 26, 1.5, 1.3, r[2], N); f.palo(x + l * 4 + o * .6, 26, x + l * 5 + o, 30, 1.3, .9, r[2], N)
    for l in (-1, 1): x = 24 + l * 14; f.palo(24 + l * 9, 20, x, 14 + d * l * .5, 1.8, 1.8, r[0], N); f.el(x + l * 2, 10 + d * l * .5, 5, 5.4, r, N); f.pol([(x + l * 2 - 1.6, 2 + d * l * .5), (x + l * 2 + 1.6, 2 + d * l * .5), (x + l * 2, 9 + d * l * .5)], N, None, 1)
    f.el(24, 20, 12.4, 7.6, r, N); f.el(24, 24, 8, 3, (250, 206, 160))
    for x in (20, 28): f.palo(x, 14, x, 9, 1.2, 1.2, r[0], N); f.el(x, 7.5, 2.8, 2.8, BL, N); f.caja(x - 1 + (k == 2), 7, 2, 2, N)
    f.pol([(18.5, 18), (22, 19.6), (18.5, 20)], N); f.pol([(29.5, 18), (26, 19.6), (29.5, 20)], N); f.caja(22, 22, 5, 1, N); return f
hoja('cangrejo', *[cangrejo(k) for k in range(4)])
def gaviota(k):
    f = F(48, 32); g = ((238, 240, 248), BL, (176, 184, 206)); al = [(-12, -2), (-6, 1), (7, 2), (-4, 1)][k]
    f.pol([(8, 14), (1, 12), (2, 18), (10, 19)], g[2], N); f.el(20, 17, 11.5, 5.6, g, N); f.el(32, 12, 5.6, 5.2, g, N); f.pol([(37, 11), (45, 14), (37, 15.5)], (250, 176, 50), N); f.caja(33, 10, 2, 3, N); f.pol([(30, 7), (36, 9.4), (30, 9)], N)
    f.pol([(27, 14), (17, 15.5), (7, 14.5 + al[0]), (13, 13 + al[0] * 1.1), (20, 13.5 + al[0] * .6)] if al[0] < 0 else [(27, 14), (16, 14), (9, 16 + al[0]), (15, 18.5 + al[0]), (23, 18)], (150, 158, 182), N); f.palo(18, 22, 20, 25, .8, .8, (250, 176, 50), N); return f
hoja('gaviota', *[gaviota(k) for k in range(4)])
def pulpo(k):
    f = F(32, 32); m = tri((172, 88, 184)); q = [0, 1, 0, 2][k]
    for i, x in enumerate((6, 11, 21, 26)): o = (1 if (i + k) % 2 else -1); f.palo(16 + (x - 16) * .5, 22, x, 27, 2.6, 2.2, m[2], N); f.palo(x, 27, x + (-3 if x < 16 else 3), 28 + o * .6, 2, 1.3, m[2], N)
    f.palo(16, 24, 16 + (1 if k % 2 else -1), 29, 2.8, 1.8, m[0], N); f.el(16, 14 + (q == 1), 11, 12 - (q == 1), m, N)
    for x in (12, 21): f.el(x, 14, 3.3, 3.8, BL, N); f.caja(x - 1 + (x > 16) * 0, 14, 2, 3, N)
    if q == 2: f.el(16.5, 21, 3.4, 3, N)
    else: f.caja(14, 20, 6, 1, N)
    f.el(9, 7, 1.6, 1.4, m[1]); f.el(23, 8, 1.2, 1, m[2]); return f
hoja('pulpo', *[pulpo(k) for k in range(4)])
def polilla(k):
    f = F(32, 32); a = tri((206, 176, 120), .4, .4); b = [1, .55, .2, .55][k]
    for l in (-1, 1):
        f.pol([(16, 13), (16 + l * 14 * b, 4), (16 + l * 15 * b, 13), (16 + l * 9 * b, 18), (16, 18)], a[0], N); f.pol([(16, 17), (16 + l * 10 * b, 18), (16 + l * 9 * b, 26), (16 + l * 3 * b, 24)], a[2], N)
        if b > .3: f.el(16 + l * 10 * b, 10.5, 2.6 * b + .4, 2.8, (92, 52, 110)); f.el(16 + l * 10 * b, 10.5, 1.2 * b + .2, 1.3, (255, 214, 84))
        f.palo(16 + l * 1.5, 8, 16 + l * 5, 2, .7, .7, N)
    f.palo(16, 11, 16, 23, 3, 1.6, tri((120, 84, 70)), N); f.el(16, 9.5, 3.8, 3.4, tri((150, 110, 88)), N); f.caja(13, 9, 2, 2, (255, 90, 80)); f.caja(17, 9, 2, 2, (255, 90, 80)); return f
hoja('polilla', *[polilla(k) for k in range(4)])
def seta(k, malo):                                         # la del bosque: la mala salta; la buena es un muelle
    f = F(32, 32); c = tri((204, 70, 96) if malo else (82, 176, 120)); q = [0, 3, -3][k]; y = 14 + q; f.palo(16, 20 + q * .5, 16, 27, 4.6, 5.4, tri((240, 222, 196), .5, .2), N); f.pol([(2, y + 4), (4, y - 3), (10, y - 9), (16, y - 10.4), (22, y - 9), (28, y - 3), (30, y + 4), (24, y + 6.6), (8, y + 6.6)], c[0], N); f.pol([(6, y - 3), (11, y - 8), (16, y - 9), (12, y - 5), (8, y)], c[1]); f.pol([(24, y + 6), (29.6, y + 3), (27, y - 3), (25, y + 3), (8, y + 5), (9, y + 6.4)], c[2])
    for x, z, r in ((11, y - 1, 2.6), (20, y - 4, 2.2), (24, y + 1.6, 1.8)): f.el(x, z, r, r * .9, (255, 240, 220))
    if malo: f.caja(12, 23, 2, 3, N); f.caja(18, 23, 2, 3, N); f.pol([(10, 21), (15, 22.6), (15, 23.4)], N); f.pol([(22, 21), (17, 22.6), (17, 23.4)], N)
    else:
        for yy in (21, 24): f.caja(12, yy + (k == 1), 8, 1, (190, 160, 130))
    return f
hoja('seta', *[seta(k, 1) for k in range(3)]); hoja('muelle', *[seta(k, 0) for k in range(3)])
def murci(k):
    f = F(32, 32); m = tri((84, 92, 150)); a = [-7, 0, 6][k]
    for l in (-1, 1): f.pol([(16 + l * 3, 14), (16 + l * 9, 11 + a), (16 + l * 15, 13 + a), (16 + l * 12, 17 + a * .6), (16 + l * 9, 16 + a * .4), (16 + l * 7, 20), (16 + l * 3, 19)], m[2], N); f.pol([(16 + l * 2, 10), (16 + l * 6, 3), (16 + l * 6, 11)], m[0], N)
    f.el(16, 15, 6, 6.4, m, N); f.caja(12, 13, 3, 3, (255, 226, 110)); f.caja(17, 13, 3, 3, (255, 226, 110)); f.caja(13, 14, 1, 2, N); f.caja(18, 14, 1, 2, N); f.caja(13, 18, 6, 1, N); f._p(14, 19, BL); f._p(17, 19, BL); return f
hoja('murcielago', *[murci(k) for k in range(3)])
def sombra(k):                                             # las sombras del faro: huyen de la luz, y no se caen
    f = F(32, 48); s = ((62, 52, 116), (112, 96, 180), (40, 34, 82)); o = [0, 1, 2, 1][k]
    f.pol([(16, 3 + o), (24, 7 + o), (28, 16 + o), (28, 34), (29, 42 - o), (24, 38), (21, 45 - o), (16, 39), (12, 45 - (2 - o)), (8, 38), (3, 43 - (2 - o)), (4, 32), (4, 16 + o), (8, 7 + o)], s[0], N); f.pol([(14, 5 + o), (8, 9 + o), (6, 17 + o), (6, 32), (9, 26), (10, 13 + o)], s[1]); f.pol([(25, 12 + o), (27, 18 + o), (27, 36), (23, 34)], s[2])
    for x in (11, 19): f.el(x + 1.5, 17 + o, 3, 4, (214, 250, 255)); f.caja(x + 1, 16 + o, 2, 4, N)
    f.el(16.5, 26 + o, 2.6, 3.4 if k % 2 else 2, N); return f
hoja('sombra', *[sombra(k) for k in range(4)])
def medusa(k):
    f = F(32, 32); m = tri((240, 130, 180), .5, .3); q = [0, 1.4, 0, -1.4][k]
    for i, x in enumerate((9, 13, 19, 23)): o = 2 if (i + k) % 2 else -2; f.palo(x, 16, x + o, 22, 1.2, 1, m[2], N); f.palo(x + o, 22, x - o * .6, 29 - (i % 2) * 2, 1, .6, m[2], N)
    f.pol([(16 + 11 * math.cos(t * math.pi / 10) * (1 + q * .06), 17 - (12 - q) * math.sin(t * math.pi / 10)) for t in range(11)], m[0], N); f.pol([(6.6, 16), (8, 10), (13, 6.4), (18, 6), (12, 10), (10, 16)], m[1])
    for x in (12, 18): f.caja(x, 11, 2, 4, N)
    f.caja(14, 15, 4, 1, N); return f
hoja('medusa', *[medusa(k) for k in range(4)])
def carambano(k):
    f = F(16, 32); c = tri((150, 200, 224), .6, .4)
    if k == 0: f.pol([(1, 0), (15, 0), (11, 14), (8, 30), (5, 14)], c[0], N); f.pol([(3, 0), (6, 0), (7, 16), (8, 26), (5, 12)], c[1]); f.pol([(12, 0), (14, 0), (10, 13), (9, 18)], c[2])
    else:
        for x, y, r in ((4, 26, 3), (11, 27, 3.4), (8, 22, 2.4)): f.el(x, y, r, r * .8, c, N)
    return f
hoja('carambano', carambano(0), carambano(1))
# ---------------------------------------------------------------- Tenazon, el cangrejo ermitano que se ha llevado la luz del faro
def tenazon(b, pinza, ojo):
    f = F(128, 96); r = tri((196, 72, 92)); c = tri((226, 206, 172)); m = tri((110, 116, 146)); y = b
    for i, (x, z) in enumerate(((40, 118), (52, 122), (74, 122), (86, 118))):
        l = -1 if i < 2 else 1; f.palo(x, 72 + y, x + l * 13, 78 + y * .5, 4, 3.4, r[2], N); f.palo(x + l * 13, 78 + y * .5, x + l * 17, 93, 3, 1.6, r[2], N)
    # la linterna del faro, que lleva de concha
    f.pol([(66, 12 + y), (96, 6 + y), (119, 22 + y), (122, 52 + y), (108, 70 + y), (70, 70 + y), (56, 50 + y)], m[0], N); f.pol([(68, 15 + y), (95, 9 + y), (106, 17 + y), (74, 23 + y), (62, 46 + y), (59, 46 + y)], m[1]); f.pol([(119, 28 + y), (120, 52 + y), (107, 68 + y), (84, 68 + y), (106, 56 + y)], m[2])
    f.el(90, 40 + y, 22, 20, (255, 178, 58), N); f.el(90, 40 + y, 18, 16.4, (255, 226, 120)); f.el(88, 38 + y, 11, 10, BL if ojo else (255, 246, 196))
    for q in range(4): t = q * math.pi / 4 + .4; f.palo(90 + 21 * math.cos(t), 40 + y + 19 * math.sin(t), 90 - 21 * math.cos(t), 40 + y - 19 * math.sin(t), .8, .8, m[2])
    # el cuerpo
    f.el(46, 64 + y, 27, 17, r, N); f.el(42, 72 + y, 16, 7, c[0])
    for x, l in ((32, -1), (50, 1)):
        f.palo(x, 52 + y, x - 3, 36 + y, 3, 2.6, r[0], N); f.el(x - 4, 31 + y, 7.6, 7.6, BL, N); f.el(x - 6, 31 + y, 3.4, 4, (255, 90, 60) if ojo else (70, 40, 90)); f.caja(x - 7, 29 + y, 3, 4, N); f.pol([(x - 13, 24 + y - l), (x + 4, 23 + y + l), (x + 4, 27 + y + l), (x - 13, 28 + y - l)], r[2], N)
    for i in range(4): f.pol([(27 + i * 6, 64 + y), (32 + i * 6, 64 + y), (29.5 + i * 6, 69 + y)], BL, N)
    # las pinzas
    p = pinza; f.palo(28, 66 + y, 14, 58 + y - p, 5, 5, r[0], N); f.el(13, 44 + y - p, 11.6, 14, r, N); f.pol([(3 + p * .3, 26 + y - p), (12, 27 + y - p), (11, 46 + y - p)], N, None, 1); f.palo(20, 40 + y - p, 21, 30 + y - p, 3.4, 2, r[1], N)
    f.palo(60, 74 + y, 66, 82 + y, 4.6, 4.6, r[2], N); f.el(68, 80 + y, 9, 7, r, N); f.pol([(60, 77 + y), (66, 80 + y), (59, 81 + y)], N); return f
hoja('tenazon', *[espejo(tenazon(*q).p) for q in ((0, 0, 0), (2, 2, 0), (0, 14, 1), (3, 4, 1))])
# ---------------------------------------------------------------- las cosas
def concha(k):
    f = F(16, 16); c = tri((250, 170, 130), .5, .25); w = [6.4, 4.4, 1.6, 4.4][k]
    f.pol([(8 - w, 7), (8 - w * .7, 3), (8, 1.4), (8 + w * .7, 3), (8 + w, 7), (8 + w * .4, 13), (8 - w * .4, 13)], c[0], N); f.pol([(8 - w + .6, 7), (8 - w * .6, 3.4), (8, 2), (8 - w * .3, 12)], c[1])
    if w > 2:
        for t in (-.5, 0, .5): f.palo(8 + w * t * 1.3, 4, 8 + w * t * .3, 12, .3, .3, (196, 100, 88))
    f.caja(int(8 - w * .4), 13, max(2, int(w * .8)), 2, c[2]); return f.borde()
hoja('concha', *[concha(k) for k in range(4)])
def corazon(b):
    f = F(16, 16); r = tri((232, 60, 84), .5, .3); f.el(5.2, 6 + b, 4, 4, r[0]); f.el(10.8, 6 + b, 4, 4, r[0]); f.pol([(1.4, 7 + b), (14.6, 7 + b), (8, 14.6)], r[0]); f.el(4.4, 5 + b, 1.6, 1.5, BL); f.pol([(14, 8 + b), (8, 14), (8, 11)], r[2]); return f.borde()
hoja('corazon', corazon(0), corazon(1))
def vida():
    n = nino(NORA, {}); f = F(32, 32); f.el(16, 16, 14.4, 14.4, tri((255, 206, 80), .5, .25), N); f.el(16, 16, 11.6, 11.6, (70, 110, 170)); k = lienzo(48, 48); pega(k, n.p, 0, 0)
    for y in range(32):
        for x in range(32):
            c = k[y + 1][x + 8] if y < 24 else None
            if c and (x - 15.5) ** 2 + (y - 15.5) ** 2 < 134: f.p[y][x] = c
    return f
hoja('vida', vida())
def chispa(k, g):
    f = F(16, 16); r = [5, 4][k] + g
    if g: f.pol([(0, 5 - k), (13, 3), (15, 8), (13, 13), (0, 11 + k)], (255, 178, 58), N); f.pol([(2, 7), (12, 5), (14, 8), (12, 11), (2, 9)], (255, 240, 160)); return f
    f.el(8, 8, r, r, (255, 178, 58), N); f.el(8, 8, r - 1.4, r - 1.4, (255, 226, 120)); f.el(7.6, 7.6, r - 3, r - 3, BL); return f
hoja('chispa', chispa(0, 0), chispa(1, 0)); hoja('rayo', chispa(0, 1), chispa(1, 1))
def tinta(k): f = F(16, 16); f.el(8, 8 + k, 4.6 - k * .6, 4.2 + k * .6, tri((92, 52, 140), .4, .3), N); return f
hoja('tinta', tinta(0), tinta(1))
def lente(k): f = F(32, 32); f.el(16, 16, 12.4, 12.4, tri((206, 160, 70), .5, .3), N); f.el(16, 16, 9, 9, tri((120, 210, 240), .6, .3), N); f.pol([(10 + k * 3, 18), (17 + k * 3, 9), (19 + k * 3, 10), (12 + k * 3, 20)], BL); f.caja(14, 1, 4, 3, (206, 160, 70)); return f.borde()
hoja('lente', lente(0), lente(1))
def llave(k): f = F(32, 32); c = tri((244, 200, 70), .5, .3); y = k; f.el(16, 9 + y, 6.4, 6.4, c, N); f.el(16, 9 + y, 2.6, 2.6, (70, 60, 90)); f.palo(16, 16 + y, 16, 28 + y, 1.6, 1.6, c, N); f.caja(17, 22 + y, 5, 3, c[0]); f.caja(17, 27 + y, 4, 2, c[2]); return f.borde()
hoja('llave', llave(0), llave(1))
def puerta():
    f = F(32, 64); m = tri((140, 88, 56)); h = tri((130, 136, 160)); f.caja(3, 2, 26, 62, N); f.caja(5, 4, 22, 60, m[0])
    for x in (5, 12, 19): f.caja(x, 4, 1, 60, m[1]); f.caja(x + 6, 4, 1, 60, m[2])
    for y in (10, 50): f.caja(4, y, 24, 5, h[0]); f.caja(4, y, 24, 1, h[1]); f.caja(4, y + 5, 24, 1, h[2])
    f.caja(18, 28, 8, 11, N); f.caja(19, 29, 6, 9, (244, 200, 70)); f.caja(21, 31, 2, 4, N); return f
hoja('puerta', puerta())
def farolillo(k):
    f = F(32, 48); h = tri((92, 98, 124)); f.palo(16, 20, 16, 46, 1.8, 1.8, h, N); f.caja(9, 44, 14, 4, N); f.caja(10, 44, 12, 3, h[0]); f.caja(8, 4, 16, 17, N); f.caja(9, 5, 14, 15, (60, 66, 92) if not k else (255, 206, 84)); f.pol([(6, 5), (16, -1), (26, 5)], h[0], N); f.caja(7, 20, 18, 2, h[2])
    if k: f.el(16, 13, 5 + k * .6, 5.6 + k * .6, (255, 240, 170)); f.el(16, 13, 2.6, 3, BL)
    f.caja(15, 5, 1, 15, h[2]); return f
hoja('farolillo', *[farolillo(k) for k in range(3)])
def tabla(): f = F(48, 16); m = tri((176, 118, 66)); f.caja(0, 1, 48, 9, N); f.caja(1, 2, 46, 7, m[0]); f.caja(1, 2, 46, 2, m[1]); f.caja(1, 7, 46, 2, m[2]); [f.caja(x, 2, 1, 7, m[2]) for x in (15, 31)]; [f.pol([(x - 3, 10), (x + 3, 10), (x, 15)], (206, 160, 70), N) for x in (8, 39)]; return f
hoja('tabla', tabla())
def barril(k):
    f = F(32, 32); m = tri((186, 124, 70)); h = (104, 110, 136)
    if k: [f.pol([(x, y), (x + 9, y - 3), (x + 10, y + 1), (x + 1, y + 4)], m[i % 3], N) for i, (x, y) in enumerate(((2, 10), (18, 6), (8, 20), (20, 24)))]; return f
    f.pol([(6, 1), (26, 1), (29.6, 11), (29.6, 21), (26, 31), (6, 31), (2.4, 21), (2.4, 11)], m[0], N); f.pol([(7, 2), (12, 2), (9, 16), (12, 30), (7, 30), (3.4, 20), (3.4, 11)], m[1]); f.pol([(22, 2), (25, 2), (28.6, 11), (28.6, 21), (25, 30), (22, 30), (24, 16)], m[2])
    for x in (12, 18): f.caja(x, 2, 1, 28, m[2])
    for y in (7, 22): f.caja(3 if y == 7 else 3, y, 26, 3, h); f.caja(4, y, 24, 1, mez(h, BL, .4))
    return f
hoja('barril', barril(0), barril(1))
def senal(k):                                              # la meta: un farol grande, con la luz que crece
    f = F(48, 64); h = tri((92, 98, 124)); f.palo(24, 24, 24, 62, 2.6, 2.6, h, N); f.pol([(14, 63), (34, 63), (30, 57), (18, 57)], h[0], N); f.caja(13, 6, 22, 23, N); f.caja(14, 7, 20, 21, (255, 196, 80)); f.pol([(10, 7), (24, -2), (38, 7)], h[0], N); f.caja(12, 28, 24, 3, h[2])
    f.el(24, 17.5, 6.6 + k * .9, 7 + k * .9, (255, 236, 150)); f.el(24, 17.5, 3.4 + k * .5, 4 + k * .5, BL)
    for x in (18, 29): f.caja(x, 7, 1, 21, h[2])
    return f
hoja('farol', *[senal(k) for k in (0, 1, 2, 1)])
# ---------------------------------------------------------------- las casillas. En todas las hojas, lo mismo en el mismo sitio:
# 1 el borde de arriba  2 dentro  3 y 4 las orillas de arriba  5 bloque  6 tablon  7 pinchos  8 y 9 adornos  10 dentro, con algo  11 y 12 las paredes  13 el techo  14-16 mas adornos
def ruido(s): r = random.Random(s); return lambda: r.random()
def casillas(nombre, tierra, arriba, bloque, tabl, pinchos, adornos, dentro, s):
    t = tri(tierra, .16, .2); a = tri(arriba, .4, .3); z = ruido(s)
    def suelo():
        q = lienzo(16, 16, t[0])
        for y in range(16):
            for x in range(16):
                k = z(); q[y][x] = t[1] if k < .06 else t[2] if k < .13 else t[0]
        return q
    def hierba(q):
        for x in range(16):
            k = 4 + (x * 7 % 5) // 2
            for y in range(k): q[y][x] = a[1] if y < 2 else a[0]
            q[k][x] = a[2]
        return q
    def orilla(q, izq, y0=0):
        for y in range(y0, 16):
            x = 0 if izq else 15; q[y][x] = N; q[y][x + (1 if izq else -1)] = t[1] if izq else t[2]
        return q
    f1, f2 = hierba(suelo()), suelo(); techo = suelo()
    for x in range(16):
        k = (x * 5 % 7) // 2
        for y in range(k): techo[15 - y][x] = None
        techo[15 - k][x] = N; techo[14 - k][x] = t[2]
    b = tri(bloque, .3, .3); bl = lienzo(16, 16, b[0])
    for y in range(16):
        for x in range(16):
            j = y % 8 == 7 or (x + (y // 8) * 8) % 16 == 15; bl[y][x] = mez(b[2], N, .4) if j else b[1] if y % 8 == 0 or (x + (y // 8) * 8) % 16 == 0 else b[2] if y % 8 == 6 else b[0]
    m = tri(tabl); ta = lienzo(16, 16)
    for y in range(8):
        for x in range(16): ta[y][x] = N if y in (0, 7) else m[1] if y == 1 else m[2] if y > 4 or x % 8 == 7 else m[0]
    pi = lienzo(16, 16); P = tri(pinchos, .6, .4)
    for x in range(16):
        for y in range(16):
            d = abs(x % 8 - 3.5)
            if y >= 3 and d <= (y - 2) / 3.4: pi[y][x] = N if d > (y - 2) / 3.4 - .9 and y < 14 else P[1] if x % 8 < 3 else P[2] if x % 8 > 4 else P[0]
    d = suelo(); dentro(d); lista = [f1, f2, orilla(hierba(suelo()), 1), orilla(hierba(suelo()), 0), bl, ta, pi, adornos[0], adornos[1], d, orilla(suelo(), 1), orilla(suelo(), 0), techo] + list(adornos[2:]); lista += [lienzo(16, 16)] * (16 - len(lista)); png(T + 'graficos/' + nombre + '.png', junta(*lista))
def ad(g, w=16): f = F(w, 16); g(f); return f.p
def _estrella(f): c = tri((250, 150, 90), .5, .3); [f.palo(8, 10, 8 + 5.4 * math.sin(i * 1.2566), 10 - 5 * math.cos(i * 1.2566), 2, .9, c[0], N) for i in range(5)]; f.el(8, 10, 2.6, 2.4, c[1])
def _junco(f): [f.palo(x, 16, x + d, 4 + abs(d), .9, .6, (104, 160, 84) if i % 2 else (70, 126, 70)) for i, (x, d) in enumerate(((3, -2), (6, -1), (8, 1), (11, 2), (13, 1)))]
def _concha(f): f.el(8, 13, 5, 3.6, tri((240, 200, 190), .5, .25), N); [f.palo(8 + i * 2, 11, 8 + i, 15, .3, .3, (190, 130, 130)) for i in (-1, 0, 1)]
def _hueso(q): pega(q, A.dib("w.w\n.w.\nw.w", dict(w=(244, 236, 214)), 2), 4, 5)
casillas('t_playa', (226, 190, 128), (250, 226, 160), (150, 152, 170), (176, 118, 66), (200, 206, 224), [ad(_junco), ad(_estrella), ad(_concha)], _hueso, 3)
def _helecho(f): [f.palo(8, 15, 8 + d, 6 + abs(d) * .8, 1.2, .6, (62, 140, 92) if i % 2 else (40, 104, 78)) for i, d in enumerate((-7, -4, 0, 4, 7))]
def _luciernagas(f): [f.el(x, y, 1.4, 1.4, (255, 240, 130)) for x, y in ((3, 4), (11, 2), (8, 10))]
def _setitas(f): [(f.caja(x, 11, 3, 5, (240, 222, 196)), f.el(x + 1.5, 10, 3.4, 2.6, (204, 70, 96), N)) for x in (2, 9)]
def _raiz(q): pega(q, A.dib("r..r\n.rr.\n..r.\n.r..", dict(r=(134, 96, 70)), 3), 2, 2)
casillas('t_pinar', (96, 68, 62), (70, 156, 104), (112, 104, 130), (150, 100, 64), (190, 150, 110), [ad(_helecho), ad(_setitas), ad(_luciernagas)], _raiz, 5)
def _cristal(f): f.pol([(3, 16), (5, 6), (8, 16)], (120, 214, 232), N); f.pol([(7, 16), (11, 2), (14, 16)], (170, 236, 246), N); f.pol([(11, 3), (13, 16), (11, 16)], (84, 170, 206))
def _piedras(f): [f.el(x, y, r, r * .7, tri((110, 112, 150)), N) for x, y, r in ((4, 13, 3), (11, 13, 3.6))]
def _gotas(f): [f.el(x, y, 1, 1.6, (150, 214, 240)) for x, y in ((4, 3), (12, 8))]
def _sal(q): pega(q, A.dib(".w.\nwWw\n.w.", dict(w=(170, 220, 240), W=BL), 2), 5, 4)
casillas('t_cueva', (74, 78, 122), (150, 190, 220), (104, 110, 160), (130, 100, 90), (170, 220, 240), [ad(_cristal), ad(_piedras), ad(_gotas)], _sal, 7)
def _vela(f): f.caja(6, 9, 4, 7, (240, 230, 210)); f.el(8, 5.6, 2, 3.2, (255, 190, 70)); f.el(8, 6.4, 1, 1.8, BL); f.borde()
def _cuerda(f): f.el(8, 11, 6, 4, tri((206, 170, 110)), N); f.el(8, 10, 3, 1.8, (110, 80, 60))
def _ventana(f): f.caja(3, 1, 10, 14, N); f.caja(4, 2, 8, 12, (60, 90, 160)); f.caja(7, 2, 1, 12, N); f.caja(4, 7, 8, 1, N); f._p(9, 4, BL); f._p(5, 10, BL)
def _ladr(q): pass
casillas('t_faro', (126, 118, 140), (206, 196, 206), (176, 84, 84), (150, 100, 64), (200, 206, 224), [ad(_vela), ad(_cuerda), ad(_ventana)], _ladr, 9)
# ---------------------------------------------------------------- los fondos
def cielo(w, h, c0, c1, n=14, hasta=None):                 # de un color a otro, con las franjas mezcladas a cuadritos
    hasta = hasta or h; a = lienzo(w, h)
    for y in range(h):
        k = min(1, y / hasta) * n
        for x in range(w): q = int(k) + (1 if (k - int(k)) > ((x % 2) * 2 + (x + y) % 2 + .5) / 4 else 0); a[y][x] = mez(c0, c1, min(1, q / n))
    return a
def onda(x, w, base, amp, fs, s): r = random.Random(s); return base + sum(m * math.sin(2 * math.pi * f * x / w + r.random() * 7) for m, f in zip(amp, fs))
def loma(a, w, base, amp, fs, s, c, luz=None, alto=4):
    r = random.Random(s); fase = [r.random() * 7 for _ in fs]
    for x in range(w):
        h = int(base + sum(m * math.sin(2 * math.pi * f * x / w + p) for m, f, p in zip(amp, fs, fase)))
        for y in range(max(0, h), len(a)): a[y][x] = luz if luz and y < h + alto else c
def nubes(a, w, n, y0, y1, s, c, som):
    r = random.Random(s)
    for i in range(n):
        cx, cy, t = i * w // n + r.randrange(24), r.randrange(y0, y1), r.uniform(.7, 1.25)
        for q in range(-3, 4):
            ox, z = q * 11 * t, (13 - abs(q) * 2.6) * t
            for y in range(int(-z), int(z)):
                for x in range(int(-z), int(z) + 1):
                    if x * x + y * y < z * z and y < 5 and 0 <= cy + y < len(a): X = int(cx + ox + x) % w; a[cy + y][X] = som if y > 0 or (x + y * 2 > z * 1.1) else c if a[cy + y][X] != c else c
def mar(a, w, y0, c, luz, s, alto=None):
    r = random.Random(s)
    for y in range(y0, len(a) if alto is None else y0 + alto):
        for x in range(w): a[y][x] = mez(c, luz, max(0, .35 - (y - y0) / 160))
    for _ in range(w // 3):
        y = r.randrange(y0 + 1, len(a) if alto is None else y0 + alto); x, l = r.randrange(w), r.randrange(4, 8 + (y - y0) // 3)
        for i in range(l): a[y][(x + i) % w] = luz
def poner(a, f, x, y):                                     # encima, dando la vuelta por los lados
    w = len(a[0]); p = f.p if isinstance(f, F) else f
    for j, q in enumerate(p):
        for i, c in enumerate(q):
            if c and 0 <= y + j < len(a): a[y + j][(x + i) % w] = c
def torre(f, x, y, e, luz, t=((236, 232, 240), (250, 250, 255), (176, 172, 200)), r=((198, 66, 74), (226, 108, 104), (142, 44, 66)), b=N):   # el faro; y: el pie
    h = 120 * e; w0, w1 = 17 * e, 10 * e
    f.pol([(x - w0, y), (x - w1, y - h), (x + w1, y - h), (x + w0, y)], t[0], b)
    for yy in range(int(y - h), int(y)):
        k = (yy - (y - h)) / h; w = w1 + (w0 - w1) * k; c = r if int(k * 7) % 2 else t
        for xx in range(int(x - w), int(x + w) + 1): u = (xx - x) / w; f._p(xx, yy, c[1] if u < -.45 else c[2] if u > .4 else c[0])
    f.pol([(x - w1 - 5 * e, y - h), (x + w1 + 5 * e, y - h), (x + w1 + 3 * e, y - h + 5 * e), (x - w1 - 3 * e, y - h + 5 * e)], (90, 92, 124), b)
    f.caja(int(x - 7 * e), int(y - h - 17 * e), int(14 * e), int(17 * e), (255, 236, 150) if luz else (52, 58, 92)); f.pol([(x - 10 * e, y - h - 17 * e), (x, y - h - 29 * e), (x + 10 * e, y - h - 17 * e)], r[0], b)
    if luz: f.el(x, y - h - 8 * e, 5 * e, 6 * e, BL)
    for i in range(3): f.caja(int(x - 7 * e + i * 6.4 * e), int(y - h - 17 * e), max(1, int(e)), int(17 * e), (70, 72, 104))
    f.caja(int(x - 4 * e), int(y - 14 * e), int(8 * e), int(14 * e), (96, 62, 48))
    for k in (.3, .58): f.caja(int(x - 2 * e), int(y - h * k - 8 * e), int(5 * e), int(8 * e), (60, 70, 120))
    return f
def rocas(f, x, y, w, c, s):
    r = random.Random(s); pt = [(x - w, y + 99)] + [(x - w + i * w / 5, y + r.randrange(-3, 8) + abs(i - 5) ** 2 * 1.2) for i in range(11)] + [(x + w, y + 99)]; f.pol(pt, c[0], N); f.pol([(a, b + 1) for a, b in pt[1:6]] + [(x, y + 24), (x - w * .7, y + 99), (x - w, y + 99)], c[1], None, 1)
def f_playa():
    a = cielo(512, 224, (88, 176, 236), (252, 236, 206), 14, 170); nubes(a, 512, 5, 26, 70, 2, BL, (222, 236, 248)); mar(a, 512, 138, (56, 148, 190), (198, 236, 240), 3); f = F(130, 150); rocas(f, 65, 132, 52, ((104, 112, 140), (140, 150, 174), 0), 4); torre(f, 65, 134, .72, 0); poner(a, f, 330, 8)
    for y in range(152, 224):                              # el agua, por delante de las rocas
        for x in range(330, 462): a[y][x] = a[y][x - 200]
    loma(a, 512, 196, (6, 3), (2, 5), 6, (240, 212, 156), (252, 236, 190), 5); return a
png(T + 'graficos/f_playa.png', f_playa())
def pino(h, c): f = F(int(h * .7), h + 4); m = h * .35; f.palo(m, h * .7, m, h + 3, 2 + h / 60, 3 + h / 50, (52, 38, 50)); [f.pol([(m - (m * .4 + i * m * .19), h * (.36 + i * .18)), (m, h * (i * .16)), (m + (m * .4 + i * m * .19), h * (.36 + i * .18))], c[0]) for i in (3, 2, 1, 0)]; [f.pol([(m - (m * .4 + i * m * .19), h * (.36 + i * .18)), (m, h * (i * .16)), (m - m * .1, h * (.36 + i * .18))], c[1]) for i in (3, 2, 1, 0)]; return f
def f_pinar():
    a = cielo(512, 224, (62, 58, 122), (250, 164, 118), 14, 180); r = random.Random(8)
    for y in range(-22, 23):
        for x in range(-22, 23):
            if x * x + y * y < 484: a[118 + y][150 + x] = (255, 226, 160)
    loma(a, 512, 134, (12, 6), (2, 5), 3, (146, 92, 128), (176, 112, 134), 3)
    for i in range(22): h = r.randrange(50, 84); poner(a, pino(h, ((92, 66, 118), (108, 76, 126))), i * 23 + r.randrange(10), 178 - h)
    loma(a, 512, 174, (5, 3), (3, 7), 5, (92, 66, 118))
    for i in range(12): h = r.randrange(96, 146); poner(a, pino(h, ((44, 60, 88), (58, 80, 102))), i * 42 + r.randrange(16), 216 - h)
    loma(a, 512, 208, (3, 2), (2, 7), 7, (36, 48, 76), (50, 68, 92), 3); return a
png(T + 'graficos/f_pinar.png', f_pinar())
def f_cueva():
    a = lienzo(512, 224); r = random.Random(14)
    for y in range(224):
        for x in range(512): q = math.sin(2 * math.pi * x / 512 * 3 + 2 * math.sin(2 * math.pi * y / 224)) + math.sin(2 * math.pi * y / 224 * 2 + 2 * math.sin(2 * math.pi * x / 512 * 2)); a[y][x] = (34, 40, 78) if q > .9 else (28, 32, 66) if q > -.2 else (22, 26, 54)
    for i in range(18):
        x0, l, q = i * 28 + r.randrange(14), r.randrange(24, 76), r.randrange(8, 15)
        for y in range(l):
            z = int(q * (1 - y / l) ** 1.3)
            for x in range(-z, z + 1): a[y][(x0 + x) % 512] = (92, 104, 158) if x < -z * .4 else (66, 76, 126) if x < z * .5 else (50, 58, 102)
        l = r.randrange(16, 60)
        for y in range(l):
            z = int(q * (1 - y / l) ** 1.3)
            for x in range(-z, z + 1): a[223 - y][(x0 + 13 + x) % 512] = (76, 86, 138) if x < -z * .4 else (54, 62, 108) if x < z * .5 else (42, 48, 88)
    for _ in range(26): x, y, z = r.randrange(512), r.randrange(70, 170), r.choice((1, 1, 2)); [a.__getitem__(y + j).__setitem__((x + i) % 512, (150, 220, 240) if abs(i) + abs(j) < z else (92, 150, 200)) for i in range(-z, z + 1) for j in range(-z, z + 1) if abs(i) + abs(j) <= z]
    return a
png(T + 'graficos/f_cueva.png', f_cueva())
def f_faro():                                              # por dentro: la pared, con ventanas a la noche
    a = lienzo(512, 224); r = random.Random(21); T0 = [[r.random() for _ in range(17)] for _ in range(14)]
    for y in range(224):
        for x in range(512):
            f, d = y // 16, (x + (y // 16 % 2) * 16); j = y % 16 == 15 or d % 32 == 31; k = T0[f][d // 32 % 16]; c = (74, 62, 96) if k < .6 else (84, 70, 104) if k < .85 else (66, 54, 88); a[y][x] = (48, 40, 70) if j else mez(c, (130, 116, 150), .25) if y % 16 == 0 or d % 32 == 0 else c
    for i in range(4):
        x0, y0 = 40 + i * 128, 40 + (i % 2) * 64
        for y in range(-4, 84):
            for x in range(-4, 52):
                X, Y = x - 23.5, y - 24; de = lambda m: (Y > 0 and abs(X) < 24 + m and y < 76 + m) or (Y <= 0 and X * X + Y * Y < (24 + m) ** 2)
                if de(0): a[y0 + y][x0 + x] = mez((24, 30, 78), (70, 90, 160), y / 84) if (x * 7 + y * 13) % 211 else (220, 230, 255)
                elif de(4): a[y0 + y][x0 + x] = (128, 114, 146) if x < 24 else (100, 88, 122)
        for y in range(0, 76):
            for x in (23, 24):
                if a[y0 + y][x0 + x][2] > 60: a[y0 + y][x0 + x] = (60, 50, 84)
        for x in range(0, 48): a[y0 + 38][x0 + x] = (60, 50, 84)
    return a
png(T + 'graficos/f_faro.png', f_faro())
def noche(w, c1=(66, 92, 160)):
    a = cielo(w, 224, (14, 16, 52), c1, 12, 170); r = random.Random(31)
    for _ in range(w // 5): a[r.randrange(140)][r.randrange(w)] = r.choice(((255, 255, 255), (170, 190, 240), (120, 140, 200)))
    return a
def f_noche():
    a = noche(512); f = F(60, 60); f.el(30, 30, 22, 22, ((236, 236, 214), (252, 252, 240), (196, 200, 200))); f.el(22, 24, 4, 3, (212, 214, 200)); f.el(36, 36, 5, 4, (206, 208, 196)); poner(a, f, 90, 20); nubes(a, 512, 4, 96, 122, 6, (96, 116, 180), (74, 92, 154)); mar(a, 512, 150, (26, 44, 100), (120, 150, 206), 9)
    for y in range(152, 224):
        for x in range(-14 - (y - 150) // 6, 15 + (y - 150) // 6):
            if (x * 5 + y * 11) % 7 < 3: a[y][120 + x] = (212, 220, 224)
    return a
png(T + 'graficos/f_noche.png', f_noche())
# ---------------------------------------------------------------- las laminas de la historia (336x224)
def lamina(que):
    w = 336
    if que == 'alba': a = cielo(w, 224, (96, 130, 206), (255, 206, 150), 14, 160); nubes(a, w, 4, 30, 74, 5, (255, 240, 226), (250, 200, 176)); mar(a, w, 150, (92, 120, 178), (255, 220, 180), 4)
    else: a = noche(w, (58, 80, 146) if que != 'oscuro' else (34, 44, 92)); mar(a, w, 150, (22, 38, 88), (100, 130, 190) if que != 'oscuro' else (54, 70, 120), 4)
    q = F(w, 224); q.p = a; x, y = 236, 150; ly = y - 120 * .95 - 8
    if que in ('luz', 'alba'):                             # el rayo de luz
        for yy in range(224):
            for xx in range(w):
                dx, dy = xx - x, yy - ly; k = abs(dy - dx * -.08) / (abs(dx) + 1)
                if k < .16 and yy < 150 and abs(dx) > 8: a[yy][xx] = mez(a[yy][xx], (255, 240, 170), .5 if k < .09 else .28)
    rocas(q, x, y - 4, 74, ((58, 62, 98), (82, 90, 130), 0) if que != 'alba' else ((112, 98, 126), (160, 134, 148), 0), 12)
    osc = que == 'oscuro'; torre(q, x, y, .95, que in ('luz', 'alba'), ((120, 124, 170), (150, 156, 200), (84, 86, 134)) if osc else ((226, 222, 236), (250, 250, 255), (170, 166, 200)), ((104, 48, 86), (130, 66, 102), (74, 34, 72)) if osc else ((198, 66, 74), (226, 108, 104), (142, 44, 66)))
    ty = (46, 44, 80) if que != 'alba' else (150, 124, 112); q.pol([(0, 224), (0, 178), (50, 172), (110, 182), (150, 200), (168, 224)], ty, N); q.pol([(0, 180), (50, 174), (110, 184), (100, 188), (50, 180), (0, 186)], mez(ty, BL, .2), None, 1)
    c = F(70, 60); pa = (200, 180, 170) if que == 'alba' else (92, 88, 130); c.caja(8, 24, 46, 32, N); c.caja(9, 25, 44, 31, pa); c.pol([(2, 25), (14, 6), (48, 6), (60, 25)], (130, 62, 74) if not osc else (72, 40, 70), N); c.caja(38, 2, 7, 12, N); c.caja(39, 3, 5, 10, pa); c.caja(26, 36, 11, 20, (90, 60, 60)); [(c.caja(xx, 34, 8, 9, N), c.caja(xx + 1, 35, 6, 7, (255, 214, 110) if que != 'alba' else (120, 160, 200))) for xx in (13, 42)]; poner(a, c, 18, 122)
    if que == 'robo':                                      # quien se lleva la luz
        m = tenazon(0, 6, 1); poner(a, m, 100, 118)
    if que == 'alba':
        n = nino(NORA, dict(cara='-', b1=(20, 10))); t = nino(TEO, dict(b1=(20, 10))); poner(a, n, 92, 138); poner(a, t, 118, 142); poner(a, abuela(0), 64, 134)
    return a
for q in ('luz', 'robo', 'oscuro', 'alba'): png(T + 'graficos/l_%s.png' % q, reduce(lamina(q), 44 if q == 'alba' else 64, (N, BL)))
# ---------------------------------------------------------------- las canciones
_ = None; C = A.cancion; os.makedirs(os.path.join(A.D, T + 'sonido'), exist_ok=True)
C(T + 'sonido/portada.txt', 'La luz del mar', 8, (45, 'm'), [[0, 5, 2, 6], [3, 6, 0, 4]],
  [[(4, 6), (7, 6), (6, 4), (5, 8), (4, 4), (2, 4), (2, 6), (4, 6), (3, 4), (1, 12), (_, 4)], [(3, 4), (5, 4), (7, 6), (6, 2), (6, 4), (4, 4), (1, 6), (_, 2), (2, 4), (4, 4), (7, 6), (5, 2), (4, 14), (_, 2)]], ('b.......c.......', 'x...x...x...x.x.'), 'A B', 'campana', '1.......5.......', [0, 1, 2, 4, 2, 1])
C(T + 'sonido/playa.txt', 'Arena y sal', 6, (43, 'M'), [[0, 0, 3, 4], [5, 3, 0, 4]],
  [[(4, 2), (4, 2), (5, 2), (4, 4), (2, 2), (4, 4), (7, 6), (5, 2), (4, 4), (_, 4), (5, 2), (5, 2), (7, 2), (5, 4), (3, 2), (5, 4), (4, 6), (3, 2), (1, 6), (_, 2)], [(7, 4), (7, 2), (9, 4), (7, 2), (5, 4), (5, 4), (5, 2), (7, 4), (5, 2), (3, 4), (4, 2), (5, 2), (4, 4), (2, 4), (4, 4), (1, 4), (3, 4), (4, 6), (_, 2)]],
  ('b..bc...b.b.c..c', 'x.xox.xox.xox.xo'), 'A A B', 'silbato', '1..1..5.1..1..8.', [0, 2, 1, 2])
C(T + 'sonido/pinar.txt', 'Entre los pinos', 7, (50, 'm'), [[0, 3, 0, 6], [5, 2, 3, 4]],
  [[(0, 3), (2, 3), (4, 2), (7, 6), (6, 2), (5, 3), (3, 3), (5, 2), (7, 8), (4, 3), (2, 3), (4, 2), (7, 4), (9, 4), (8, 6), (6, 2), (6, 6), (_, 2)], [(9, 4), (7, 4), (5, 6), (7, 2), (6, 4), (4, 4), (2, 6), (4, 2), (5, 3), (7, 3), (5, 2), (3, 6), (2, 2), (1, 6), (4, 2), (6, 6), (_, 2)]],
  ('b...c.b.b...c...', 'x.x.x.x.x.x.x.xx'), 'A A B', 'piano', '1..5..1.8..5..1.', [0, 1, 2, 3, 2, 1])
C(T + 'sonido/cueva.txt', 'La cueva de sal', 9, (40, 'm'), [[0, 5, 0, 4], [3, 0, 5, 4]],
  [[(7, 6), (4, 2), (2, 8), (5, 6), (4, 2), (0, 8), (2, 4), (4, 4), (7, 4), (9, 4), (8, 12), (_, 4)], [(5, 6), (7, 2), (3, 8), (4, 6), (2, 2), (0, 8), (5, 4), (4, 4), (2, 4), (0, 4), (1, 12), (_, 4)]], ('b.......c.......', 'x.....o.x...o...'), 'A B', 'campana', '1.....5.........', [0, 1, 2, 4])
C(T + 'sonido/faro.txt', 'Escalera arriba', 6, (47, 'm'), [[0, 6, 5, 4], [3, 4, 0, 0]],
  [[(0, 2), (2, 2), (4, 2), (7, 2), (4, 4), (2, 4), (1, 2), (3, 2), (6, 2), (8, 2), (6, 4), (3, 4), (0, 2), (2, 2), (5, 2), (7, 2), (9, 4), (7, 4), (8, 8), (6, 4), (4, 4)], [(10, 4), (9, 2), (7, 2), (5, 4), (3, 4), (8, 4), (6, 2), (4, 2), (3, 4), (1, 4), (7, 6), (4, 2), (2, 4), (4, 4), (7, 12), (_, 4)]],
  ('b..bc..bb..bc.cc', 'xoxoxoxoxoxoxoxo'), 'A A B', 'metal', '1.1.8.1.1.1.5.8.', [0, 1, 2, 3])
C(T + 'sonido/tenazon.txt', 'Tenazon', 5, (40, 'm'), [[0, 0, 1, 1], [5, 6, 1, 4]],
  [[(0, 3), (0, 3), (4, 2), (3, 2), (2, 2), (1, 2), (0, 2), (0, 3), (0, 3), (5, 2), (4, 4), (2, 4), (1, 3), (1, 3), (5, 2), (4, 2), (3, 2), (2, 2), (1, 2), (1, 3), (1, 3), (6, 2), (5, 8)], [(7, 4), (5, 2), (7, 2), (9, 4), (7, 4), (8, 4), (6, 2), (8, 2), (10, 4), (8, 4), (5, 3), (3, 3), (1, 2), (3, 4), (5, 4), (4, 6), (6, 2), (8, 6), (_, 2)]],
  ('b.bbc.b.b.bbc.cc', 'xoxoxoxoxoxoxoxo'), 'A A B', 'metal', '1.11.1.81.11.5.8', [0, 2, 1, 3, 2, 4])
C(T + 'sonido/amanecer.txt', 'Amanece', 8, (43, 'M'), [[0, 3, 4, 0], [5, 3, 4, 0]],
  [[(2, 4), (4, 4), (7, 8), (5, 4), (7, 4), (9, 8), (8, 6), (7, 2), (5, 4), (4, 4), (4, 12), (_, 4)], [(9, 6), (7, 2), (5, 4), (7, 4), (7, 6), (5, 2), (3, 8), (4, 4), (5, 4), (6, 4), (8, 4), (7, 14), (_, 2)]], ('b...c...b...c.c.', 'x.x.x.x.x.x.x.x.'), 'A B', 'piano', '1...5...8...5...', [0, 1, 2, 1])
esc = lambda r, t: (os.makedirs(os.path.dirname(os.path.join(A.D, T + r)), exist_ok=True), open(os.path.join(A.D, T + r), 'w', encoding='utf-8').write(t))
az_ = A.tono; A.wav(T + 'sonido/bombo.wav', az_(.16, lambda t, k: (50 + 130 * math.exp(-t * 32), (1 - k) ** 1.5 * .98, 0))); A.wav(T + 'sonido/caja.wav', az_(.15, lambda t, k: (190 - 40 * k, (1 - k) ** 2.2 * .9, .72)))
A.wav(T + 'sonido/plato.wav', A.pasa(az_(.05, lambda t, k: (6000, (1 - k) ** 2 * .8, 1)), .6)); A.wav(T + 'sonido/estallido.wav', [min(1, max(-1, 2.6 * x)) for x in A.pasb(az_(.55, lambda t, k: (60, (1 - k) ** 1.6 * .95, .95)), .22)])
A.wav(T + 'sonido/ola.wav', A.pasb(az_(.9, lambda t, k: (90, math.sin(math.pi * k) ** 2 * .8, 1)), .16))
esc('sonido/instrumentos.txt', A.INS + 'voz ola: sonido/ola.wav\n')
esc('sonido/efectos.txt', A.EFE % """salto: ssg largo vol 13 desliza 6 g4*12
concha: fm campana vol 14 g5*4 c6*16
chispa: ssg soplido vol 13 c5*10
golpe: ssg golpe vol 15 desliza -20 c4*12
herido: ssg temblor vol 15 desliza -9 a4*22
muere: ssg temblor vol 15 c5*6 a4*6 f4*6 d4*16
estallido: voz estallido vol 15
vida: fm campana vol 15 c5*5 e5*5 g5*5 c6*20
llave: fm campana vol 15 e5*5 a5*5 e6*20
puerta: fm bajo vol 15 c3*8 g3*14
farol: fm campana vol 15 g4*5 d5*5 g5*18
muelle: ssg largo vol 14 desliza 14 c4*18
madera: ssg golpe vol 15 desliza -12 g3*14
meta: fm metal vol 15 c5*7 e5*7 g5*7 c6*30
ola: voz ola vol 12
""")
# ---------------------------------------------------------------- quien es quien
def quien(n, t): esc('personajes/%s.txt' % n, t.strip('\n') + '\n')
NINO = """
imagen: graficos/%s.png
cuadro: 48x48
comportamiento: jugador
velocidad: 2
salto: 6
vida: 4
dispara: chispa
cadencia: 14
cuerpo: 17 17 14 31
golpe: 32 24 8 8
pisa: si
suena salta: salto
suena ataca: chispa
suena herido: herido
suena muere: muere
anim quieto: 0*70 1*20 0*40 1*20 2*6
anim anda: 3*5 4*5 5*5 6*5 7*5 8*5
anim salta: 9*8
anim cae: 10*8
anim ataca: 11*6 12*5
anim herido: 13*10
anim muere: 13*20 14*60 una
"""
quien('nora', NINO % 'nora'); quien('teo', NINO % 'teo')
quien('chispa', "imagen: graficos/chispa.png\ncuadro: 16x16\ncomportamiento: bala\nvelocidad: 4\ndano: 1\ncuerpo: 3 3 10 10\nanim quieto: 0*4 1*4")
quien('rayo', "imagen: graficos/rayo.png\ncuadro: 16x16\ncomportamiento: bala\nvelocidad: 6\ndano: 2\ncuerpo: 1 3 14 10\nanim quieto: 0*3 1*3")
quien('tinta', "imagen: graficos/tinta.png\ncuadro: 16x16\ncomportamiento: bala\nvelocidad: 1.75\ndano: 1\ncuerpo: 4 4 8 8\nanim quieto: 0*6 1*6")
quien('cangrejo', "imagen: graficos/cangrejo.png\ncuadro: 48x32\ncomportamiento: patrulla\nvelocidad: 0.5\nvida: 1\npuntos: 100\ncuerpo: 10 12 28 20\nsuena muere: golpe\nanim quieto: 0*30\nanim anda: 0*8 1*8 2*8 3*8\nanim muere: 2*20")
quien('gaviota', "imagen: graficos/gaviota.png\ncuadro: 48x32\ncomportamiento: volador\nvelocidad: 1.25\nsalto: 1.25\nvida: 1\npuntos: 200\ncuerpo: 9 9 30 14\nsuena muere: golpe\nanim quieto: 0*8\nanim anda: 0*7 1*7 2*7 3*7\nanim muere: 1*20")
quien('pulpo', "imagen: graficos/pulpo.png\ncuadro: 32x32\ncomportamiento: torreta\nvida: 2\npuntos: 300\ndispara: tinta\ncadencia: 110\ncuerpo: 5 5 22 27\ngolpe: 8 12 16 8\nsuena ataca: chispa\nsuena herido: golpe\nsuena muere: estallido\nanim quieto: 0*24 1*24\nanim ataca: 3*24\nanim muere: 1*20")
quien('medusa', "imagen: graficos/medusa.png\ncuadro: 32x32\ncomportamiento: propio 0\nvelocidad: 1.25\nsalto: 1.5\nvuela: si\nvida: 2\npuntos: 400\ndispara: tinta\ncuerpo: 6 5 20 20\ngolpe: 8 10 16 8\nsuena ataca: chispa\nsuena herido: golpe\nsuena muere: estallido\nanim quieto: 0*10 1*10 2*10 3*10\nanim muere: 1*20")
quien('seta', "imagen: graficos/seta.png\ncuadro: 32x32\ncomportamiento: saltador\nvelocidad: 0.75\nsalto: 4\ncadencia: 40\nvida: 1\npuntos: 200\ncuerpo: 4 6 24 26\nsuena muere: golpe\nanim quieto: 0*30\nanim anda: 0*14 1*6\nanim salta: 2*8\nanim muere: 1*20")
quien('polilla', "imagen: graficos/polilla.png\ncuadro: 32x32\ncomportamiento: persigue\nvelocidad: 0.75\nvuela: si\nvida: 1\npuntos: 200\ncuerpo: 8 6 16 18\nsuena muere: golpe\nanim quieto: 0*5 1*5 2*5 3*5\nanim anda: 0*4 1*4 2*4 3*4\nanim muere: 2*20")
quien('murcielago', "imagen: graficos/murcielago.png\ncuadro: 32x32\ncomportamiento: volador\nvelocidad: 1.5\nsalto: 1.5\nvida: 1\npuntos: 200\ncuerpo: 8 6 16 16\nsuena muere: golpe\nanim quieto: 0*6 1*6 2*6 1*6\nanim anda: 0*5 1*5 2*5 1*5\nanim muere: 2*20")
quien('sombra', "imagen: graficos/sombra.png\ncuadro: 32x48\ncomportamiento: persigue\nvelocidad: 0.5\nvuela: si\nvida: 1\npuntos: 400\ncuerpo: 6 8 20 32\nsuena herido: golpe\nsuena muere: estallido\nanim quieto: 0*12 1*12 2*12 3*12\nanim anda: 0*7 1*7 2*7 3*7\nanim muere: 1*20")
quien('carambano', "imagen: graficos/carambano.png\ncuadro: 16x32\ncomportamiento: caida\nvida: 1\npuntos: 50\ncuerpo: 3 2 10 28\nsuena muere: golpe\nanim quieto: 0*30\nanim muere: 1*20")
quien('tenazon', "imagen: graficos/tenazon.png\ncuadro: 128x96\ncomportamiento: jefe\nvelocidad: 0.5\nsalto: 4\nvida: 28\npuntos: 10000\ndispara: tinta\nataque: abanico\ncadencia: 120\ncuerpo: 20 26 88 68\ngolpe: 92 40 16 8\nsuena ataca: estallido\nsuena herido: golpe\nsuena muere: estallido\nanim quieto: 0*20 1*20\nanim anda: 0*10 1*10\nanim ataca: 2*20 3*14\nanim muere: 2*8 3*8")
COSA = "imagen: graficos/%s.png\ncuadro: %s\ncomportamiento: %s\n"
quien('concha', COSA % ('concha', '16x16', 'premio') + "puntos: 50\nsuena muere: concha\nanim quieto: 0*10 1*6 2*6 3*6"); quien('corazon', COSA % ('corazon', '16x16', 'cura') + "puntos: 100\nsuena muere: vida\nanim quieto: 0*14 1*14")
quien('vida', COSA % ('vida', '32x32', 'vida') + "puntos: 1000\nsuena muere: vida\nanim quieto: 0*30"); quien('lente', COSA % ('lente', '32x32', 'arma') + "dispara: rayo\npuntos: 500\nsuena muere: llave\nanim quieto: 0*20 1*20")
quien('llave', COSA % ('llave', '32x32', 'llave') + "puntos: 500\nsuena muere: llave\nanim quieto: 0*16 1*16"); quien('puerta', COSA % ('puerta', '32x64', 'puerta') + "cuerpo: 6 0 20 64\nsuena muere: puerta\nanim quieto: 0*30")
quien('farolillo', COSA % ('farolillo', '32x48', 'control') + "cuerpo: 4 0 24 48\nsuena muere: farol\nanim quieto: 0*30\nanim otra: 1*8 2*8"); quien('muelle', COSA % ('muelle', '32x32', 'muelle') + "salto: 9\ncuerpo: 3 6 26 12\nsuena salta: muelle\nanim quieto: 0*30\nanim ataca: 1*4 2*8 0*4")
quien('tabla', COSA % ('tabla', '48x16', 'plataforma') + "velocidad: 1\nrecorrido: 80\ncuerpo: 0 1 48 9\nanim quieto: 0*30"); quien('montacargas', COSA % ('tabla', '48x16', 'plataforma') + "velocidad: 1\nrecorrido: 96\nvertical: si\ncuerpo: 0 1 48 9\nanim quieto: 0*30")
for n, q in (('barril', 'concha'), ('barril_vida', 'corazon')): quien(n, COSA % ('barril', '32x32', 'caja') + "vida: 1\nsuelta: %s\npuntos: 20\ncuerpo: 3 1 26 31\nsuena muere: madera\nanim quieto: 0*30\nanim muere: 1*16" % q)
quien('farol', COSA % ('farol', '48x64', 'meta') + "puntos: 1000\ncuerpo: 14 6 20 58\nsuena muere: meta\nanim quieto: 0*10 1*8 2*10 3*8")
quien('abuela', COSA % ('abuela', '48x48', 'decorado') + "dice: abuela\nanim quieto: 0*30 1*20"); quien('cartel', COSA % ('cartel', '32x32', 'decorado') + "dice: cartel\nanim quieto: 0*30"); quien('cartel_llave', COSA % ('cartel', '32x32', 'decorado') + "dice: aviso\nanim quieto: 0*30")
# ---------------------------------------------------------------- los niveles
TIP = 'tipos: 1-5=solido 6=tablon 7=pincho 10-13=solido\n'
class Niv(A.Nivel):
    def __init__(s, w, h, tit, en, ca, fo, mu, vel, mas=''): super().__init__(w, h, 'titulo: %s\ntitulo en: %s\ncasillas: graficos/%s.png\nfondo: graficos/%s.png\nfondo_velocidad: %s\nmusica: %s\n%s' % (tit, en, ca, fo, vel, mu, mas) + TIP); s.r = random.Random(w * 7 + h)
    def suelo(s, x, w, y=12):                               # un trozo de suelo hasta abajo, con sus orillas
        s.caja(x, y, w, 1, 1); s.caja(x, y + 1, w, s.h - y - 1, 2)
        for j in range(y + 1, s.h):
            for i in range(x, x + w):
                if s.r.random() < .07 and x < i < x + w - 1: s.m[j][i] = 10
            if x > 0: s.m[j][x] = 11
            if x + w < s.w: s.m[j][x + w - 1] = 12
        if x > 0: s.m[y][x] = 3
        if x + w < s.w: s.m[y][x + w - 1] = 4
    def bloque(s, x, y, w, h): s.caja(x, y, w, h, 5)
    def tabl(s, x, y, w): s.caja(x, y, w, 1, 6)
    def ad(s, *l):
        for n, y, xs in l:
            for x in xs:
                if not s.m[y][x]: s.m[y][x] = n
    def p(s, n, x, y, alto): s.pon(n, x * 16, y * 16 - alto)  # con los pies en lo alto de la fila y
    def conchas(s, *l):
        for x, y, k in l:
            for i in range(k): s.pon('concha', (x + i) * 16, y * 16)
n = Niv(150, 14, 'La playa', 'The beach', 't_playa', 'f_playa', 'playa', '0.25', 'escena: inicio2\nondas: 2 140\n')
for x, w in ((0, 34), (37, 22), (62, 14), (80, 25), (108, 42)): n.suelo(x, w)
n.caja(34, 13, 3, 1, 7); n.caja(59, 13, 3, 1, 7); n.caja(76, 13, 4, 1, 7); n.caja(105, 13, 3, 1, 7)
n.bloque(20, 10, 3, 2); n.bloque(48, 10, 2, 2); n.bloque(50, 8, 3, 4); n.bloque(92, 9, 4, 3); n.bloque(120, 10, 3, 2); n.bloque(123, 8, 3, 4)
for x, y, w in ((26, 8, 4), (41, 9, 4), (65, 9, 4), (71, 7, 4), (84, 9, 3), (98, 7, 5), (112, 9, 4), (129, 8, 5)): n.tabl(x, y, w)
n.caja(87, 11, 2, 1, 7)
n.ad((8, 11, (2, 15, 31, 39, 57, 63, 82, 103, 110, 133, 148)), (9, 11, (9, 45, 68, 100, 117, 137)), (14, 11, (6, 25, 54, 73, 90, 128, 141)))
n.p('nora', 2, 12, 48); n.p('abuela', 6, 12, 48); n.p('cartel', 12, 12, 32)
for x in (16, 18): n.p('barril', x, 12, 32)
n.p('barril_vida', 55, 12, 32); n.p('barril', 114, 12, 32); n.p('barril', 116, 12, 32); n.p('barril', 115, 10, 32)
for x in (29, 43, 66, 84, 100, 117, 131, 138): n.p('cangrejo', x, 12, 32)
for x, y in ((40, 90), (58, 70), (78, 86), (106, 74), (126, 60)): n.pon('gaviota', x * 16, y)
n.p('pulpo', 52, 8, 32); n.p('pulpo', 94, 9, 32); n.p('pulpo', 125, 8, 32); n.p('farolillo', 81, 12, 48)
n.conchas((8, 9, 3), (26, 7, 4), (34, 8, 3), (41, 8, 4), (59, 8, 3), (65, 8, 4), (71, 6, 4), (77, 6, 2), (98, 6, 5), (105, 8, 3), (129, 7, 5), (134, 10, 3)); n.p('farol', 144, 12, 64); n.guarda(T + 'niveles/playa.txt')
n = Niv(150, 22, 'El pinar', 'The pine wood', 't_pinar', 'f_pinar', 'pinar', '0.5')
for x, w, y in ((0, 24, 20), (24, 12, 18), (40, 20, 20), (68, 14, 20), (82, 8, 17), (94, 18, 20), (124, 26, 20)): n.suelo(x, w, y)
n.caja(36, 21, 4, 1, 7); n.caja(60, 21, 8, 1, 7); n.caja(90, 21, 4, 1, 7); n.caja(112, 21, 12, 1, 7)
for x, y, w in ((8, 17, 4), (13, 14, 5), (28, 15, 4), (42, 17, 4), (54, 11, 7), (74, 12, 6), (98, 17, 4), (104, 14, 4), (110, 11, 4), (130, 17, 5), (137, 14, 5)): n.tabl(x, y, w)
n.bloque(104, 18, 2, 2)
n.ad((8, 19, (3, 11, 21, 44, 56, 70, 96, 109, 127, 143)), (9, 19, (6, 17, 48, 79, 101, 134)), (14, 16, (5, 20, 46, 72, 128)), (8, 17, (26, 33)), (9, 16, (84,)))
n.p('nora', 2, 20, 48); n.p('muelle', 50, 20, 32); n.p('muelle', 71, 20, 32); n.pon('tabla', 61 * 16, 18 * 16); n.pon('tabla', 113 * 16, 18 * 16); n.pon('montacargas', 119 * 16, 11 * 16)
for x, y in ((17, 20), (30, 18), (45, 20), (76, 20), (99, 20), (131, 20), (138, 20)): n.p('seta', x, y, 32)
for x, y in ((19, 13), (34, 12), (57, 14), (77, 9), (88, 12), (107, 11), (134, 13)): n.pon('polilla', x * 16, y * 16)
n.p('barril', 20, 20, 32); n.p('barril_vida', 58, 11, 32); n.p('barril', 86, 17, 32); n.p('barril', 126, 20, 32); n.p('farolillo', 69, 20, 48); n.p('farolillo', 124, 20, 48)
n.conchas((8, 16, 4), (13, 13, 5), (28, 14, 4), (36, 16, 4), (51, 13, 2), (54, 9, 3), (62, 15, 5), (74, 11, 5), (90, 14, 4), (98, 16, 4), (104, 13, 4), (110, 10, 4), (114, 15, 5), (130, 16, 5), (137, 13, 5)); n.p('farol', 145, 20, 64); n.guarda(T + 'niveles/pinar.txt')
n = Niv(110, 28, 'La cueva de sal', 'The salt cave', 't_cueva', 'f_cueva', 'cueva', '0.5', 'color: 2 3 7\n')
n.caja(0, 0, 110, 2, 2); n.caja(0, 2, 110, 1, 13); n.caja(0, 0, 1, 28, 2); n.caja(109, 0, 1, 28, 2); n.suelo(0, 110, 25)
n.caja(12, 24, 3, 1, 7); n.bloque(18, 22, 4, 3); n.bloque(22, 19, 4, 6); n.caja(26, 24, 8, 1, 7); n.tabl(28, 20, 3); n.bloque(34, 18, 10, 7); n.caja(34, 2, 10, 7, 2); n.caja(34, 9, 10, 1, 13)
n.bloque(50, 22, 3, 3); n.caja(53, 24, 9, 1, 7); n.tabl(55, 20, 3); n.tabl(59, 17, 3); n.bloque(62, 14, 5, 11)
n.tabl(56, 13, 4); n.tabl(49, 11, 5); n.tabl(68, 20, 4); n.tabl(74, 23, 3)
n.bloque(84, 2, 3, 19); n.bloque(92, 22, 3, 3); n.bloque(95, 19, 5, 6)
n.ad((8, 24, (3, 9, 45, 73, 82, 104)), (9, 24, (6, 48, 78, 90)), (8, 17, (38,)), (9, 17, (41,)), (14, 4, (8, 21, 29, 52, 70, 78, 96)))
n.p('nora', 2, 25, 48); n.p('cartel_llave', 5, 25, 32); n.p('llave', 50, 11, 34); n.p('puerta', 84, 25, 64); n.p('farolillo', 36, 18, 48); n.p('farolillo', 80, 25, 48); n.p('lente', 64, 14, 34)
for x in (16, 47, 71, 77, 91, 103): n.pon('carambano', x * 16, 3 * 16)
for x, y in ((25, 13), (33, 14), (60, 9), (75, 16), (100, 12), (107, 14)): n.pon('murcielago', x * 16, y * 16)
n.pon('medusa', 30 * 16, 15 * 16); n.pon('medusa', 57 * 16, 15 * 16 + 8); n.pon('medusa', 102 * 16, 16 * 16)
for x, y in ((9, 25), (39, 18), (76, 25), (89, 25)): n.p('cangrejo', x, y, 32)
n.p('pulpo', 24, 19, 32); n.p('pulpo', 98, 19, 32); n.p('barril', 42, 18, 32); n.p('barril_vida', 46, 25, 32); n.p('barril', 87, 25, 32); n.p('vida', 105, 10, 32); n.tabl(103, 11, 5); n.tabl(100, 15, 3)
n.conchas((12, 21, 3), (18, 20, 3), (28, 18, 3), (36, 15, 5), (55, 18, 3), (56, 11, 4), (68, 18, 4), (74, 21, 3), (95, 17, 3), (103, 9, 2)); n.p('farol', 105, 25, 64); n.guarda(T + 'niveles/cueva.txt')
W = 20; H = 67; n = Niv(W, H, 'El faro', 'The lighthouse', 't_faro', 'f_faro', 'faro', '0.5', 'color: 3 2 6\n')
n.caja(0, 0, 1, H, 5); n.caja(W - 1, 0, 1, H, 5); n.caja(1, H - 2, W - 2, 1, 1); n.caja(1, H - 1, W - 2, 1, 2); n.caja(1, 0, W - 2, 1, 5)
def piso(y, x, w): n.bloque(1, y, W - 2, 1); n.tabl(x, y, w)     # un suelo, con el hueco para subir. El ultimo escalon, tres casillas por debajo del hueco
for x, y, w in ((3, 62, 5), (10, 59, 5), (6, 57, 3), (2, 54, 4)): n.tabl(x, y, w)
piso(51, 2, 4); n.caja(9, 50, 2, 1, 7)
for x, y, w in ((8, 48, 4), (14, 45, 4), (8, 42, 4), (12, 40, 2), (14, 38, 4)): n.tabl(x, y, w)
piso(35, 13, 5); n.caja(10, 34, 2, 1, 7)
for x, y, w in ((8, 32, 4), (13, 29, 5), (8, 26, 4), (13, 24, 3), (9, 22, 3)): n.tabl(x, y, w)
piso(19, 8, 5)
for x, y, w in ((3, 16, 4), (8, 14, 3), (12, 12, 3), (14, 10, 3)): n.tabl(x, y, w)
piso(7, 13, 5); n.p('nora', 2, H - 2, 48); n.p('farol', 3, 7, 64)
for x, y in ((11, 65), (14, 51), (4, 19)): n.p('cangrejo', x, y, 32)
for x, y in ((3, 41), (3, 27), (3, 12)): n.pon('sombra', x * 16, y * 16 - 40)
for x, y in ((18, 60), (18, 24)): n.pon('murcielago', x * 16, y * 16)
n.p('farolillo', 15, 51, 48); n.p('farolillo', 5, 35, 48); n.p('farolillo', 16, 19, 48); n.p('barril', 8, 65, 32); n.p('barril_vida', 7, 51, 32); n.p('barril_vida', 14, 19, 32); n.p('vida', 1, 26, 32); n.tabl(1, 26, 2)
n.ad((8, 64, (15, 17)), (9, 64, (5,)), (8, 50, (17,)), (9, 34, (7,)), (14, 61, (16,)), (14, 46, (5,)), (14, 30, (6,)), (14, 23, (13,)), (8, 18, (2,)), (9, 6, (10,)))
n.conchas((3, 61, 5), (10, 58, 5), (2, 53, 4), (8, 47, 4), (14, 44, 4), (8, 41, 4), (13, 28, 5), (8, 25, 4), (9, 21, 3), (3, 15, 4), (12, 11, 3)); n.guarda(T + 'niveles/faro.txt')
n = Niv(26, 14, 'Tenazón', 'Clawdon', 't_faro', 'f_noche', 'tenazon', '0.5', 'escena: cima\ncolor: 1 2 8\nondas: 3 150\n')
n.suelo(0, 26); n.caja(0, 0, 1, 12, 5); n.caja(25, 0, 1, 12, 5); n.tabl(3, 9, 4); n.tabl(19, 9, 4); n.tabl(11, 7, 4); n.p('nora', 2, 12, 48); n.p('tenazon', 16, 12, 96); n.p('corazon', 12, 7, 18); n.p('barril_vida', 4, 9, 32); n.guarda(T + 'niveles/cima.txt')
# ---------------------------------------------------------------- lo que se cuenta
def escena(n, mus, *pag):
    o = ['musica: ' + mus] if mus else []
    for im, ha, es, en in pag: o += ['pagina: ' + (im if im in ('igual', 'no') else 'graficos/%s.png' % im)] + (['  habla: ' + ha] if ha else []) + ['  es: ' + es, '  en: ' + en]
    esc('escenas/%s.txt' % n, '\n'.join(o) + '\n')
escena('inicio', 'portada', ('l_luz', '', 'En el cabo de Sal, el faro|no se ha apagado nunca.', 'On Salt Cape, the lighthouse|has never gone out.'),
  ('l_robo', '', 'Hasta anoche. Alguien ha subido|y se ha llevado la linterna.', 'Until last night. Someone climbed up|and took the lamp away.'), ('l_oscuro', '', 'Y los barcos vuelven mañana.', 'And the boats come back tomorrow.'))
escena('inicio2', '', ('l_oscuro', 'nora', 'La abuela Brisa es la farera. Vamos a ver qué sabe.', 'Grandma Brisa is the keeper. Let us ask her what she knows.'), ('igual', 'teo', 'Voy contigo. Si pulsas Start en el otro mando, claro.', 'I am coming too. If you press Start on the other pad, that is.'))
escena('abuela', '', ('igual', 'abuela', '¡Nora! Ha sido Tenazón, el ermitaño. Quería una concha más grande.', 'Nora! It was Clawdon, the hermit crab. He wanted a bigger shell.'),
  ('igual', 'abuela', 'Llévate mi farolillo: la luz espanta a todo lo que no la quiere.', 'Take my lantern: light scares off everything that does not like it.'), ('igual', 'nora', 'Vuelvo antes de que amanezca.', 'I will be back before dawn.'))
escena('cartel', '', ('igual', '', 'A: saltar. Si lo aguantas, más alto|B: la luz del farolillo', 'A: jump. Hold it to go higher|B: the light of the lantern'), ('igual', '', 'Los barriles se rompen. Y a muchos bichos se les puede pisar.', 'Barrels can be broken. And you can jump on most creatures.'))
escena('aviso', '', ('igual', '', 'La puerta del faro tiene cerrojo. La llave está arriba, a la izquierda.', 'The lighthouse door is locked. The key is up high, on the left.'))
escena('cima', 'tenazon', ('f_noche', 'nora', '¡Devuelve la linterna, Tenazón!', 'Give the lamp back, Clawdon!'), ('igual', '', '¿Esta? Es la mejor concha|que he tenido.', 'This one? It is the best shell|I have ever had.'))
escena('final', 'amanecer', ('l_luz', '', 'La luz ha vuelto a su sitio|justo a tiempo.', 'The light is back where it belongs,|just in time.'), ('l_alba', 'abuela', 'Le he encontrado un barril estupendo. Dice que es más abrigado.', 'I found him a splendid barrel. He says it is much cosier.'), ('igual', 'nora', '¿Y mañana qué hacemos?', 'So what shall we do tomorrow?'))
esc('creditos.txt', """%NOMBRE%

Historia
La abuela Brisa

Dibujos, música y niveles
Hechos en SOMA

Y tú
Gracias por encender la luz
""")
esc('codigo/principal.ns', """# El faro dormido, el juego de muestra. Casi todo esta en personajes/, niveles/ y escenas/. Aqui, lo que ellos no saben hacer.
import juego

def medusa(a: Actor):               # personajes/medusa.txt dice "comportamiento: propio 0": cada cuadro se llama a esto
    a.y += seno(a.t * 2) * a.p.salto / 256
    if a.t % 160 == 0 and abs(int(jugador.x) - int(a.x)) < 180:
        v = PERSONAJES[a.bala].velocidad
        for k in range(32, 256, 64):                    # cuatro gotas, en aspa
            dispara(a, v * coseno(k) / 256, v * seno(k) / 256)

def principal():
    propios[0] = medusa
    juego_completo()
""")
esc('proyecto.txt', """nombre: %NOMBRE%
autor: 
anio: 2026
numero: 8003
genero: plataformas
codigo: codigo/principal.ns
jugadores: 2
segundo: teo
vidas: 3
continuar: 3
al_morir: nivel
vida_extra: 20000
menu: si
idiomas: es en
escenas: inicio inicio2 abuela cartel aviso cima final
escena_inicio: inicio
escena_final: final
imagen_titulo: graficos/l_titulo.png
musica_titulo: portada
musica_creditos: amanecer
personajes: nora teo chispa rayo tinta cangrejo gaviota pulpo medusa seta polilla murcielago sombra carambano tenazon concha corazon vida lente llave puerta farolillo muelle tabla montacargas barril barril_vida farol abuela cartel cartel_llave
niveles: playa pinar cueva faro cima
canciones: portada playa pinar cueva faro tenazon amanecer
pruebas: playa pinar cueva faro cima
demos: playa pinar faro
""")
def rotulo(a, t, x, y, z, c):                               # letras grandes, con luz por arriba y borde
    L = A.letras(); f = F(len(t) * 8 * z + 4, 8 * z + 6)
    for i, q in enumerate(t):
        n = ord(q)
        for j in range(8):
            for k in range(8):
                if L[n // 16 * 8 + j][n % 16 * 8 + k] == BL: f.caja(2 + i * 8 * z + k * z, 2 + j * z, z, z, c[0] if j < 3 else c[1] if j < 6 else c[2])
    f.borde(); g = F(f.w, f.h); g.p = [q[:] for q in f.p]; g.borde(); poner(a, g, x, y)
tl = lamina('oscuro'); LU = ((255, 246, 196), (255, 214, 96), (240, 150, 60)); rotulo(tl, 'EL FARO', 14, 42, 3, LU); rotulo(tl, 'DORMIDO', 14, 72, 3, LU); png(T + 'graficos/l_titulo.png', reduce(tl, 64, (N, BL) + LU))
