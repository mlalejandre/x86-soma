#!/usr/bin/env python3
"""SOMA_1250_AP1_MONITOR: ensambla el monitor del Apple 1 (con ca65 y ld65, del paquete cc65) y lo pone en src/apps/ap1_monitor.inc."""
import os, subprocess, sys, tempfile
A = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(A))
with tempfile.TemporaryDirectory() as d:
    open(f'{d}/m.cfg', 'w').write('MEMORY { R: start=$FF00, size=$100, file=%O; }\nSEGMENTS { CODE: load=R, type=ro; }\n')
    subprocess.check_call(['ca65', f'{A}/ap1_monitor_1250.s', '-o', f'{d}/m.o']); subprocess.check_call(['ld65', '-C', f'{d}/m.cfg', f'{d}/m.o', '-o', f'{d}/m.bin']); b = open(f'{d}/m.bin', 'rb').read()
if len(b) != 256: sys.exit(f'mide {len(b)} bytes y tienen que ser 256')
open(f'{R}/src/apps/ap1_monitor.inc', 'w').write('/* SOMA_1250_AP1_MONITOR: lo hace tests/asm/ap1_monitor_1250.py */\n' + ''.join('    ' + ' '.join(f'0x{v:02X},' for v in b[i:i + 16]) + '\n' for i in range(0, 256, 16)))
