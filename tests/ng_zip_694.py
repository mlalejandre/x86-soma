#!/usr/bin/env python3
"""SOMA_694_NEOGEO_ZIP: el juego de prueba del 692 como lo guardaria MAME: un .zip con un archivo por chip (P con los bytes de cada
palabra cambiados, C desentrelazada en c1/c2) y la BIOS de prueba en un neogeo.zip con sfix y sm1 de relleno.
    python3 tests/ng_zip_694.py juego.neo bios.rom prueba.zip neogeo.zip"""
import struct, sys, zipfile

def main(neo, bios, salida, salida_bios):
    d = open(neo, 'rb').read()
    p, s, m, v1, v2, c = struct.unpack_from('<IIIIII', d, 4)
    o = 4096
    P = d[o:o + p]; o += p
    S = d[o:o + s]; o += s
    M = d[o:o + m]; o += m
    o += v1 + v2
    C = d[o:o + c]
    swap = lambda b: b''.join(bytes((b[i + 1], b[i])) for i in range(0, len(b), 2))
    V = bytes((i * 7) & 255 for i in range(0x4000))          # una ROM V cualquiera (el juego no la usa)
    with zipfile.ZipFile(salida, 'w', zipfile.ZIP_DEFLATED) as z:   # por orden alfabetico, como MAME
        z.writestr('692-c1.c1', C[0::2]); z.writestr('692-c2.c2', C[1::2])
        z.writestr('692-m1.m1', M)
        z.writestr('692-p1.p1', swap(P[:0x80000])); z.writestr('692-p2.sp2', swap(P[0x80000:]))
        z.writestr('692-s1.s1', S)
        z.writestr('692-v1.v1', V[:0x2000]); z.writestr('692-v2.v2', V[0x2000:])
    with zipfile.ZipFile(salida_bios, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('000-lo.lo', bytes(0xFF00) + bytes(range(256)))   # SOMA_1400: la tabla 255 (sin contraer) tiene que ser la identidad
        z.writestr('neo-epo.bin', open(bios, 'rb').read())
        z.writestr('sp-s2.sp1', open(bios, 'rb').read())   # SOMA_724_BARRAS_NEOGEO: y la del MVS, como el neogeo.zip de MAME
        z.writestr('sfix.sfix', bytes(0x20000))
        z.writestr('sm1.sm1', bytes(0x20000))

if __name__ == '__main__':
    main(*sys.argv[1:5])
