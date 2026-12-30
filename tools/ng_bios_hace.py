#!/usr/bin/env python3
"""SOMA_1402_NEOGEO_BIOS: ensambla la BIOS de Neo Geo de SOMA (src/apps/ng_bios.s, m68k-linux-gnu-as) y la escribe como tabla de C en
src/apps/ng_bios.h (compilar SOMA no necesita el ensamblador).
    python3 tools/ng_bios_hace.py [carpeta_temporal]      (--comprueba: dice si ng_bios.h es la de ng_bios.s; 2 si no hay ensamblador)"""
import os, shutil, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = [a for a in sys.argv[1:] if a != '--comprueba']
if not shutil.which('m68k-linux-gnu-as'):
    print('ng_bios: falta m68k-linux-gnu-as (apt install binutils-m68k-linux-gnu)'); sys.exit(2)
T = args[0] if args else tempfile.mkdtemp()
os.makedirs(T, exist_ok=True)
def r(*c): subprocess.check_call(list(c))
r('m68k-linux-gnu-as', '-m68000', os.path.join(RAIZ, 'src', 'apps', 'ng_bios.s'), '-o', T + '/b.o')
r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', '0xC00000', T + '/b.o', '-o', T + '/b.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/b.elf', T + '/b.bin')
b = open(T + '/b.bin', 'rb').read()
assert len(b) < 0x4000, 'la BIOS pasa de 16 KB'
l = ['/* SOMA_1402_NEOGEO_BIOS: la BIOS de Neo Geo de SOMA (src/apps/ng_bios.s), ensamblada por tools/ng_bios_hace.py. No editar. */',
     '#ifndef SOMA_NG_BIOS_H', '#define SOMA_NG_BIOS_H', '#define NG_BIOS_SOMA_TAM %du' % len(b), 'static const unsigned char NG_BIOS_SOMA[%d] = {' % len(b)]
for i in range(0, len(b), 20): l.append('    ' + ', '.join('0x%02x' % x for x in b[i:i + 20]) + ',')
l += ['};', '#endif', '']
h = os.path.join(RAIZ, 'src', 'apps', 'ng_bios.h'); t = '\n'.join(l)
if '--comprueba' in sys.argv:
    ok = os.path.exists(h) and open(h).read() == t
    print('ng_bios.h:', 'es la de ng_bios.s' if ok else 'NO es la de ng_bios.s (python3 tools/ng_bios_hace.py)'); sys.exit(0 if ok else 1)
open(h, 'w').write(t)
print('src/apps/ng_bios.h: %d bytes' % len(b))
