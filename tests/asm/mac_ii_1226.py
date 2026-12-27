#!/usr/bin/env python3
"""SOMA_1226_MAC_IICX: junta lo que los Mac II de SOMA ejecutan propio y lo deja en src/apps/mac_ii_rom.h. Hacen falta las binutils de m68k (binutils-m68k-linux-gnu)."""
import os, subprocess, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
def junta(n, *op):
    with tempfile.TemporaryDirectory() as t:
        f = lambda x: os.path.join(t, x)
        subprocess.check_call(['m68k-linux-gnu-as', '-m68020', *op, '-o', f('o'), os.path.join(D, n)]); subprocess.check_call(['m68k-linux-gnu-ld', '-Ttext=0', '--oformat', 'binary', '-e', '0', '-o', f('b'), f('o')])
        s = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.check_output(['m68k-linux-gnu-nm', f('o')], text=True).splitlines() if len(l.split()) == 3}; b = open(f('b'), 'rb').read(); return b + b'\0' * (len(b) & 1), s
sony, _ = junta('mac_sony_1222.s', '--defsym', 'II=1'); video, s = junta('mac_ii_1226.s'); k = s['inicio']
with open(os.path.join(R, 'src/apps/mac_ii_rom.h'), 'w') as o:
    o.write('/* SOMA_1226_MAC_IICX: generado por tests/asm/mac_ii_1226.py: el controlador de discos (mac_sony_1222.s, con la llamada de los Mac II), el de la tarjeta de video y lo que hace la tarjeta al encender */\n')
    for n, b in (('MAI_SONY', sony), ('MAI_VIDEO', video[:k]), ('MAI_INICIO', video[k:])):
        o.write('static const unsigned char %s[%d] = {\n' % (n, len(b)))
        for i in range(0, len(b), 24): o.write('    ' + ', '.join('0x%02X' % x for x in b[i:i + 24]) + ',\n')
        o.write('};\n')
print('mac_ii: discos %d, video %d, inicio %d bytes' % (len(sony), k, len(video) - k))
