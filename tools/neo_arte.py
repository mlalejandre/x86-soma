#!/usr/bin/env python3
"""SOMA_1410_NEOGEO_MOTOR: los dibujos de las plantillas de Neo Geo (src/apps/neo_motor). Son de SOMA: estan escritos aqui, letra a letra.
    python3 tools/neo_arte.py            vuelve a hacer los PNG"""
import math, os, random, re, struct, zlib
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); D = os.path.join(R, 'src/apps/neo_motor')
def png(ruta, px):                                         # px: filas de (r, g, b) o None
    w, h = len(px[0]), len(px); cr = b''.join(b'\0' + b''.join(bytes(c) + b'\xff' if c else b'\0\0\0\0' for c in f) for f in px)
    t = lambda n, d: struct.pack('>I', len(d)) + n + d + struct.pack('>I', zlib.crc32(n + d)); ruta = os.path.join(D, ruta); os.makedirs(os.path.dirname(ruta), exist_ok=True)
    open(ruta, 'wb').write(b'\x89PNG\r\n\x1a\n' + t(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + t(b'IDAT', zlib.compress(cr, 9)) + t(b'IEND', b''))
def dib(txt, col, n=2, w=None):                            # letras -> puntos, cada uno de n x n
    f = [l for l in txt.strip('\n').split('\n')]; w = w or max(map(len, f)); f = [l.ljust(w, '.') for l in f]
    return [[col.get(c) for c in l for _ in range(n)] for l in f for _ in range(n)]
def junta(*a): return [sum((x[y] for x in a), []) for y in range(len(a[0]))]
def lienzo(w, h, c=None): return [[c] * w for _ in range(h)]
def pega(b, a, x, y):
    for j, f in enumerate(a):
        for i, c in enumerate(f):
            if c and 0 <= y + j < len(b) and 0 <= x + i < len(b[0]): b[y + j][x + i] = c
    return b
def espejo(a): return [f[::-1] for f in a]
N = (24, 20, 37)
HER = dict(n=N, r=(150, 84, 200), h=(122, 62, 34), s=(248, 196, 150), c=(255, 222, 186), o=(92, 58, 42), y=(255, 226, 110), b=(58, 70, 120), w=(255, 255, 255))
CAB = """
....h..hh.h.....
...hhhhhhhhh....
..hhhhhhhhhhh...
..hhhscsssssn...
..hhsssnssnsn...
...nsssnssns....
...nsssssssn....
....nnsssnn.....
"""
CU = ["...nrryyyrrn....\n..nrrrryrrrrn...\n..nsnrrrrrnsn...\n...nnooooonn....\n", "...nrryyyrrn....\n..nrrrryrrrn....\n...nsnrrrrsn....\n...nnooooonn....\n",
      "..nnrryyyrrnn...\n.nsrrrryrrrrsn..\n..nnnrrrrrnnn...\n...nnooooonn....\n", "...nrryyyrrnnn..\n..nrrrryrrrrrsn.\n..nsnrrrrrnnnn..\n...nnooooonn....\n"]
PI = ["....nbbbbbn.....\n....nbbnbbn.....\n....nbbnbbn.....\n....nnnnnnnn....\n", "....nbbbbbn.....\n...nbbnnbbbn....\n..nbbn..nbbn....\n..nnnn...nnnn...\n", "....nbbbbbn.....\n....nbbbbn......\n....nbbbn.......\n....nnnnnn......\n",
      "....nbbbbbn.....\n...nbbbnbbn.....\n...nnnnnbbn.....\n......nnnnn.....\n"]
c = CAB.strip('\n') + '\n'
H = [c + CU[0] + PI[0], c + CU[0] + PI[1], c + CU[1] + PI[2], c + CU[2] + PI[3], c + CU[3] + PI[0], c.replace('nssn', 'yssy') + CU[2] + PI[1]]
caido = """
................
................
................
................
................
................
................
................
................
................
.....hh.........
...hhhhsnnrrnbn.
..hhhssssrryrbbn
..hhsnssnrryrbbn
...hhhssnnrrnbn.
..nnnnnnnnnnnnn.
"""
def cabe(t): return dib(t, HER, 2, 16)
parpa = cabe(c.replace('ssnssns', 'sshssns').replace('ssnssn', 'sssssn') + CU[0] + PI[0])
png('plataformas/graficos/heroe.png', junta(cabe(H[0]), parpa, cabe(H[1]), cabe(H[2]), cabe(H[3]), cabe(H[4]), cabe(H[5]), cabe(caido)))
VER = dict(n=N, g=(92, 184, 82), G=(150, 220, 110), d=(52, 120, 66), w=(255, 255, 255), r=(210, 60, 60))
bab = ["................\n" * 5 + "......nnnn......\n....nnGGggnn....\n...nGGgggggdn...\n..nGgwwgwwggdn..\n..nggwngwngggn..\n.nggggggggggddn.\n.ngggnnnnngggdn.\n.nggggggggggddn.\n.nddggggggggddn.\n..nddddddddddn..\n...nnnnnnnnnn...",
       "................\n" * 7 + "....nnnnnnnn....\n..nnGGGgggggnn..\n.nGGgwwgwwgggdn.\n.nGggwngwnggggdn\nnggggggggggggddn\nngggnnnnngggdddn\nnggggggggggddddn\n.nddddddddddddn.\n..nnnnnnnnnnnn.."]
png('plataformas/graficos/baboso.png', junta(*[dib(t, VER) for t in bab]))
MOR = dict(n=N, m=(120, 72, 160), M=(170, 110, 210), o=(255, 210, 80), r=(210, 60, 60), w=(255, 255, 255))
mur = ["................\nnn............nn\nnmnn........nnmn\nnmmmnn.nn.nnmmmn\nnmMmmmnmmnmmmMmn\n.nmMmmmmmmmmMmn.\n.nnmmmommommmnn.\n...nmmmmmmmmn...\n....nmwmmwmn....\n.....nmmmmn.....\n......nnnn......\n" + "................\n" * 5,
       "................\n................\n................\n......n..n......\n.....nmnnmn.....\n....nmmmmmmn....\n..nnmmommommnn..\n.nmmmmmmmmmmmmn.\nnmMmnmwmmwmnmMmn\nnmmn.nmmmmn.nmmn\nnmn...nnnn...nmn\nnn............nn\n" + "................\n" * 4]
png('plataformas/graficos/murcielago.png', junta(*[dib(t, MOR) for t in mur]))
PLA = dict(n=N, g=(92, 184, 82), d=(52, 120, 66), r=(236, 150, 40), R=(255, 224, 140), w=(255, 255, 255), k=(80, 20, 30))
pla = ["................\n....nnnnnnn.....\n..nnrrrrrrrnn...\n.nrRwrrrrwrrrn..\n.nrRrrrrrrrrrn..\n.nrrrnnnnnrrrn..\n.nrrnkkkkknrrn..\n..nrnkkkkknrn...\n...nnnnnnnnn....\n......ngn.......\n..nnn.ngn.nnn...\n.nggdnngnngdgn..\n.nnggddgddggnn..\n...nnnggdnnn....\n.....ngggn......\n....nnnnnnn.....",
       "................\n................\n....nnnnnnn.....\n..nnrrrrrrrnn...\n.nrRwrrrrwrrrn..\n.nrRrrrrrrrrrn..\n.nrrrrrrrrrrrn..\n.nrnnnnnnnnnrn..\n..nrrrrrrrrrn...\n...nnnngnnnn....\n..nnn.ngn.nnn...\n.nggdnngnngdgn..\n.nnggddgddggnn..\n...nnnggdnnn....\n.....ngggn......\n....nnnnnnn....."]
png('plataformas/graficos/planta.png', junta(*[dib(t, PLA) for t in pla]))
def jefe(b):
    r = random.Random(5); a = lienzo(96, 80)
    for y in range(80):
        for x in range(96):
            dx, dy = (x - 47.5) / (46 + b), (y - 78) / (72 - b * 2)
            q = dx * dx + dy * dy
            if q < 1 and y < 79:
                a[y][x] = N if q > .93 or y > 76 else (150, 220, 110) if (dx + .35) ** 2 + (dy + .62) ** 2 < .035 else (52, 120, 66) if dx + dy * .3 > .42 or y > 70 else (92, 184, 82)
    ojo = dib(".nnnn.\nnwwwwn\nnwwnnn\nnwwnnn\nnwwwwn\n.nnnn.", VER, 3); pega(a, ojo, 26, 30 + b); pega(a, ojo, 54, 30 + b)
    pega(a, dib("nn....nn\n.nn..nn.", VER, 3), 24, 23 + b); pega(a, dib("nn....nn\n.nn..nn.", VER, 3), 50, 23 + b)
    pega(a, dib("nnnnnnnnnnnn\nnrwrwrrwrwrn\n.nrrrrrrrrn.\n..nnnnnnnn..", VER, 3), 30, 54 + b); return a
png('plataformas/graficos/jefe.png', junta(jefe(0), jefe(3)))
ORO = dict(n=N, y=(255, 214, 64), Y=(255, 244, 170), o=(214, 140, 30), r=(226, 60, 70), R=(255, 150, 150), b=(90, 180, 255), B=(200, 236, 255), w=(255, 255, 255), s=(150, 150, 170))
mon = ["..nnnn..\n.nYyyyn.\nnYyooyon\nnyyoyyon\nnyyoyyon\nnyyooyon\n.nyyyon.\n..nnnn..", "...nn...\n..nYyn..\n.nYyoon.\n.nyyoon.\n.nyyoon.\n.nyyoon.\n..nyon..\n...nn...", "...nn...\n...nyn..\n...nyn..\n...nyn..\n...nyn..\n...nyn..\n...nyn..\n...nn...", "...nn...\n..noyn..\n.nooyYn.\n.nooyyn.\n.nooyyn.\n.nooyyn.\n..noyn..\n...nn..."]
png('plataformas/graficos/moneda.png', junta(*[dib(t, ORO) for t in mon]))
png('plataformas/graficos/corazon.png', dib(".nn..nn.\nnRrnnrrn\nnRrrrrrn\nnrrrrrrn\n.nrrrrn.\n..nrrn..\n...nn...\n........", ORO))
png('plataformas/graficos/bola.png', junta(dib("........\n..nnnn..\n.nBBbbn.\n.nBwbbn.\n.nbbbbn.\n.nbbbbn.\n..nnnn..\n........", ORO), dib("........\n...nn...\n..nBbn..\n.nBwbbn.\n.nbbbbn.\n..nbbn..\n...nn...\n........", ORO)))
png('plataformas/graficos/semilla.png', junta(dib("........\n........\n..nnnn..\n.nyyyon.\n.nyoyon.\n..nnnn..\n........\n........", ORO), dib("........\n...nn...\n..nyyn..\n..nyon..\n..noyn..\n..nyon..\n...nn...\n........", ORO)))
def bandera(k):
    a = lienzo(32, 64)
    for y in range(4, 63):
        for x in (5, 6, 7, 8): a[y][x] = N if x in (5, 8) else (200, 200, 214)
    for x in range(4, 10):
        for y in range(1, 6): a[y][x] = N if x in (4, 9) or y in (1, 5) else (255, 214, 64)
    for x in range(9, 30):
        o = round(2 * math.sin(x / 4 + k * 1.6))
        for y in range(7, 25): a[y + o][x] = N if y in (7, 24) or x == 29 else (226, 72, 60) if (x // 5 + y // 6) % 2 else (255, 255, 255)
    return a
png('plataformas/graficos/meta.png', junta(*[bandera(k) for k in range(4)]))
def suelo():
    r = random.Random(7); t = []
    tier, t2, t3 = (122, 78, 52), (160, 108, 70), (92, 58, 42)
    def tierra(): return [[t2 if r.random() < .07 else t3 if r.random() < .08 else tier for _ in range(16)] for _ in range(16)]
    a = tierra()
    for x in range(16):
        k = 4 + (x * 7 % 3)
        for y in range(k): a[y][x] = (150, 220, 110) if y == 0 or (x * 5 + y * 3) % 7 == 0 else (92, 184, 82)
        a[k][x] = (52, 120, 66)
    t += [a, tierra()]
    for izq in (1, 0):                                     # las orillas
        b = [f[:] for f in a]
        for y in range(16): b[y][0 if izq else 15] = (52, 80, 50) if y < 6 else (60, 38, 30)
        t.append(b)
    la = lienzo(16, 16, (150, 150, 166))
    for y in range(16):
        for x in range(16):
            j = y % 8 == 7 or (x + (y // 8) * 8) % 16 == 15; la[y][x] = (84, 84, 104) if j else (186, 186, 200) if y % 8 == 0 or (x + (y // 8) * 8) % 16 == 0 else la[y][x]
    t.append(la)
    ma = lienzo(16, 16)
    for y in range(7):
        for x in range(16): ma[y][x] = N if y in (0, 6) else (214, 158, 92) if y == 1 else (120, 74, 40) if x % 8 == 7 or y == 5 else (176, 116, 64)
    t.append(ma)
    pi = lienzo(16, 16)
    for x in range(16):
        for y in range(16):
            d = abs(x % 8 - 3.5)
            if y >= 4 and d <= (y - 3) / 3: pi[y][x] = (255, 255, 255) if x % 8 < 3 and y < 12 else (110, 110, 130) if x % 8 > 4 else (180, 180, 196)
    t.append(pi)
    ar = lienzo(16, 16)
    for cx, cy, q in ((4, 11, 4.4), (11, 11, 4.6), (8, 8, 4.6)):
        for y in range(16):
            for x in range(16):
                z = (x - cx) ** 2 + (y - cy) ** 2
                if z < q * q: ar[y][x] = (52, 120, 66) if z > (q - 1.2) ** 2 or y > 13 else (150, 220, 110) if y < cy - 1 and x < cx else (92, 184, 82)
    t.append(ar)
    fl = lienzo(16, 16); pega(fl, dib("..rr..\n.ryyr.\n.ryyr.\n..rr..\n..g...\n.gg.g.\n..ggg.\n..g...", dict(r=(255, 140, 190), y=(255, 226, 110), g=(52, 150, 66)), 2, 8), 1, 0); t.append(fl)
    bl = lienzo(16, 16, (214, 158, 92))
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15): bl[y][x] = N
            elif x in (1, 14) or y in (1, 14): bl[y][x] = (255, 214, 140) if x == 1 or y == 1 else (150, 100, 50)
            elif (x, y) in ((3, 3), (12, 3), (3, 12), (12, 12)): bl[y][x] = (92, 58, 42)
    t.append(bl)
    # SOMA_1438_NEOGEO_CAPAS: las rampas (11 a 16): de una casilla, y de dos en dos; sube y baja
    for alto in (lambda x: 15 - x, lambda x: x, lambda x: 15 - x // 2, lambda x: 7 - x // 2, lambda x: x // 2, lambda x: 8 + x // 2):
        q = tierra()
        for x in range(16):
            h = alto(x); k = h + 4 + (x * 7 % 3)
            for y in range(16):
                if y < h: q[y][x] = None
                elif y < k: q[y][x] = (150, 220, 110) if y == h or (x * 5 + y * 3) % 7 == 0 else (92, 184, 82)
                elif y == k: q[y][x] = (52, 120, 66)
        t.append(q)
    # y la fila de abajo: lo que va por delante (17 y 18 hierba alta, 19 y 20 una mata grande, 21 y 22 una enredadera que cuelga)
    for s in (3, 9):
        q = lienzo(16, 16); r2 = random.Random(s)
        for x in range(16):
            h = 5 + r2.randrange(8)
            for y in range(h, 16): q[y][x] = (28, 78, 52) if (x + s) % 3 == 0 or y > 13 else (46, 116, 66) if y > h + 1 else (104, 176, 90)
        t.append(q)
    q = lienzo(32, 16)
    for cx, cy, z in ((6, 12, 6.4), (14, 8, 7.6), (24, 10, 7.2), (19, 13, 6)):
        for y in range(16):
            for x in range(32):
                d = (x - cx) ** 2 + (y - cy) ** 2
                if d < z * z: q[y][x] = (28, 78, 52) if d > (z - 1.3) ** 2 or y > 13 else (104, 176, 90) if y < cy - 2 and x < cx and (x + y) % 3 else (46, 116, 66)
    t += [[f[:16] for f in q], [f[16:] for f in q]]
    for k in (0, 1):
        q = lienzo(16, 16)
        for x, n in ((3, 16), (8, 16 if not k else 11), (12, 16 if not k else 7)):
            for y in range(n):
                q[y][x] = (28, 78, 52)
                if y % 4 == (x + k) % 4: q[y][x - 1] = q[y][x + 1] = (104, 176, 90)
                elif y % 4 == (x + k + 1) % 4: q[y][x - 1] = q[y][x + 1] = (46, 116, 66)
        t.append(q)
    t += [lienzo(16, 16)] * (32 - len(t))
    return junta(*t[:16]) + junta(*t[16:])
png('plataformas/graficos/suelo.png', suelo())
def fondo(w, cielo, capas, s):
    a = lienzo(w, 224); r = random.Random(s)
    for y in range(224):
        k = min(y / 200, 1); k = round(k * 12) / 12; c = tuple(int(cielo[0][i] + (cielo[1][i] - cielo[0][i]) * k) for i in range(3))
        for x in range(w): a[y][x] = c
    for i in range(6):                                     # nubes
        cx, cy = i * w // 6 + r.randrange(20), 24 + r.randrange(60)
        for q in range(5):
            ox, oy, z = (q - 2) * 11, abs(q - 2) * 3, 11 - abs(q - 2) * 2
            for y in range(-z, z):
                for x in range(-z, z):
                    if x * x + y * y < z * z and y < 6 - oy: a[cy + oy + y][(cx + ox + x) % w] = (255, 255, 255) if y < 1 else (214, 232, 250)
    for base, amp, col, luz, fs in capas:
        for x in range(w):
            h = base + sum(am * math.sin(2 * math.pi * f * x / w + p) for am, f, p in zip(amp, fs, (0.3, 1.9, 4.2)))
            for y in range(int(h), 224): a[y][x] = luz if y < h + 3 else col if y < h + 40 else tuple(v * 7 // 8 for v in col)
    return a
png('plataformas/graficos/campo.png', fondo(512, ((74, 144, 226), (190, 226, 250)), [(128, (14, 8, 4), (120, 170, 200), (150, 196, 220), (2, 3, 7)), (160, (12, 7, 3), (74, 150, 110), (104, 180, 130), (3, 5, 9))], 1))
def cueva():
    a = lienzo(512, 224); r = random.Random(4)
    for y in range(224):
        for x in range(512): a[y][x] = (26, 24, 48) if (x // 32 * 5 + y // 16 * 3 + (x // 16 + y // 16) % 2) % 7 else (34, 32, 62)
    for i in range(16):
        x0, l, q = i * 32 + r.randrange(16), 30 + r.randrange(60), 8 + r.randrange(6)
        for y in range(l):
            z = q * (l - y) // l
            for x in range(-z, z + 1): a[y][(x0 + x) % 512] = (72, 66, 110) if x < -z // 3 else (54, 50, 88)
        l = 20 + r.randrange(50)
        for y in range(l):
            z = q * (l - y) // l
            for x in range(-z, z + 1): a[223 - y][(x0 + 14 + x) % 512] = (60, 54, 96) if x < -z // 3 else (44, 40, 74)
    return a
png('plataformas/graficos/cueva.png', cueva())
# ---------------------------------------------------------------- naves
NA = dict(n=N, w=(240, 244, 255), g=(160, 170, 196), d=(96, 104, 136), b=(80, 170, 255), B=(190, 230, 255), r=(230, 70, 60), y=(255, 214, 64), o=(255, 140, 40), v=(110, 220, 130), V=(50, 130, 80), m=(190, 90, 220), M=(110, 50, 150))
nav = "................\n...nn...........\n...ngnn.........\n...nggdnn.......\n.n.nwggddnnnn...\nnrnnwwwggbBBbnn.\nryrnggwwwbBwbggn\noyrndggwwwbbbwwn\nryrnddgggggggggn\nnrnnnddddddddnn.\n.n.nrrdnnnnnn...\n...nrrnn........\n...nnn..........\n" + "................\n" * 3
arr = "................\n................\n....nnn.........\n...nggdnnnnn....\n.n.nwggdbBBbnn..\nnrnnwwwgbBwbgnn.\nryrnggwwwbbbwwgn\noyrndggwwwwwwwwn\nryrnddggggggggn.\nnrnnnnddddddnn..\n.n..nnnnnnnn....\n" + "................\n" * 5
aba = "................\n................\n.n..nnnnnnnn....\nnrnnnwwwwwwnn...\nryrnwwwggggggnn.\noyrngggggbBBbggn\nryrnddggbbBwbgn.\nnrnnndddgbbbnn..\n.n.nrrddddnnn...\n...nrrdnnn......\n...nnnn.........\n" + "................\n" * 5
fue = lambda t: t.replace('ryr', 'oyo').replace('nrn', 'non')
png('naves/graficos/nave.png', junta(dib(nav, NA), dib(fue(nav), NA), dib(arr, NA), dib(aba, NA)))
e1 = "................\n................\n......nnnn......\n....nnmmmmnn....\n...nmmMMMMmmn...\n..nmMbBBbMMMmn..\n.nmMbBwbbMMMMmn.\nnggdbbbbdggggggn\nnwggggggggggwwgn\n.nddyddyddyddnn.\n..nnnnnnnnnnn...\n" + "................\n" * 5
png('naves/graficos/platillo.png', junta(dib(e1, NA), dib(e1.replace('dyddyddyd', 'ddyddyddy'), NA)))
e2 = "................\n.........nnnn...\n.......nnvvVn...\n.....nnvvVVn....\n..nnnvvvVVnnn...\n.nrrnvvvvvvVoon.\nnrRrnwvvvvvVyoyn\nnrrrnvvvvvvVooon\n.nrrnvvvvvvVoon.\n..nnnvvvVVnnn...\n.....nnvvVVn....\n.......nnvvVn...\n.........nnnn...\n" + "................\n" * 3
png('naves/graficos/caza.png', junta(espejo(dib(e2.replace('R', 'w'), NA)), espejo(dib(e2.replace('R', 'w').replace('oyoy', 'yoyo'), NA))))
png('naves/graficos/laser.png', dib("........\n........\n........\nnnnnnnn.\nBwwwwwbn\nnnnnnnn.\n........\n........", NA))
png('naves/graficos/bala.png', junta(dib("........\n........\n..nnnn..\n.nryyrn.\n.nryyrn.\n..nnnn..\n........\n........", NA), dib("........\n........\n..nnnn..\n.noyyon.\n.noyyon.\n..nnnn..\n........\n........", NA)))
def nodriza(k):
    a = lienzo(128, 96)
    for y in range(96):
        for x in range(128):
            dx, dy = (x - 70) / 56, (y - 48) / 40; q = abs(dx) ** 2.4 + abs(dy) ** 2.4
            if q < 1: a[y][x] = N if q > .92 else (190, 90, 220) if dy < -.45 and dx < .5 else (110, 50, 150) if (x // 16 + y // 16) % 2 else (128, 62, 170)
            if x < 40 and abs(y - 48) < 8 + (x > 24) * 4 and x > 4: a[y][x] = N if abs(y - 48) > 5 + (x > 24) * 4 or x < 7 else (160, 170, 196)
    for y in (22, 74): pega(a, dib("nnnnnnnn\nngggggdn\nnwggggdn\nnnnnnnnn", NA, 3), 20, y - 6)
    ojo = lienzo(40, 40)
    for y in range(40):
        for x in range(40):
            z = math.hypot(x - 19.5, y - 19.5)
            if z < 19: ojo[y][x] = N if z > 16 else (230, 70, 60) if z > (9 + k * 2) else (255, 214, 64) if z > 4 else (255, 255, 255)
    return pega(a, ojo, 44, 28)
png('naves/graficos/nodriza.png', junta(nodriza(0), nodriza(1)))
png('naves/graficos/energia.png', junta(dib(".nnnnnn.\nnvvvvvVn\nnvwwwwVn\nnvwvvVVn\nnvwwwvVn\nnvwvvVVn\nnVVVVVVn\n.nnnnnn.", NA), dib(".nnnnnn.\nnwwwwwVn\nnwvvvvVn\nnwvwwVVn\nnwvvvwVn\nnwvwwVVn\nnVVVVVVn\n.nnnnnn.", NA)))
def espacio():
    a = lienzo(512, 224); r = random.Random(9)
    for y in range(224):
        for x in range(512):
            q = math.sin(x * 2 * math.pi / 512 * 2 + math.sin(y / 30) * 2) + math.sin(y / 26 + 1.3 * math.sin(x * 2 * math.pi / 512)); a[y][x] = (28, 16, 60) if q > 1.1 else (20, 14, 46) if q > .5 else (12, 10, 32)
    for _ in range(260): x, y = r.randrange(512), r.randrange(224); a[y][x] = r.choice([(255, 255, 255), (160, 180, 230), (110, 120, 170)])
    for y in range(-30, 31):
        for x in range(-30, 31):
            if x * x + y * y < 900: a[70 + y][380 + x] = (120, 90, 150) if x + y < -14 else (84, 62, 116) if x + y < 16 else (54, 40, 84)
    return a
png('naves/graficos/espacio.png', espacio())
def rocas():
    t = []
    for s in range(6):
        r = random.Random(s + 20); a = lienzo(16, 16)
        for y in range(16):
            for x in range(16): a[y][x] = (92, 84, 110) if (x * 3 + y * 5 + s) % 11 else (120, 112, 140)
        for _ in range(3):
            cx, cy, q = r.randrange(3, 13), r.randrange(3, 13), r.randrange(2, 4)
            for y in range(-q, q + 1):
                for x in range(-q, q + 1):
                    if x * x + y * y <= q * q: a[cy + y][cx + x] = (60, 54, 78) if y <= 0 else (140, 132, 160) if y == q else (72, 66, 90)
        if s in (1, 2):                                    # la orilla de arriba y la de abajo
            for x in range(16):
                k = 3 + (x * 5 % 4)
                for y in range(k): a[y if s == 1 else 15 - y][x] = None
                a[k if s == 1 else 15 - k][x] = (170, 162, 190) if s == 1 else (40, 36, 56)
        t.append(a)
    me = lienzo(16, 16, (110, 120, 146))
    for y in range(16):
        for x in range(16): me[y][x] = (60, 66, 90) if x in (0, 15) or y in (0, 15) else (170, 180, 204) if x == 1 or y == 1 else (230, 70, 60) if 6 <= x <= 9 and 6 <= y <= 9 else me[y][x]
    return junta(*(t + [me, lienzo(16, 16)]))
png('naves/graficos/rocas.png', rocas())
# ---------------------------------------------------------------- las letras del motor y lo de la plantilla en ensamblador
def letras():
    t = open(os.path.join(R, 'src/apps/pc_letra8.h'), encoding='utf-8').read(); t = t[t.index('PC_LETRA8[256][8]'):]
    L = [[int(x, 16) for x in m.split(',')] for m in re.findall(r'\{ ((?:0x[0-9A-Fa-f]{2},? ?){8})\}', t)]; assert len(L) == 256, len(L); a = lienzo(128, 128)
    for c in range(256):
        for y in range(8):
            for x in range(8):
                X, Y = c % 16 * 8 + x, c // 16 * 8 + y
                if L[c][y] >> (7 - x) & 1:
                    a[Y][X] = (255, 255, 255)
                    if x < 7 and y < 7 and not L[c][y + 1] >> (6 - x) & 1: a[Y + 1][X + 1] = a[Y + 1][X + 1] or (30, 34, 60)
    return a
png('motor/letras.png', letras()); png('ensamblador/graficos/letras.png', letras())
png('ensamblador/graficos/heroe.png', junta(cabe(H[0]), cabe(H[1])))
sl = suelo(); png('ensamblador/graficos/suelo.png', [sl[y][:16] for y in range(16)] + [sl[y][16:32] for y in range(16)])
png('vacio/graficos/heroe.png', junta(cabe(H[0]), cabe(H[1])))
# SOMA_1421_NEOGEO_CALIBRA: las barras y la rejilla de la ROM de calibracion
png('calibra/graficos/barra.png', lienzo(16, 64, (120, 200, 255)))
png('calibra/graficos/rejilla.png', [[(255, 255, 255) if x in (0, 15) or y in (0, 63) else (255, 226, 110) if y % 16 == 0 else (255, 120, 60) if (x // 2 + y // 2) % 2 else (60, 70, 110) for x in range(16)] for y in range(64)])
# ---------------------------------------------------------------- las voces: WAV de 16 bits a 18518 Hz
def wav(ruta, m):
    HZ = 18518; b = b''.join(struct.pack('<h', max(-32000, min(32000, int(x * 32000)))) for x in m); ruta = os.path.join(D, ruta); os.makedirs(os.path.dirname(ruta), exist_ok=True)
    open(ruta, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(b)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, HZ, HZ * 2, 2, 16) + b'data' + struct.pack('<I', len(b)) + b)
def tono(seg, f):
    n = int(18518 * seg); fase = 0; o = []
    for i in range(n): t = i / 18518; fr, a, ru = f(t, t / seg); fase += fr / 18518; o.append(a * ((1 - ru) * math.sin(2 * math.pi * fase) + ru * az.uniform(-1, 1)))
    return o
az = random.Random(11)
def pasa(m, k):                                            # quita graves
    p = 0; o = []
    for x in m: p += (x - p) * k; o.append(x - p)
    return o
def pasb(m, k):                                            # quita agudos
    p = 0; o = []
    for x in m: p += (x - p) * k; o.append(p)
    return o
for T in ('plataformas', 'naves'):
    wav(T + '/sonido/bombo.wav', tono(.16, lambda t, k: (50 + 130 * math.exp(-t * 32), (1 - k) ** 1.5 * .98, 0)))
    wav(T + '/sonido/caja.wav', tono(.15, lambda t, k: (190 - 40 * k, (1 - k) ** 2.2 * .9, .72)))
    wav(T + '/sonido/plato.wav', pasa(tono(.05, lambda t, k: (6000, (1 - k) ** 2 * .8, 1)), .6))
    wav(T + '/sonido/estallido.wav', [min(1, max(-1, 2.6 * x)) for x in pasb(tono(.55, lambda t, k: (60, (1 - k) ** 1.6 * .95, .95)), .22)])
# ---------------------------------------------------------------- las canciones, compuestas aqui
NO = ['c', 'c#', 'd', 'd#', 'e', 'f', 'f#', 'g', 'g#', 'a', 'a#', 'b']
def nt(n): return NO[n % 12] + ('' if '#' in NO[n % 12] else '-') + str(n // 12)
def cancion(ruta, titulo, tempo, tono_, acordes, melodias, ritmo, orden, lead, bajo_patron, arp):
    o = ['# ' + titulo, 'titulo: ' + titulo, 'tempo: %d' % tempo, 'orden: ' + orden, '', 'canal fm bajo vol 13', 'canal fm %s vol 13' % lead, 'canal fm cuerda vol 8 izquierda', 'canal fm cuerda vol 8 derecha', 'canal ssg pulso vol 10', 'canal voz vol 14', 'canal voz vol 9']
    for pn, (prog, mel) in enumerate(zip(acordes, melodias)):
        filas = 16 * len(prog); o += ['', 'patron %s %d' % ('ABCDEF'[pn], filas), '#bajo lead    cuerda cuerda arpegio  bateria plato']
        m = {}; pos = 0
        for g, l in mel:
            if g is not None: m[pos] = g
            else: m[pos] = '==='
            pos += l
        esc = [0, 2, 4, 5, 7, 9, 11] if tono_[1] == 'M' else [0, 2, 3, 5, 7, 8, 10]
        gr = lambda g: tono_[0] + 12 * (g // 7) + esc[g % 7]
        for f in range(filas):
            a = prog[f // 16]; r = f % 16; ac = [gr(a), gr(a + 2), gr(a + 4)]
            b = nt(ac[0] - 24 + (12 if bajo_patron[r] == '8' else 0) + (ac[2] - ac[0] if bajo_patron[r] == '5' else 0)) if bajo_patron[r] != '.' else '...'
            l = '...' if f not in m else '===' if m[f] == '===' else nt(gr(m[f]) + 12)
            c1, c2 = (nt(ac[1]), nt(ac[2])) if r == 0 else ('...', '...')
            s = nt(ac[arp[r % len(arp)] % 3] + 12 * (1 + arp[r % len(arp)] // 3)) if arp else '...'
            d = {'b': 'bombo', 'c': 'caja', '.': '...'}[ritmo[0][r]]; h = {'x': 'plato', 'o': 'plato/5', '.': '...'}[ritmo[1][r]]
            o.append('%-5s %-7s %-6s %-6s %-8s %-7s %s' % (b, l, c1, c2, s, d, h))
    ruta = os.path.join(D, ruta); open(ruta, 'w').write('\n'.join(o) + '\n')
_ = None
cancion('plataformas/sonido/campo.txt', 'El campo', 6, (48, 'M'), [[0, 4, 5, 3], [3, 4, 0, 0]],
    [[(4, 4), (5, 2), (4, 2), (2, 4), (_, 2), (1, 2), (1, 3), (2, 3), (4, 4), (_, 2), (4, 2), (5, 4), (7, 2), (5, 2), (4, 4), (2, 4), (3, 4), (2, 2), (1, 2), (0, 6), (_, 2)], [(5, 3), (4, 3), (3, 2), (5, 4), (4, 4), (4, 3), (3, 3), (1, 2), (4, 4), (3, 4), (2, 4), (4, 4), (7, 6), (_, 2), (7, 2), (6, 2), (5, 2), (4, 2), (2, 4), (0, 4)]],
    ('b...c..bb...c...', 'x.o.x.o.x.o.x.oo'), 'A A B A B', 'silbato', '1..1..8.1..1..5.', [0, 1, 2, 1])
cancion('plataformas/sonido/cueva.txt', 'La cueva', 8, (45, 'm'), [[0, 0, 5, 4], [3, 0, 4, 4]],
    [[(0, 6), (2, 2), (4, 8), (3, 4), (2, 4), (1, 4), (0, 4), (5, 8), (4, 4), (2, 4), (4, 12), (_, 4)], [(3, 6), (4, 2), (5, 8), (4, 4), (2, 4), (0, 8), (1, 6), (2, 2), (3, 4), (1, 4), (4, 12), (_, 4)]],
    ('b.....b.c.......', 'x...o...x...o...'), 'A B', 'campana', '1.....1...5.....', [0, 2, 1, 2])
cancion('plataformas/sonido/jefe.txt', 'El jefe', 5, (45, 'm'), [[0, 0, 1, 0], [5, 6, 0, 0]],
    [[(0, 2), (0, 2), (2, 2), (0, 2), (4, 4), (3, 2), (2, 2)] * 2 + [(1, 2), (1, 2), (3, 2), (1, 2), (5, 4), (4, 2), (3, 2)] + [(4, 8), (_, 8)], [(5, 4), (4, 4), (5, 4), (7, 4), (6, 4), (5, 4), (6, 4), (8, 4), (7, 12), (_, 4), (7, 2), (6, 2), (4, 2), (2, 2), (0, 8)]],
    ('b.b.c.b.b.b.c.cc', 'xoxoxoxoxoxoxoxo'), 'A A B', 'metal', '1.1.1.8.1.1.5.8.', [0, 1, 2, 3, 2, 1])
cancion('plataformas/sonido/portada.txt', 'La portada', 7, (43, 'M'), [[0, 3, 4, 0]], [[(0, 4), (2, 4), (4, 8), (5, 4), (4, 4), (3, 8), (4, 6), (3, 2), (1, 8), (0, 12), (_, 4)]], ('b...c...b.b.c...', 'x.x.x.x.x.x.x.x.'), 'A', 'piano', '1...5...1...5...', [0, 1, 2, 3, 2, 1])
cancion('naves/sonido/espacio.txt', 'El espacio', 5, (45, 'm'), [[0, 5, 2, 6], [3, 0, 4, 4]],
    [[(4, 6), (3, 2), (2, 8), (0, 6), (2, 2), (5, 8), (4, 6), (5, 2), (6, 8), (8, 12), (_, 4)], [(7, 8), (5, 4), (4, 4), (4, 8), (2, 8), (3, 4), (4, 4), (6, 4), (8, 4), (8, 12), (_, 4)]],
    ('b...c...b.b.c..c', 'x.xox.xox.xox.xo'), 'A A B', 'metal', '1.8.1.8.1.8.1.5.', [0, 2, 1, 3])
cancion('naves/sonido/alarma.txt', 'La nodriza', 5, (40, 'm'), [[0, 0, 5, 4]], [[(0, 2), (_, 2), (0, 2), (2, 2), (1, 4), (0, 4), (4, 2), (_, 2), (4, 2), (5, 2), (4, 4), (2, 4), (5, 8), (4, 4), (5, 4), (6, 8), (4, 8)]], ('b.b.c.b.b.b.c.cc', 'xoxoxoxoxoxoxoxo'), 'A', 'metal', '1.1.1.8.1.1.5.8.', [0, 3, 1, 4])
INS = """# Los instrumentos. Los fm llevan alg (como se unen los cuatro operadores), fb (cuanto se realimenta el primero) y cuatro lineas de
# mul dt tl ar dr sr sl rr ks. Los ssg, el volumen paso a paso (15 a 0): * se queda, y lo que va entre ( ) se repite. Las voces, su WAV.
fm bajo: alg 0 fb 6
  1 0 28 31 10 4 3 6 1
  0 0 32 31 8 4 3 6 1
  1 0 26 31 8 5 2 6 1
  1 0 2 31 7 3 2 8 1
fm piano: alg 4 fb 4
  2 1 34 31 12 6 3 5 1
  1 0 4 31 10 5 2 7 1
  4 3 40 31 14 8 4 5 1
  1 0 6 31 11 6 2 7 1
fm cuerda: alg 4 fb 3
  1 1 38 14 6 2 2 5 0
  1 0 10 12 4 1 1 6 0
  2 5 42 14 6 2 2 5 0
  1 2 12 12 4 1 1 6 0
fm metal: alg 4 fb 6
  1 0 26 18 8 2 2 7 0
  1 0 4 22 6 1 1 8 0
  1 3 30 18 8 2 2 7 0
  2 5 12 22 6 1 1 8 0
fm campana: alg 4 fb 2
  7 0 36 31 14 6 4 4 1
  2 0 6 31 12 6 3 5 1
  3 3 40 31 12 6 4 4 1
  1 0 8 31 11 6 3 5 1
fm silbato: alg 5 fb 1
  1 0 50 20 4 0 1 7 0
  1 0 6 20 6 1 1 8 0
  2 2 22 18 8 2 2 8 0
  1 5 20 18 8 2 2 8 0
fm organo: alg 7 fb 2
  1 0 14 28 0 0 0 9 0
  2 0 18 28 0 0 0 9 0
  4 0 24 28 0 0 0 9 0
  8 0 32 28 6 2 3 9 0
ssg pulso: 13 12 11 10 9 8 7 6 5 4 3 2 1 0 *
ssg largo: 12 13 14 13 *
ssg temblor: 13 (13 11 9 11)
ssg soplido ruido 6: 15 14 13 12 11 10 9 8 7 6 5 4 3 2 1 0 *
ssg golpe mezcla 14: 15 15 14 12 10 8 6 4 2 0 *
voz bombo: sonido/bombo.wav
voz caja: sonido/caja.wav
voz plato: sonido/plato.wav
voz estallido: sonido/estallido.wav
"""
EFE = """# Los efectos: nombre: clase instrumento, y las notas con lo que dura cada una (60 son un segundo). desliza sube o baja la nota en cada paso.
%s"""
for T, E in (('plataformas', """salto: ssg largo vol 13 desliza 6 g4*12
moneda: fm campana vol 14 e5*4 b5*16
disparo: ssg soplido vol 13 c5*10
golpe: ssg golpe vol 15 desliza -20 c4*12
herido: ssg temblor vol 15 desliza -9 a4*22
muere: ssg temblor vol 15 c5*6 a4*6 f4*6 d4*16
estallido: voz estallido vol 15
vida: fm campana vol 15 c5*5 e5*5 g5*5 c6*20
meta: fm metal vol 15 c5*7 c5*7 c5*7 g5*28
"""), ('naves', """disparo: ssg largo vol 11 desliza -40 c6*7
golpe: ssg golpe vol 13 c5*8
estallido: voz estallido vol 15
muere: voz estallido vol 15
herido: ssg temblor vol 15 desliza -9 a4*22
premio: fm campana vol 15 c5*5 e5*5 g5*5 c6*20
""")):
    open(os.path.join(D, T, 'sonido/instrumentos.txt'), 'w').write(INS); open(os.path.join(D, T, 'sonido/efectos.txt'), 'w').write(EFE % E)
# ---------------------------------------------------------------- los niveles
class Nivel:
    def __init__(s, w, h, cab): s.w, s.h, s.cab, s.m, s.o, s.d = w, h, cab, [[0] * w for _ in range(h)], [], [[0] * w for _ in range(h)]
    def caja(s, x, y, w, h, n):
        for j in range(y, min(y + h, s.h)):
            for i in range(x, min(x + w, s.w)): s.m[j][i] = n
    def isla(s, x, y, w, h=1):
        s.caja(x, y, w, 1, 1)
        if h > 1: s.caja(x, y + 1, w, h - 1, 2)
        s.m[y][x] = 3; s.m[y][x + w - 1] = 4
    def suelo(s, x, w, y=12): s.caja(x, y, w, 1, 1); s.caja(x, y + 1, w, s.h - y - 1, 2)
    def pon(s, n, x, y): s.o.append((n, x, y))
    def guarda(s, ruta):
        os.makedirs(os.path.dirname(os.path.join(D, ruta)), exist_ok=True); open(os.path.join(D, ruta), 'w').write(s.cab + 'mapa: %dx%d\n' % (s.w, s.h) + '\n'.join(' '.join('%2s' % (v or '.') for v in f) for f in s.m) + ('\n' + 'delante: %dx%d\n' % (s.w, s.h) + '\n'.join(' '.join('%2s' % (v or '.') for v in f) for f in s.d) if any(map(any, s.d)) else '') + '\n\n' + ''.join('objeto %s %d %d\n' % o for o in s.o))
TIP = 'tipos: 1-5=solido 6=tablon 7=pincho 10=solido 11=sube 12=baja 13=sube1 14=sube2 15=baja1 16=baja2\n'
n = Nivel(112, 14, 'titulo: El campo\ncasillas: graficos/suelo.png\nfondo: graficos/campo.png\nfondo_velocidad: 0.25\nmusica: campo\n' + TIP)
for x, w in ((0, 22), (25, 20), (48, 18), (69, 43)): n.suelo(x, w)
for x, y, w in ((9, 9, 4), (15, 7, 4), (27, 9, 3), (32, 7, 5), (50, 9, 4), (56, 7, 3), (61, 5, 4), (72, 9, 5), (80, 7, 4)): n.isla(x, y, w)
for x, y, w in ((22, 10, 3), (45, 9, 3), (66, 10, 3)): n.caja(x, y, w, 1, 6)
n.caja(38, 11, 3, 1, 7); n.caja(88, 10, 2, 2, 5); n.caja(90, 9, 2, 3, 5)
for x in (3, 14, 29, 53, 75): n.m[11][x] = 8
for x in (6, 18, 43, 58, 84, 105): n.m[11][x] = 9
# SOMA_1438_NEOGEO_CAPAS: una loma antes de la meta, y la hierba de delante
n.m[11][95:103] = [13, 14, 1, 1, 1, 15, 16, 0]; n.m[12][95:102] = [2] * 7
n.m[11][93] = 0
for x in (12, 30, 36, 54, 74, 82, 103): n.d[11][x:x + 2] = [17, 18]
for x in (19, 51, 85, 107): n.d[11][x:x + 2] = [19, 20]
n.pon('heroe', 32, 160)
for x, y in ((9, 8), (10, 8), (11, 8), (16, 6), (17, 6), (33, 6), (34, 6), (35, 6), (45, 7), (46, 7), (47, 7), (62, 4), (63, 4), (73, 8), (74, 8), (75, 8), (81, 6), (82, 6)): n.pon('moneda', x * 16, y * 16)
for x in (270, 430, 650, 830, 980, 1220, 1500): n.pon('baboso', x, 160)
for x, y in ((560, 60), (900, 70), (1150, 50), (1380, 80)): n.pon('murcielago', x, y)
n.pon('planta', 1080, 160); n.pon('planta', 1330, 160); n.pon('corazon', 1000, 64); n.pon('meta', 1700, 128); n.guarda('plataformas/niveles/campo.txt')
n = Nivel(90, 28, 'titulo: La cueva\ncasillas: graficos/suelo.png\nfondo: graficos/cueva.png\nfondo_velocidad: 0.5\nmusica: cueva\ncolor: 3 3 6\n' + TIP)
n.caja(0, 0, 90, 1, 5); n.caja(0, 26, 90, 2, 5); n.caja(0, 0, 1, 28, 5); n.caja(89, 0, 1, 28, 5)
n.caja(14, 23, 3, 3, 5); n.caja(17, 20, 3, 6, 5); n.caja(24, 25, 10, 1, 7); n.caja(24, 21, 3, 1, 6); n.caja(30, 19, 3, 1, 6); n.caja(35, 17, 12, 9, 5)
for x, y, w in ((8, 18, 5), (2, 14, 5), (9, 10, 6), (18, 8, 7), (28, 11, 4)): n.caja(x, y, w, 1, 6)
n.caja(47, 21, 4, 5, 5); n.caja(51, 25, 12, 1, 7); n.caja(53, 20, 3, 1, 6); n.caja(58, 18, 3, 1, 6); n.caja(63, 16, 6, 10, 5); n.caja(69, 22, 8, 4, 5); n.caja(35, 6, 20, 2, 5); n.caja(72, 12, 6, 1, 6); n.caja(80, 9, 6, 1, 6)
n.pon('heroe', 32, 380)
for x, y in ((9, 17), (10, 17), (11, 17), (3, 13), (4, 13), (10, 9), (12, 9), (14, 9), (19, 7), (21, 7), (23, 7), (30, 18), (31, 18), (54, 19), (59, 17), (73, 11), (75, 11), (81, 8), (83, 8)): n.pon('moneda', x * 16, y * 16)
for x, y in ((160, 384), (300, 288), (600, 240), (700, 240), (1050, 224), (1150, 320), (1300, 384)): n.pon('baboso', x, y)
for x, y in ((420, 230), (700, 180), (930, 240), (1180, 160)): n.pon('murcielago', x, y)
for x, y in ((640, 240), (1040, 224), (1200, 320)): n.pon('planta', x, y)
for x, y in ((4, 1), (22, 1), (46, 1), (60, 1), (70, 1), (38, 8), (50, 8)): n.d[y][x:x + 2] = [21, 22]     # SOMA_1438_NEOGEO_CAPAS
n.pon('corazon', 352, 112); n.pon('vida', 1328, 128); n.pon('meta', 1376, 352); n.guarda('plataformas/niveles/cueva.txt')
n = Nivel(26, 14, 'titulo: El rey baboso\ncasillas: graficos/suelo.png\nfondo: graficos/cueva.png\nfondo_velocidad: 0.5\nmusica: jefe\ncolor: 6 2 4\n' + TIP)
n.caja(0, 12, 26, 2, 5); n.caja(0, 0, 1, 14, 5); n.caja(25, 0, 1, 14, 5); n.caja(3, 9, 4, 1, 6); n.caja(19, 9, 4, 1, 6); n.caja(11, 7, 4, 1, 6)
n.pon('heroe', 32, 160); n.pon('jefe', 280, 112); n.pon('corazon', 208, 96); n.guarda('plataformas/niveles/jefe.txt')
def cinta(ruta, cab, w, s, obj):
    r = random.Random(s); n = Nivel(w, 14, cab); a, b = 1, 1
    for x in range(w):
        if x % 3 == 0 and 24 < x < w - 24: a = max(1, min(4, a + r.choice((-1, 0, 1)))); b = max(1, min(4, b + r.choice((-1, 0, 1))))
        elif x >= w - 24: a = b = 1
        for y in range(a): n.m[y][x] = 1 + (x + y) % 2 * 3 if y < a - 1 else 3
        for y in range(b): n.m[13 - y][x] = 1 + (x * 3 + y) % 2 * 4 if y < b - 1 else 2
    for x in range(40, w - 30, 23): n.caja(x, 6 + x % 3, 2, 2, 7)
    n.pon('nave', 40, 100)
    for i, x in enumerate(range(380, (w - 26) * 16, 74)): n.pon(obj[i % len(obj)], x, 70 + (i * 53) % 90)
    return n
TI2 = 'tipos: 1-7=solido\n'
n = cinta('', 'titulo: Las rocas\ncasillas: graficos/rocas.png\nfondo: graficos/espacio.png\nfondo_velocidad: 0.25\nmusica: espacio\ncamara: avanza 60\ncolor: 1 1 4\n' + TI2, 180, 3, ('platillo', 'platillo', 'caza', 'platillo', 'energia', 'caza', 'platillo'))
n.pon('salida', 2820, 96); n.guarda('naves/niveles/rocas.txt')
n = cinta('', 'titulo: La nodriza\ncasillas: graficos/rocas.png\nfondo: graficos/espacio.png\nfondo_velocidad: 0.25\nmusica: alarma\ncamara: avanza 60\ncolor: 4 1 4\n' + TI2, 90, 8, ('caza', 'platillo', 'caza', 'energia'))
n.pon('nodriza', 1290, 60); n.guarda('naves/niveles/nodriza.txt')
