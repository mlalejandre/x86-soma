#!/usr/bin/env python3
"""SOMA_710_GBA: pone la suma de la cabecera (0xBD) de una ROM de Game Boy Advance.
    python3 tools/gba_suma.py rom.gba"""
import sys
d = bytearray(open(sys.argv[1], 'rb').read())
s = 0
for i in range(0xA0, 0xBD):
    s = (s - d[i]) & 255
d[0xBD] = (s - 0x19) & 255
open(sys.argv[1], 'wb').write(d)
