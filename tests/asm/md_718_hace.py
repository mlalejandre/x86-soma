#!/usr/bin/env python3
"""SOMA_718_MD_FLUIDEZ: rehace el codigo del cartucho de prueba (tests/asm/md_718.s) con m68k-linux-gnu-as y lo pone en
tests/md_rom_718.py (no hace falta el ensamblador para pasar las pruebas).
    python3 tests/asm/md_718_hace.py carpeta_temporal"""
import os, re, subprocess, sys
T = sys.argv[1]; os.makedirs(T, exist_ok=True)
def r(*c): subprocess.check_call(list(c))
r('m68k-linux-gnu-as', '-m68000', 'tests/asm/md_718.s', '-o', T + '/r.o')
r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', '0', T + '/r.o', '-o', T + '/r.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/r.elf', T + '/r.bin')
b = open(T + '/r.bin', 'rb').read()
assert len(b) == 0x11000, hex(len(b))
h = b[:0x10000].rstrip(b'\0').hex()
hx = '\n'.join('    "%s"' % h[i:i + 120] for i in range(0, len(h), 120))
g = 'tests/md_rom_718.py'
s = open(g).read()
s = re.sub(r'CODIGO = \((?:\n\s*"[0-9a-f]*")*\n\)', lambda m: 'CODIGO = (\n' + hx + '\n)', s)
open(g, 'w').write(s)
print(g)
