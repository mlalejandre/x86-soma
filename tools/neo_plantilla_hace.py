#!/usr/bin/env python3
"""SOMA_1408_NEOGEO_PROYECTO, SOMA_1410_NEOGEO_MOTOR: mete el motor y las plantillas de los juegos de Neo Geo (src/apps/neo_motor: motor/ va en todos y,
ademas, la carpeta de la plantilla que se elija) en src/apps/neo_plantilla.h, comprimido. Los dibujos y los sonidos los hace tools/neo_arte.py.
    --comprueba: dice si esta al dia.   --saca PLANTILLA CARPETA [NOMBRE]: escribe un proyecto nuevo en una carpeta."""
import os, re, struct, sys, zlib
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); D = os.path.join(R, 'src/apps/neo_motor'); H = os.path.join(R, 'src/apps/neo_plantilla.h')
A = []
for r, _, fs in sorted(os.walk(D)):
    for x in sorted(fs): p = os.path.join(r, x); A.append((os.path.relpath(p, D).replace(os.sep, '/'), open(p, 'rb').read()))
if '--saca' in sys.argv:
    i = sys.argv.index('--saca'); pl, b = sys.argv[i + 1], sys.argv[i + 2]; nom = (sys.argv[i + 3] if len(sys.argv) > i + 3 else os.path.basename(b)).encode(); assert os.path.isdir(os.path.join(D, pl)), pl
    for n, d in A:
        c, q = n.split('/', 1)
        if c == 'motor' and pl != 'ensamblador': q = n
        elif c != pl: continue
        p = os.path.join(b, q); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(d.replace(b'%NOMBRE%', nom))
    sys.exit(0)
crudo = b''.join(n.encode() + b'\0' + struct.pack('<I', len(d)) + d for n, d in A)
if '--comprueba' in sys.argv:
    t = open(H).read(); z = bytes(int(x) for x in re.findall(r'\d+', t[t.index('NEO_PLZ['):].split('{', 1)[1].split('}')[0])); ok = zlib.decompress(z, -15) == crudo
    print('neo_plantilla.h:', 'al dia' if ok else 'NO corresponde: python3 tools/neo_plantilla_hace.py'); sys.exit(not ok)
c = zlib.compressobj(9, zlib.DEFLATED, -15); z = c.compress(crudo) + c.flush()
open(H, 'w').write('/* GENERADO por tools/neo_plantilla_hace.py desde src/apps/neo_motor: no editar aqui. SOMA_1408_NEOGEO_PROYECTO\n * Comprimido (deflate). Dentro, uno detras de otro: el nombre acabado en 0, el tamano (4 bytes) y los bytes */\n#ifndef SOMA_NEO_PLANTILLA_H\n#define SOMA_NEO_PLANTILLA_H\n#include <stdint.h>\n'
    '#define NEO_PL_TAM %du\n#define NEO_PL_N %d\nstatic const uint8_t NEO_PLZ[%d] = {\n%s };\n#endif\n' % (len(crudo), len(A), len(z), '\n'.join(','.join(str(x) for x in z[k:k + 60]) + ',' for k in range(0, len(z), 60))))
print(len(A), 'archivos,', len(crudo), 'bytes,', len(z), 'comprimidos')
