#!/usr/bin/env python3
"""SOMA_1408_NEOGEO_PROYECTO: mete la plantilla de los proyectos de Neo Geo (src/apps/neo_plantilla: el codigo; los dibujos se hacen aqui) en
src/apps/neo_plantilla.h.  --comprueba: dice si esta al dia.  --saca CARPETA: la escribe en una carpeta."""
import os, re, struct, sys, zlib
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); D = os.path.join(R, 'src/apps/neo_plantilla')
def png(filas, col):                                       # filas de letras; col: letra -> (r, g, b); '.' transparente
    w, h = len(filas[0]), len(filas); assert all(len(f) == w for f in filas), [len(f) for f in filas]
    crudo = b''.join(b'\0' + b''.join(bytes(col[c]) + b'\xff' if c != '.' else b'\0\0\0\0' for c in f) for f in filas)
    t = lambda n, d: struct.pack('>I', len(d)) + n + d + struct.pack('>I', zlib.crc32(n + d))
    return b'\x89PNG\r\n\x1a\n' + t(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + t(b'IDAT', zlib.compress(crudo, 9)) + t(b'IEND', b'')
def doble(f): return [''.join(c * 2 for c in l) for l in f for _ in (0, 1)]
CUERPO = ["....h..hh.h.....", "...hhhhhhhhh....", "..hhhhhhhhhhh...", "..hhhscsssssn...", "..hhsssnssnsn...", "...nsssnssns....", "...nsssssssn....", "....nnsssnn.....",
          "...nrryyyrrn....", "..nrrrryrrrrn...", "..nsnrrrrrnsn...", "...nnooooonn...."]
PIES = [["....nbbbbbn.....", "....nbbnbbn.....", "....nbbnbbn.....", "....nnnnnnnn...."], ["....nbbbbbn.....", "...nbbnnbbbn....", "..nbbn..nbbn....", "..nnnn...nnnn..."]]
def heroe():
    a, b = CUERPO + PIES[0], CUERPO + PIES[1]
    return png(doble([x + y for x, y in zip(a, b)]), dict(n=(24, 20, 37), r=(150, 84, 200), h=(122, 62, 34), s=(248, 196, 150), c=(255, 222, 186), o=(92, 58, 42), y=(255, 226, 110), b=(58, 70, 120)))
def suelo():
    f = ["ggGgggGggggGgggg", "gGggggggGgggggGg", "gggGgggGgggGgggg", "dgddggdddgddggdd", "ddtdddtddddtdddd"] + [''.join('t' if (x * 7 + y * 5) % 23 == 0 else 'e' if (x * 3 + y * 11) % 29 == 0 else 'd' for x in range(16)) for y in range(27)]
    return png(f, dict(g=(92, 184, 82), G=(150, 220, 110), d=(122, 78, 52), t=(160, 108, 70), e=(92, 58, 42)))
def letras():
    t = open(os.path.join(R, 'src/apps/pc_letra8.h'), encoding='utf-8').read(); t = t[t.index('PC_LETRA8[256][8]'):]
    L = [[int(x, 16) for x in m.split(',')] for m in re.findall(r'\{ ((?:0x[0-9A-Fa-f]{2},? ?){8})\}', t)]; assert len(L) == 256, len(L)
    f = [['.'] * 128 for _ in range(128)]
    for c in range(256):
        for y in range(8):
            for x in range(8):
                if L[c][y] >> (7 - x) & 1:
                    X, Y = c % 16 * 8, c // 16 * 8; f[Y + y][X + x] = 'w'
                    if x < 7 and y < 7 and f[Y + y + 1][X + x + 1] == '.' and not L[c][y + 1] >> (6 - x) & 1: f[Y + y + 1][X + x + 1] = 's'
    return png([''.join(x) for x in f], dict(w=(255, 255, 255), s=(30, 34, 60)))
A = []
for r, _, fs in sorted(os.walk(D)):
    for x in sorted(fs): p = os.path.join(r, x); A.append((os.path.relpath(p, D).replace(os.sep, '/'), open(p, 'rb').read()))
A += [('graficos/heroe.png', heroe()), ('graficos/letras.png', letras()), ('graficos/suelo.png', suelo())]
if '--saca' in sys.argv:
    b = sys.argv[sys.argv.index('--saca') + 1]
    for n, d in A: p = os.path.join(b, n); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(d)
    sys.exit(0)
o = '/* GENERADO por tools/neo_plantilla_hace.py desde src/apps/neo_plantilla: no editar aqui. SOMA_1408_NEOGEO_PROYECTO */\n#ifndef SOMA_NEO_PLANTILLA_H\n#define SOMA_NEO_PLANTILLA_H\n#include <stdint.h>\n'
for i, (n, d) in enumerate(A):
    o += '/* %s */\nstatic const uint8_t NEO_PL_%d[%d] = {\n%s };\n' % (n, i, len(d), '\n'.join('    ' + ','.join(str(x) for x in d[k:k + 40]) + ',' for k in range(0, len(d), 40)))
o += 'static const struct { const char *ruta; const uint8_t *d; uint32_t n; } NEO_PL[] = {\n%s\n};\n#define NEO_PL_N %d\n#endif\n' % ('\n'.join('    { "%s", NEO_PL_%d, %d },' % (n, i, len(d)) for i, (n, d) in enumerate(A)), len(A))
f = os.path.join(R, 'src/apps/neo_plantilla.h')
if '--comprueba' in sys.argv: ok = open(f).read() == o; print('neo_plantilla.h:', 'al dia' if ok else 'NO corresponde: python3 tools/neo_plantilla_hace.py'); sys.exit(not ok)
open(f, 'w').write(o); print(len(A), 'archivos,', sum(len(d) for _, d in A), 'bytes')
