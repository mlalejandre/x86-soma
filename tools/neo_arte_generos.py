#!/usr/bin/env python3
"""SOMA_1423_NEOGEO_GENEROS: los dibujos y las canciones de dos plantillas mas de Neo Geo (src/apps/neo_motor): puzle, «Marea», y lucha, «Duelo en el muelle».
Con las formas de tools/neo_arte_faro.py; el codigo de cada una esta escrito en su carpeta.
    python3 tools/neo_arte_generos.py            vuelve a hacerlos"""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import neo_arte as A, neo_arte_faro as V
from neo_arte import png, junta, lienzo, pega
from neo_arte_faro import F, tri, mez, reduce, N, BL
def sonido(T, efe):
    os.makedirs(os.path.join(A.D, T, 'sonido'), exist_ok=True); az = A.tono
    A.wav(T + '/sonido/bombo.wav', az(.16, lambda t, k: (50 + 130 * math.exp(-t * 32), (1 - k) ** 1.5 * .98, 0))); A.wav(T + '/sonido/caja.wav', az(.15, lambda t, k: (190 - 40 * k, (1 - k) ** 2.2 * .9, .72)))
    A.wav(T + '/sonido/plato.wav', A.pasa(az(.05, lambda t, k: (6000, (1 - k) ** 2 * .8, 1)), .6)); A.wav(T + '/sonido/estallido.wav', [min(1, max(-1, 2.6 * x)) for x in A.pasb(az(.55, lambda t, k: (60, (1 - k) ** 1.6 * .95, .95)), .22)])
    open(os.path.join(A.D, T, 'sonido/instrumentos.txt'), 'w').write(A.INS); open(os.path.join(A.D, T, 'sonido/efectos.txt'), 'w').write(A.EFE % efe)
# ================================================================ Marea: un puzle
def ficha(k, b=0):                                         # 32x32: cada una con su forma, ademas de su color
    f = F(32, 32); cx, cy = 16, 16 + b
    if k == 0:                                             # estrella
        c = tri((250, 150, 70), .5, .3); [f.palo(cx, cy, cx + 11.5 * math.sin(i * 1.2566), cy - 11.5 * math.cos(i * 1.2566), 5, 2, c[0], N) for i in range(5)]; f.el(cx, cy, 6, 6, c); [f.el(cx + 8 * math.sin(i * 1.2566), cy - 8 * math.cos(i * 1.2566), 1.3, 1.3, c[1]) for i in range(5)]
    elif k == 1:                                           # pez
        c = tri((70, 150, 236), .5, .3); f.pol([(9, cy), (2, cy - 8), (2, cy + 8)], c[2], N); f.el(18, cy, 11, 8.4, c, N); f.pol([(14, cy - 8), (20, cy - 13), (22, cy - 7)], c[2], N); f.el(23, cy - 2, 2.4, 2.6, BL, N); f.caja(23, cy - 3, 2, 3, N); f.palo(17, cy - 3, 17, cy + 3, .7, .7, c[2])
    elif k == 2:                                           # concha
        c = tri((236, 110, 160), .5, .3); f.pol([(3, cy), (6, cy - 9), (16, cy - 13), (26, cy - 9), (29, cy), (20, cy + 10), (12, cy + 10)], c[0], N); f.pol([(5, cy - 1), (8, cy - 8), (15, cy - 11), (10, cy + 6)], c[1]); [f.palo(cx + i * 5, cy - 9 + abs(i) * 2, cx + i * 1.6, cy + 8, .6, .6, c[2]) for i in (-2, -1, 0, 1, 2)]; f.caja(11, cy + 9, 10, 4, N); f.caja(12, cy + 10, 8, 2, c[2])
    elif k == 3:                                           # perla
        c = tri((226, 226, 240), .7, .28); f.el(cx, cy, 11.5, 11.5, c, N); f.el(12, cy - 4, 3.4, 3, BL); f.el(20, cy + 6, 4, 2.4, (190, 200, 230))
    elif k == 4:                                           # alga
        c = tri((74, 176, 96), .5, .35); [f.palo(16 + x, cy + 13, 16 + x * 1.5 + d, cy - 8 + abs(x), 3.2, 2, c[0] if i % 2 else c[2], N) for i, (x, d) in enumerate(((-6, -2), (6, 2), (0, 0)))]; [f.el(16 + x, cy + y, 3.4, 2.6, c, N) for x, y in ((-9, -4), (9, -2), (0, -10), (-5, 4), (6, 5))]
    else:                                                  # cangrejo
        c = tri((222, 70, 62), .45, .35); [f.palo(16 + l * 8, cy + 2, 16 + l * 13, cy - 6, 1.6, 1.6, c[2], N) for l in (-1, 1)]; [f.el(16 + l * 12, cy - 8, 4, 4.4, c, N) for l in (-1, 1)]; f.el(cx, cy + 3, 10, 7.6, c, N); [(f.el(16 + l * 4, cy, 2.4, 2.6, BL, N), f.caja(15 + l * 4, cy, 2, 2, N)) for l in (-1, 1)]; f.caja(13, cy + 6, 6, 1, N)
    return f
def brillo(k): f = F(32, 32); r = (6, 11, 14)[k]; [f.palo(16 + r * .5 * math.cos(a), 16 + r * .5 * math.sin(a), 16 + r * math.cos(a), 16 + r * math.sin(a), 2.4 - k * .6, .8, BL if i % 2 else (255, 226, 120)) for i, a in enumerate(j * math.pi / 4 for j in range(8))]; return f
for i in range(6): png('puzle/graficos/ficha%d.png' % i, reduce(junta(ficha(i).p, ficha(i, -1).p), 15, (N, BL)))
png('puzle/graficos/brillo.png', junta(*[brillo(k).p for k in range(3)]))
def cursor(k): f = F(32, 32); [f.pol([(x, y), (x + a * 10, y), (x + a * 10, y + b * 3), (x + a * 3, y + b * 3), (x + a * 3, y + b * 10), (x, y + b * 10)], (BL, (255, 214, 84))[k], N) for x, y, a, b in ((1, 1, 1, 1), (31, 1, -1, 1), (1, 31, 1, -1), (31, 31, -1, -1))]; return f
png('puzle/graficos/cursor.png', junta(cursor(0).p, cursor(1).p))
def mar():                                                 # 320x224 con 15 colores: el fondo del mar y el marco
    a = V.cielo(320, 224, (18, 96, 140), (8, 26, 70), 5); f = F(320, 224); f.p = a; r = random.Random(2)
    for i in range(5): x = 20 + i * 70; f.pol([(x, 0), (x + 18, 0), (x - 20, 224), (x - 60, 224)], (24, 106, 150)) if i % 2 == 0 else None
    V.loma(a, 320, 206, (5, 3), (2, 5), 4, (150, 128, 96), (190, 166, 124), 3)
    for i in range(14): x, y = r.randrange(320), r.randrange(20, 190); f.el(x, y, 2, 2, (70, 150, 190))
    f.caja(4, 12, 232, 200, N); f.caja(5, 13, 230, 198, (206, 166, 104)); f.caja(7, 15, 226, 194, (150, 108, 66)); f.caja(8, 16, 224, 192, (12, 30, 64))
    for y in range(6):
        for x in range(7):
            if (x + y) % 2: f.caja(8 + x * 32, 16 + y * 32, 32, 32, (16, 38, 78))
    f.caja(244, 12, 72, 200, N); f.caja(245, 13, 70, 198, (206, 166, 104)); f.caja(247, 15, 66, 194, (12, 30, 64)); return reduce(a, 15, (N,))
png('puzle/graficos/mar.png', mar())
sonido('puzle', """mueve: ssg pulso vol 9 c5*4
cambia: ssg largo vol 12 desliza 8 e4*8
mal: ssg golpe vol 13 desliza -10 c4*10
junta: fm campana vol 14 c5*4 e5*4 g5*10
cadena: fm campana vol 15 e5*4 g5*4 c6*12
cae: ssg golpe vol 9 g3*4
nivel: fm metal vol 15 c5*7 e5*7 g5*7 c6*24
fin: ssg temblor vol 15 c5*8 a4*8 f4*8 d4*24
""")
_ = None
A.cancion('puzle/sonido/marea.txt', 'Marea', 7, (48, 'M'), [[0, 5, 3, 4], [5, 4, 3, 4]],
    [[(4, 4), (7, 2), (6, 2), (4, 4), (2, 4), (5, 4), (7, 4), (5, 2), (4, 2), (2, 4), (3, 4), (5, 2), (4, 2), (3, 4), (0, 4), (1, 6), (2, 2), (1, 4), (_, 4)], [(9, 4), (7, 4), (5, 4), (7, 4), (8, 4), (6, 4), (4, 8), (5, 3), (4, 3), (3, 2), (5, 4), (7, 4), (6, 6), (4, 2), (1, 4), (_, 4)]], ('b...c...b.b.c...', 'x.o.x.o.x.o.x.o.'), 'A A B', 'piano', '1...5..1..8.5...', [0, 1, 2, 3, 2, 1])
# ================================================================ Duelo en el muelle: uno contra uno
PIEL = tri((238, 184, 142), .3, .26)
def luchador(k, P):
    """96x96, mirando a la derecha. ca: la cadera (x, y); to: el tronco, en grados hacia delante; p1 y p2, las piernas (muslo, rodilla); b1 y b2, los brazos (hombro,
    codo); 0 grados es hacia abajo y 90 hacia delante"""
    f = F(96, 96); ho = lambda x, y, l, g: (x + l * math.sin(math.radians(g)), y + l * math.cos(math.radians(g)))
    q = dict(ca=(36, 56), to=6, p1=(24, 14), p2=(-22, 14), b1=(62, 78), b2=(34, 100), cabeza=0, cara='', giro=0); q.update(P); cx, cy = q['ca'][0] + 8, q['ca'][1]; ropa, luz, som = k['ropa']; pan = k['pan']; piel = k['piel']
    hx, hy = ho(cx, cy, 25, 180 - q['to'])                 # los hombros
    def pierna(a, osc):
        c = pan[2] if osc else pan[0]; r = ho(cx + (2 if not osc else -2), cy, 17, a[0]); t = ho(r[0], r[1], 17, a[0] - a[1]); f.palo(cx + (2 if not osc else -2), cy, r[0], r[1], 6.4, 5, c, N); f.palo(r[0], r[1], t[0], t[1], 4.8, 3.6, c, N); f.palo(cx + (2 if not osc else -2), cy, r[0], r[1], 5.6, 4.4, c)
        g = a[0] - a[1]; d = (math.cos(math.radians(g)), -math.sin(math.radians(g))); f.palo(t[0], t[1], t[0] + d[0] * 5, t[1] + d[1] * 5, 3.8, 3.2, k['bota'], N)
        if not osc: f.palo(cx + 1, cy + 1, (cx + r[0]) / 2 - 1.5, (cy + r[1]) / 2, 2, 1.6, pan[1])
    def brazo(a, osc):
        x, y = hx + (-3 if osc else 3), hy + 2; e = ho(x, y, 12.5, a[0]); m = ho(e[0], e[1], 12, a[0] + a[1]); c = som if osc else ropa
        f.palo(x, y, e[0], e[1], 5, 4.2, c if k['mangas'] else piel[2 if osc else 0], N); f.palo(e[0], e[1], m[0], m[1], 3.8, 3.2, piel[2] if osc else piel, N); f.palo(x, y, e[0], e[1], 4.4, 3.6, c if k['mangas'] else piel[2 if osc else 0]); f.el(m[0], m[1], 4.6, 4.4, k['guante'], N)
    brazo(q['b2'], 1); pierna(q['p2'], 1)
    d = math.radians(q['to']); nx, ny = math.cos(d), math.sin(d); an, ab = k['ancho']; f.pol([(hx - an * nx, hy - an * ny * .4), (hx + an * nx, hy + an * ny * .4 - 1), (hx + an * nx + 1, hy + 8), (cx + ab, cy + 3), (cx - ab, cy + 3), (hx - an * nx - 1, hy + 9)], ropa, N); f.pol([(hx - an * nx + 1, hy + 1), (hx - 2, hy), (cx - ab + 4, cy + 2), (cx - ab + 1, cy + 2)], luz); f.pol([(hx + an * nx - 3, hy + 2), (hx + an * nx, hy + 7), (cx + ab, cy + 2), (cx + ab - 4, cy + 2)], som)
    f.palo(cx - ab + 1, cy + 1, cx + ab - 1, cy + 1, 2.4, 2.4, k['cinto'], N); pierna(q['p1'], 0)
    x, y = ho(hx, hy, 11.5, 180 - q['to'] - q['cabeza']); f.palo(hx, hy + 1, x, y, 3.4, 3.4, piel[2], N); k['atras'](f, x, y, q['to']); f.el(x, y, 7.8, 9, piel, N); k['pelo_'](f, x, y)
    if q['cara'] == 'x': f.caja(int(x) + 1, int(y), 5, 1, N); f.caja(int(x) + 3, int(y) - 2, 1, 5, N); f.el(x + 4, y + 5.4, 2, 1.8, N)
    else: f.caja(int(x) + 2, int(y) - 1, 2, 3, N); f.caja(int(x) + 6, int(y) - 1, 1, 3, N); f.caja(int(x) + 1, int(y) - 3, 3, 1, k['ceja']); f.caja(int(x) + 3, int(y) + 5, 4, 1, (130, 60, 60))
    if q['cara'] == 'o': f.el(x + 5, y + 5, 1.6, 1.8, N)
    brazo(q['b1'], 0)
    if q['giro']:
        g = lienzo(96, 96); c, s_ = math.cos(math.radians(q['giro'])), math.sin(math.radians(q['giro']))
        for yy in range(96):
            for xx in range(96):
                a, b = xx - 48, yy - q.get('gy', 56); u, v = int(round(a * c + b * s_)) + 44, int(round(-a * s_ + b * c)) + 56
                if 0 <= u < 96 and 0 <= v < 96 and f.p[v][u]: g[yy][xx] = f.p[v][u]
        f.p = g
    return f
def pelo_marina(f, x, y): c = MARINA['pelo']; f.pol([(x - 8.6, y + 5), (x - 9, y - 4), (x - 4, y - 10), (x + 4, y - 10), (x + 8, y - 5), (x + 3, y - 5), (x - 2, y - 2), (x - 4, y + 5)], c[0], N); f.pol([(x - 4, y - 8), (x + 2, y - 9), (x - 2, y - 6)], c[1]); f.palo(x - 8, y - 5, x + 8, y - 6, 1.6, 1.6, (226, 72, 72), N)
def cola_marina(f, x, y, t): c = MARINA['pelo']; f.palo(x - 7, y - 2, x - 17 - t * .1, y + 6 + t * .1, 3.6, 2.6, c[0], N); f.palo(x - 17 - t * .1, y + 6 + t * .1, x - 20, y + 16, 2.8, 1.2, c[0], N)
def pelo_roque(f, x, y): c = ROQUE['pelo']; f.pol([(x - 8, y + 2), (x - 8.4, y - 5), (x - 3, y - 10), (x + 5, y - 9), (x + 8, y - 4), (x + 2, y - 5), (x - 4, y - 3), (x - 5, y + 2)], c[0], N); f.pol([(x - 4, y + 3), (x + 1, y + 6), (x + 7, y + 4), (x + 6, y + 10), (x, y + 11.6), (x - 4, y + 8)], c[0], N); f.caja(int(x) + 2, int(y) + 6, 4, 1, (130, 60, 60))
MARINA = dict(ropa=tri((58, 118, 190)), pan=tri((236, 236, 244), .3, .3), piel=PIEL, bota=(92, 60, 50), guante=(226, 72, 72), cinto=(250, 206, 92), pelo=tri((214, 132, 60), .4, .3), ceja=(120, 70, 40), mangas=1, ancho=(10, 7), pelo_=pelo_marina, atras=cola_marina)
ROQUE = dict(ropa=tri((186, 62, 58)), pan=tri((74, 78, 96), .3, .35), piel=tri((206, 146, 106), .3, .3), bota=(50, 44, 52), guante=(230, 206, 160), cinto=(60, 44, 40), pelo=tri((60, 48, 50), .3, .3), ceja=(40, 30, 34), mangas=0, ancho=(13, 9), pelo_=pelo_roque, atras=lambda *a: None)
PO = [dict(), dict(ca=(36, 57), b1=(58, 82), b2=(30, 104)),                                                                      # 0 y 1 en guardia
      dict(p1=(34, 20), p2=(-30, 10)), dict(p1=(6, 20), p2=(-4, 24), ca=(36, 55)), dict(p1=(-20, 24), p2=(28, 14)), dict(p1=(2, 30), p2=(8, 8), ca=(36, 55)),          # 2-5 anda
      dict(ca=(36, 46), p1=(70, 110), p2=(20, 90), b1=(70, 60), b2=(-20, 60)),                                                                 # 6 salta
      dict(ca=(35, 71), to=16, p1=(78, 104), p2=(20, 100), b1=(66, 82), b2=(38, 100)),                                                       # 7 agachado
      dict(ca=(36, 56), to=-6, b1=(20, 110), b2=(20, 120)), dict(ca=(40, 57), to=20, p1=(34, 24), p2=(-34, 0), b1=(88, 2), b2=(-30, 80)),            # 8 y 9 punetazo
      dict(ca=(34, 55), to=-12, p1=(60, 90), p2=(-8, 4), b1=(40, 70), b2=(-10, 80)), dict(ca=(32, 54), to=-26, p1=(98, 4), p2=(-10, 2), b1=(50, 60), b2=(-40, 40)),   # 10 y 11 patada
      dict(ca=(34, 72), to=-8, p1=(88, 8), p2=(30, 120), b1=(50, 90), b2=(20, 100)),                                                       # 12 patada baja
      dict(ca=(36, 50), to=30, p1=(20, 100), p2=(-40, 40), b1=(80, 10), b2=(-50, 50)),                                                       # 13 golpe en el aire
      dict(ca=(36, 60), to=-14, p1=(30, 40), p2=(-26, 26), b1=(-30, 40), b2=(-50, 30)), dict(ca=(40, 60), to=22, p1=(44, 44), p2=(-38, 0), b1=(86, 4), b2=(80, 8)),    # 14 y 15 lanza
      dict(ca=(34, 57), to=-4, b1=(96, 72), b2=(84, 80), cabeza=8),                                                       # 16 se cubre
      dict(ca=(32, 57), to=-22, p1=(36, 20), p2=(-6, 16), b1=(20, 30), b2=(-40, 30), cabeza=-14, cara='x'),                                       # 17 le dan
      dict(ca=(36, 56), to=-20, giro=-60, gy=62, cara='x', b1=(140, 10), b2=(-140, 10)), dict(ca=(36, 56), to=0, p1=(6, 0), p2=(-4, 6), giro=-90, gy=81, cara='x', b1=(20, 10), b2=(-14, 10)),                 # 18 y 19 cae
      dict(p1=(12, 0), p2=(-12, 0), ca=(36, 53), to=0, b1=(165, 10), b2=(20, 90), cara='o')]                                                       # 20 gana
for n, k in (('marina', MARINA), ('roque', ROQUE)): png('lucha/graficos/%s.png' % n, reduce(junta(*[luchador(k, p).p for p in PO]), 15, (N, BL)))
def ola(k): f = F(32, 32); c = tri((90, 190, 240), .6, .3); f.el(18, 16, 10 - k, 10 + k, c, N); f.pol([(12, 7), (1, 12 + k * 2), (8, 16), (0, 21 - k * 2), (12, 26)], c[0], N); f.el(20, 14, 4.6, 5, BL); return f
png('lucha/graficos/ola.png', junta(ola(0).p, ola(1).p)); png('lucha/graficos/golpe.png', junta(*[brillo(k).p for k in range(3)]))
def muelle():
    a = V.cielo(384, 224, (46, 40, 96), (246, 150, 104), 9, 140); f = F(384, 224); f.p = a; f.el(250, 104, 24, 24, (255, 224, 150)); V.nubes(a, 384, 4, 30, 64, 9, (188, 104, 128), (150, 84, 122)); V.mar(a, 384, 122, (92, 74, 126), (246, 170, 120), 5, 60); g = F(60, 110); V.rocas(g, 30, 98, 26, ((60, 50, 92), (78, 64, 108), 0), 4); V.torre(g, 30, 100, .55, 1, ((170, 130, 160), (206, 160, 180), (120, 92, 136)), ((130, 50, 84), (156, 70, 96), (96, 38, 76))); V.poner(a, g, 60, 30)
    for y in range(128, 182):
        for x in range(60, 120): a[y][x] = a[y][x + 130]
    m = ((134, 86, 74), (168, 112, 88), (92, 56, 62))
    for x in (30, 122, 214, 306): f.caja(x, 150, 14, 34, N); f.caja(x + 1, 151, 12, 33, m[2]); f.caja(x + 2, 151, 4, 33, m[0]); f.caja(x - 2, 146, 18, 6, N); f.caja(x - 1, 147, 16, 4, m[1])
    for x in range(384): y = 160 + int(5 * math.sin(((x - 37) % 92) / 92 * math.pi)); f.caja(x, y, 1, 3, N); f.caja(x, y + 1, 1, 1, (206, 170, 120))
    f.caja(0, 180, 384, 44, m[0]); f.caja(0, 180, 384, 1, N); f.caja(0, 181, 384, 2, m[1])
    for i, y in enumerate((190, 200, 212)): f.caja(0, y, 384, 1, m[2]); [f.caja((x * 64 + i * 26) % 384, y - 9 + i, 1, 10, m[2]) for x in range(6)]
    f.caja(0, 219, 384, 5, m[2]); return a
png('lucha/graficos/muelle.png', reduce(muelle(), 40, (N,)))
def tablas():                                              # SOMA_1432_NEOGEO_SUELO: las tablas del muelle, que cada linea va a su velocidad: se repite cada 64 puntos
    m = ((134, 86, 74), (168, 112, 88), (92, 56, 62), (150, 98, 80), (116, 72, 68)); f = F(64, 48); f.caja(0, 0, 64, 48, m[0]); f.caja(0, 0, 64, 1, N); f.caja(0, 1, 64, 2, m[1])
    for i, (y, h) in enumerate(((3, 6), (10, 9), (20, 11), (32, 16))):
        f.caja(0, y, 64, h, m[(0, 3, 0, 4)[i]]); f.caja(0, y, 64, 1, m[1] if i < 3 else m[3]); f.caja(0, y + h, 64, 1, m[2]); x = i * 26 % 64; f.caja(x, y, 1 + i // 2, h, m[2]); f.caja((x + 1 + i // 2) % 63, y + 1, 1, h - 1, m[1]); f.caja((x + 5) % 62, y + h // 2, 1 + i // 2, 1 + i // 2, m[2]); f.caja((x + 56) % 62, y + h // 2, 1 + i // 2, 1 + i // 2, m[2])
        for k in range(3): f.caja((x + 12 + k * 17) % 54, y + 2 + (k * 5 + i) % max(1, h - 3), 9, 1, m[4] if i < 3 else m[2])
    return f.p
png('lucha/graficos/tablas.png', reduce(tablas(), 15, (N,)))
sonido('lucha', """aire: ssg soplido vol 11 c5*8
golpe: ssg golpe vol 15 desliza -20 c4*12
fuerte: voz estallido vol 13
cubre: ssg golpe vol 10 g4*8
lanza: ssg largo vol 14 desliza 14 c4*16
salta: ssg largo vol 9 desliza 6 g3*10
cae: voz bombo vol 15
campana: fm campana vol 15 g5*10 g5*10 g5*30
gana: fm metal vol 15 c5*7 e5*7 g5*7 c6*30
elige: ssg pulso vol 11 c5*4 g5*6
""")
A.cancion('lucha/sonido/duelo.txt', 'Duelo', 5, (45, 'm'), [[0, 0, 5, 6], [3, 4, 0, 0]],
    [[(0, 2), (4, 2), (7, 4), (6, 2), (4, 2), (3, 4), (2, 2), (3, 2), (4, 4), (0, 6), (_, 2), (5, 2), (7, 2), (9, 4), (8, 2), (7, 2), (5, 4), (6, 4), (8, 4), (10, 6), (_, 2)], [(9, 4), (7, 4), (5, 2), (7, 2), (9, 4), (8, 4), (6, 4), (4, 2), (6, 2), (8, 4), (7, 8), (4, 4), (3, 2), (2, 2), (0, 12), (_, 4)]],
    ('b..bc..bb.b.c.cc', 'xoxoxoxoxoxoxoxo'), 'A A B', 'metal', '1.1.8.1.1.1.5.8.', [0, 2, 1, 3])
def tabla_(): f = F(256, 16); f.caja(0, 0, 16, 16, (134, 86, 74)); return f.p
png('lucha/graficos/suelo.png', tabla_())
os.makedirs(os.path.join(A.D, 'lucha/niveles'), exist_ok=True); open(os.path.join(A.D, 'lucha/niveles/muelle.txt'), 'w', encoding='utf-8').write('titulo: El muelle\ncasillas: graficos/suelo.png\nfondo: graficos/muelle.png\nfondo_velocidad: 1\nsuelo: graficos/tablas.png\nsuelo_linea: 180\nsuelo_velocidad: 0.7 1.36\nmusica: duelo\ncolor: 6 5 12\nmapa: 24x14\n' + '\n'.join(' '.join(['.'] * 24) for _ in range(14)) + '\n')
