#!/usr/bin/env python3
"""SOMA_1244_MAC_LC: junta las ROM de prueba de la familia LC y de los del 68040 (SOMA_1249_MAC_QUADRA) en tests/mac_rom_1244.dat y mac_rom_1249.dat. Hace falta gcc para m68k (gcc-m68k-linux-gnu). No lleva nada de Apple."""
import os, subprocess, tempfile
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(D))
for N, CPU in (('1244', '-m68030'), ('1249', '-m68040')):
  with tempfile.TemporaryDirectory() as t:
      f = lambda n: os.path.join(t, n)
      subprocess.check_call(['m68k-linux-gnu-gcc', CPU, '-Os', '-std=gnu11', '-ffreestanding', '-fno-builtin', '-fomit-frame-pointer', '-mpcrel', '-fno-asynchronous-unwind-tables', '-fno-stack-protector', '-fno-tree-loop-distribute-patterns', '-fno-delete-null-pointer-checks', '-w', '-c', '-o', f('o'), os.path.join(D, 'mac_rom_%s.c' % N)])
      open(f('l'), 'w').write('SECTIONS { . = 0; .t : { *(.vec) *(.text*) *(.rodata*) } . = 0x5000; .b (NOLOAD) : { *(.data*) *(.bss*) } /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) } }')
      lib = subprocess.check_output(['m68k-linux-gnu-gcc', CPU, '-print-libgcc-file-name'], text=True).strip()
      subprocess.check_call(['m68k-linux-gnu-ld', '-T', f('l'), '-o', f('e'), f('o'), lib]); subprocess.check_call(['m68k-linux-gnu-objcopy', '-O', 'binary', '-j', '.t', f('e'), f('b')]); b = open(f('b'), 'rb').read()
  open(os.path.join(R, 'tests/mac_rom_%s.dat' % N), 'wb').write(b); print('ROM de prueba: %d bytes' % len(b))
