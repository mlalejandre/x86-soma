#!/usr/bin/env python3
"""SOMA_1221_PC_VOODOO: junta VUDU.COM y deja sus bytes en src/apps/pc_vudu_com.h. Hacen falta nasm y un gcc que sepa -m32 (sin sus bibliotecas).
    python3 tests/asm/pc_vudu_1221.py [VUDU.COM]"""
import os, subprocess, sys, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
with tempfile.TemporaryDirectory() as t:
    f = lambda n: os.path.join(t, n); c = subprocess.check_call
    c(['nasm', '-f', 'bin', '-o', f('a'), os.path.join(D, 'pc_vudu_1221.asm')])
    c(['gcc', '-m32', '-march=pentium', '-mno-sse', '-mno-mmx', '-std=gnu11', '-Os', '-ffast-math', '-ffreestanding', '-fno-pic', '-fno-pie', '-fno-stack-protector', '-fno-asynchronous-unwind-tables', '-fcf-protection=none', '-fno-builtin', '-Wall', '-Wextra', '-c', '-o', f('c.o'), os.path.join(D, 'pc_vudu_1221.c')])
    open(f('l'), 'w').write('SECTIONS { . = 0x400; .t : { *(.text.0) *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) } /DISCARD/ : { *(.note*) *(.comment*) } }')
    c(['ld', '-m', 'elf_i386', '-T', f('l'), '--oformat', 'binary', '-o', f('b'), f('c.o')])
    b = open(f('a'), 'rb').read() + open(f('b'), 'rb').read()
if len(sys.argv) > 1: open(sys.argv[1], 'wb').write(b)
with open(os.path.join(R, 'src/apps/pc_vudu_com.h'), 'w') as o:
    o.write('/* SOMA_1221_PC_VOODOO: generado por tests/asm/pc_vudu_1221.py: VUDU.COM, la demostracion de la Voodoo */\nstatic const unsigned char PC_VUDUCOM[%d] = {\n' % len(b))
    for i in range(0, len(b), 24): o.write('    ' + ', '.join('0x%02X' % x for x in b[i:i + 24]) + ',\n')
    o.write('};\n')
print('VUDU.COM: %d bytes' % len(b))
