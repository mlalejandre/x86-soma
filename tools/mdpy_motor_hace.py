#!/usr/bin/env python3
"""SOMA_723_CREADOR_MD: ensambla el motor de los juegos de Mega Drive (src/apps/mdpy_motor.s, m68k-linux-gnu-as) y lo escribe como
tabla de C en src/apps/mdpy_motor.h (compilar SOMA no necesita el ensamblador).
    python3 tools/mdpy_motor_hace.py [carpeta_temporal]"""
import os, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
os.makedirs(T, exist_ok=True)
def r(*c): subprocess.check_call(list(c))
r('m68k-linux-gnu-as', '-m68000', os.path.join(RAIZ, 'src', 'apps', 'mdpy_motor.s'), '-o', T + '/m.o')
r('m68k-linux-gnu-ld', '-N', '-e', '0', '-Ttext', '0', T + '/m.o', '-o', T + '/m.elf')
r('m68k-linux-gnu-objcopy', '-O', 'binary', T + '/m.elf', T + '/m.bin')
b = open(T + '/m.bin', 'rb').read()
assert len(b) < 0x8000, 'el motor no cabe antes de 0x8000'
l = ['/* SOMA_723_CREADOR_MD: el motor de los juegos (src/apps/mdpy_motor.s), ensamblado por tools/mdpy_motor_hace.py. No editar. */',
     '#ifndef SOMA_MDPY_MOTOR_H', '#define SOMA_MDPY_MOTOR_H', '#define MDPY_MOTOR_TAM %du' % len(b), 'static const unsigned char MDPY_MOTOR[%d] = {' % len(b)]
for i in range(0, len(b), 20): l.append('    ' + ', '.join('0x%02x' % x for x in b[i:i + 20]) + ',')
l += ['};', '#endif', '']
open(os.path.join(RAIZ, 'src', 'apps', 'mdpy_motor.h'), 'w').write('\n'.join(l))
print('src/apps/mdpy_motor.h: %d bytes' % len(b))
