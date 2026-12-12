#!/usr/bin/env python3
"""SOMA_703_SG1000: de Intel HEX (lo que sacan sdldz80 y otros enlazadores) a binario, para las ROM de prueba de las consolas.
    python3 tools/ihx_a_bin.py entrada.ihx salida.bin TAMANO [BASE_HEX]
Lo que no esta en el .ihx queda a 0xFF, como en una EPROM vacia."""
import sys
def convierte(ihx, tam, base=0):
    d = bytearray(b'\xff' * tam)
    for l in open(ihx):
        l = l.strip()
        if not l.startswith(':'): continue
        c, a, ty = int(l[1:3], 16), int(l[3:7], 16), int(l[7:9], 16)
        if ty == 0:
            for i in range(c): d[a - base + i] = int(l[9 + 2 * i:11 + 2 * i], 16)
    return d
if __name__ == '__main__':
    open(sys.argv[2], 'wb').write(convierte(sys.argv[1], int(sys.argv[3], 0), int(sys.argv[4], 16) if len(sys.argv) > 4 else 0))
