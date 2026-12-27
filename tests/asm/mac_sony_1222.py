#!/usr/bin/env python3
"""SOMA_1222_MAC: junta el controlador de discos y lo deja en src/apps/mac_sony.h. Hacen falta las binutils de m68k (binutils-m68k-linux-gnu)."""
import os, subprocess, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
with tempfile.TemporaryDirectory() as t:
    f = lambda n: os.path.join(t, n)
    subprocess.check_call(['m68k-linux-gnu-as', '-m68000', '-o', f('o'), os.path.join(D, 'mac_sony_1222.s')])
    subprocess.check_call(['m68k-linux-gnu-ld', '-Ttext=0xF40000', '--oformat', 'binary', '-e', '0', '-o', f('b'), f('o')]); b = open(f('b'), 'rb').read()
b += b'\0' * (len(b) & 1)
with open(os.path.join(R, 'src/apps/mac_sony.h'), 'w') as o:
    o.write('/* SOMA_1222_MAC: generado por tests/asm/mac_sony_1222.py: el controlador de discos que sustituye al de la ROM. Entradas cada 4 bytes: abrir, leer y escribir, control, estado, cerrar */\nstatic const unsigned char MAC_SONY[%d] = {\n' % len(b))
    for i in range(0, len(b), 24): o.write('    ' + ', '.join('0x%02X' % x for x in b[i:i + 24]) + ',\n')
    o.write('};\n')
print('mac_sony: %d bytes' % len(b))
