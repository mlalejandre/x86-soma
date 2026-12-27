#!/usr/bin/env python3
"""SOMA_1251_LISA: junta la ROM de prueba del Lisa en tests/lisa_rom_1251.dat. Hace falta gcc para m68k (gcc-m68k-linux-gnu). No lleva nada de Apple."""
import os, subprocess, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
with tempfile.TemporaryDirectory() as t:
    f = lambda n: os.path.join(t, n)
    subprocess.check_call(['m68k-linux-gnu-gcc', '-m68000', '-Os', '-std=gnu11', '-ffreestanding', '-fno-builtin', '-fomit-frame-pointer', '-fno-asynchronous-unwind-tables', '-fno-stack-protector', '-fno-tree-loop-distribute-patterns', '-fno-delete-null-pointer-checks', '-fno-pic', '-w', '-c', '-o', f('o'), os.path.join(D, 'lisa_rom_1251.c')])
    open(f('l'), 'w').write('SECTIONS { . = 0xFE0000; .t : { *(.vec) *(.text*) *(.rodata*) } . = 0x3000; .b (NOLOAD) : { *(.data*) *(.bss*) } /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) } }')
    subprocess.check_call(['m68k-linux-gnu-ld', '-T', f('l'), '-o', f('e'), f('o')]); subprocess.check_call(['m68k-linux-gnu-objcopy', '-O', 'binary', '-j', '.t', f('e'), f('b')]); b = open(f('b'), 'rb').read()
    print(subprocess.check_output(['m68k-linux-gnu-nm', f('e')], text=True) if os.environ.get('SIM') else '', end='')
assert len(b) < 16384; open(os.path.join(R, 'tests/lisa_rom_1251.dat'), 'wb').write(b); print('ROM de prueba: %d bytes' % len(b))
