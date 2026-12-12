#!/usr/bin/env python3
"""SOMA_716_MEGACD: rehace el IP y el SP del disco de prueba (tests/asm/mcd_716_ip.s y mcd_716_sp.s) con m68k-linux-gnu-as y los
pone en tests/mcd_disco_716.py (no hace falta el ensamblador para pasar las pruebas).
    python3 tests/asm/mcd_716_hace.py carpeta_temporal"""
import os, re, subprocess, sys
T = sys.argv[1]; os.makedirs(T, exist_ok=True)
def r(*c): subprocess.check_call(list(c))
hx = {}
for nom, org in (('ip', '0xFF0000'), ('sp', '0x6000')):
    r('m68k-linux-gnu-as', '-m68000', 'tests/asm/mcd_716_%s.s' % nom, '-o', T + '/%s.o' % nom)
    r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', org, T + '/%s.o' % nom, '-o', T + '/%s.elf' % nom)
    r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/%s.elf' % nom, T + '/%s.bin' % nom)
    h = open(T + '/%s.bin' % nom, 'rb').read().hex()
    hx[nom] = '\n'.join('    "%s"' % h[i:i + 120] for i in range(0, len(h), 120))
g = 'tests/mcd_disco_716.py'
s = open(g).read()
for nom in ('IP', 'SP'):
    s = re.sub(nom + r' = \((?:\n\s*"[0-9a-f]*")*\n\)', lambda m: nom + ' = (\n' + hx[nom.lower()] + '\n)', s)
open(g, 'w').write(s)
print(g)
