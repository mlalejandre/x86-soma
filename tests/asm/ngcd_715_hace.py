#!/usr/bin/env python3
"""SOMA_715_NEOGEO_CD: rehace el programa del disco de prueba (tests/asm/ngcd_715.s) con m68k-linux-gnu-as y lo pone en
tests/ngcd_disco_715.py (no hace falta el ensamblador para pasar las pruebas).
    python3 tests/asm/ngcd_715_hace.py carpeta_temporal"""
import os, re, subprocess, sys
T = sys.argv[1]; os.makedirs(T, exist_ok=True)
def r(*c): subprocess.check_call(list(c))
r('m68k-linux-gnu-as', '-m68000', 'tests/asm/ngcd_715.s', '-o', T + '/n.o')
r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', '0', T + '/n.o', '-o', T + '/n.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/n.elf', T + '/n.bin')
h = open(T + '/n.bin', 'rb').read().hex()
lin = '\n'.join('    "%s"' % h[i:i + 120] for i in range(0, len(h), 120))
g = 'tests/ngcd_disco_715.py'
s = open(g).read()
s = re.sub(r'PRG = \((?:\n\s*"[0-9a-f]*")*\n\)', lambda m: 'PRG = (\n' + lin + '\n)', s)
open(g, 'w').write(s)
print(g, len(h) // 2, 'bytes')
