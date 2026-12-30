#!/usr/bin/env python3
"""SOMA_1402_NEOGEO_BIOS: rehace tests/ng_cart_1402.h (el cartucho que prueba la BIOS de SOMA) desde tests/asm/ng_1402.s con m68k-linux-gnu-as.
    python3 tests/asm/ng_1402_hace.py [carpeta_temporal]"""
import os, re, subprocess, sys, tempfile
T = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(); os.makedirs(T, exist_ok=True)
D = os.path.dirname(os.path.abspath(__file__))
def r(*c): subprocess.check_call(list(c))
r('m68k-linux-gnu-as', '-m68000', D + '/ng_1402.s', '-o', T + '/c.o')
r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', '0', T + '/c.o', '-o', T + '/c.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/c.elf', T + '/c.bin')
b = open(T + '/c.bin', 'rb').read()
sim = {n: int(a, 16) for a, _, n in re.findall(r'^([0-9a-f]+) (\w) (\w+)$', subprocess.check_output(['m68k-linux-gnu-nm', T + '/c.elf'], text=True), re.M)}
l = ['/* SOMA_1402_NEOGEO_BIOS: tests/asm/ng_1402.s, por tests/asm/ng_1402_hace.py. No editar. */', '#define CART_AQUI 0x%Xu' % sim['aqui'], '#define CART_LISTA 0x%Xu' % sim['lista'],
     'static const unsigned char CART[%d] = {' % len(b)]
l += ['    ' + ', '.join('0x%02x' % x for x in b[i:i + 20]) + ',' for i in range(0, len(b), 20)] + ['};', '']
open(os.path.join(D, '..', 'ng_cart_1402.h'), 'w').write('\n'.join(l)); print(len(b), 'bytes')
