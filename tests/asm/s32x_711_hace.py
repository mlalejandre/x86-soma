#!/usr/bin/env python3
"""SOMA_711_32X: rehace el cartucho de prueba del 32X (tests/s32x_rom_711.py) y el programa de prueba del SH-2
(tests/s32x_cpu_711.py) con sh4-linux-gnu-gcc/as/ld y m68k-linux-gnu-as (no hacen falta para pasar las pruebas).
    python3 tests/asm/s32x_711_hace.py carpeta_temporal"""
import os, subprocess, sys
T = sys.argv[1]; os.makedirs(T, exist_ok=True)
A = 'tests/asm/'
def r(*c): subprocess.check_call(list(c))
def gcc(src, dst):
    r('sh4-linux-gnu-gcc', '-mb', '-m4-nofpu', '-mdiv=call-div1', '-O2', '-ffreestanding', '-fno-builtin', '-S', src, '-o', T + '/x.s')
    open(dst, 'w').write(open(A + 's32x_mac_711.s').read() + open(T + '/x.s').read())
def asm(src, dst): r('sh4-linux-gnu-as', '-big', '--isa=sh2', src, '-o', dst)
def sim(elf):
    out = subprocess.check_output(['sh4-linux-gnu-nm', elf]).decode()
    return {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}
# el procesador
gcc('tests/gba_cpu_710_prog.c', T + '/p.s')
asm(A + 's32x_cpu_711.s', T + '/a.o'); asm(A + 's32x_ayuda_711.s', T + '/y.o'); asm(T + '/p.s', T + '/p.o')
r('sh4-linux-gnu-ld', '-N', '-EB', '-Ttext', '0x06000000', '-e', '_start', T + '/a.o', T + '/y.o', T + '/p.o', '-o', T + '/cpu.elf')
r('sh4-linux-gnu-objcopy', '-O', 'binary', T + '/cpu.elf', T + '/cpu.bin')
# el cartucho
gcc(A + 's32x_711.c', T + '/c.s')
asm(A + 's32x_711_sh.s', T + '/s.o'); asm(T + '/c.s', T + '/c.o')
r('sh4-linux-gnu-ld', '-N', '-EB', '-Ttext', '0x06000000', '-e', '_start', T + '/s.o', T + '/y.o', T + '/c.o', T + '/p.o', '-o', T + '/sh.elf')
r('sh4-linux-gnu-objcopy', '-O', 'binary', T + '/sh.elf', T + '/sh.bin')
r('m68k-linux-gnu-as', '-m68000', A + 's32x_711_68k.s', '-o', T + '/g.o')
r('m68k-linux-gnu-ld', '-N', '-Ttext', '0', T + '/g.o', '-o', T + '/g.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/g.elf', T + '/g.bin')
s = sim(T + '/sh.elf'); sh = open(T + '/sh.bin', 'rb').read(); g = bytearray(open(T + '/g.bin', 'rb').read())
assert len(g) == 0x2000, len(g)
g[0x3DC:0x3E8] = (len(sh) + 3 & ~3).to_bytes(4, 'big') + s['m_inicio'].to_bytes(4, 'big') + s['s_inicio'].to_bytes(4, 'big')
rom = bytes(g) + sh
rom += b'\xff' * (0x10000 - len(rom))
suma = sum(int.from_bytes(rom[i:i + 2], 'big') for i in range(0x200, len(rom), 2)) & 0xFFFF
rom = rom[:0x18E] + suma.to_bytes(2, 'big') + rom[0x190:]
open(T + '/prueba.32x', 'wb').write(rom)
r('python3', 'tools/rom_prueba_py.py', T + '/prueba.32x', '0x10000', 'tests/s32x_rom_711.py',
  'SOMA_711_32X: el cartucho de prueba del 32X (68000 y los dos SH-2).\n    python3 tests/s32x_rom_711.py salida.32x',
  'tests/asm/s32x_711_68k.s, s32x_711_sh.s, s32x_711.c (tests/asm/s32x_711_hace.py)')
c = open(T + '/cpu.bin', 'rb').read().hex()
open('tests/s32x_cpu_711.py', 'w').write('#!/usr/bin/env python3\n"""SOMA_711_32X: el programa de prueba del SH-2 (tests/gba_cpu_710_prog.c con tests/asm/s32x_cpu_711.s; se rehace con\ntests/asm/s32x_711_hace.py), cargado en 0x06000000.\n    python3 tests/s32x_cpu_711.py salida.bin"""\nimport sys\nHEX = (\n' + ''.join('    "%s"\n' % c[i:i + 120] for i in range(0, len(c), 120)) + ')\nif __name__ == "__main__":\n    open(sys.argv[1], "wb").write(bytes.fromhex(HEX))\n')
print('sh2:', len(sh), 'bytes; cpu:', len(c) // 2, 'bytes;', hex(s['m_inicio']), hex(s['s_inicio']))
