#!/usr/bin/env python3
"""SOMA_1226_MAC_IICX: junta la ROM de prueba de los Mac II en tests/mac_rom_1226.dat. Hace falta gcc para m68k (gcc-m68k-linux-gnu). No lleva nada de Apple."""
import os, subprocess, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
with tempfile.TemporaryDirectory() as t:
    f = lambda n: os.path.join(t, n)
    subprocess.check_call(['m68k-linux-gnu-gcc', '-m68030', '-m68881', '-Os', '-std=gnu11', '-ffreestanding', '-fno-builtin', '-fomit-frame-pointer', '-fno-pic', '-fno-asynchronous-unwind-tables', '-fno-stack-protector', '-fno-tree-loop-distribute-patterns', '-fno-delete-null-pointer-checks', '-w', '-c', '-o', f('o'), os.path.join(D, 'mac_rom_1226.c')])
    open(f('l'), 'w').write('SECTIONS { . = 0x40800000; .t : { *(.vec) *(.text*) *(.rodata*) } . = 0x5000; .b (NOLOAD) : { *(.data*) *(.bss*) } /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) } }')
    lib = subprocess.check_output(['m68k-linux-gnu-gcc', '-m68030', '-print-libgcc-file-name'], text=True).strip()
    subprocess.check_call(['m68k-linux-gnu-ld', '-T', f('l'), '-o', f('e'), f('o'), lib]); subprocess.check_call(['m68k-linux-gnu-objcopy', '-O', 'binary', '-j', '.t', f('e'), f('b')]); b = open(f('b'), 'rb').read()
open(os.path.join(R, 'tests/mac_rom_1226.dat'), 'wb').write(b); print('ROM de prueba: %d bytes' % len(b))
