#!/usr/bin/env python3
"""SOMA_704_COLECOVISION: cartucho de prueba (grafico II, sprites, tono, mandos y teclado, NMI de video).
Fuente: tests/asm/cv_704.s (se rehace con el ensamblador y tools/rom_prueba_py.py)."""
import sys
HEX = (
    "55aa00000000000000004980c90000c90000c90000c90000c90000c90000c90000c339807dd3bf7cf640d3bfc9cd248078d3be1b7ab320f8c9f5dbbf"
    "3201603a00603c320060f1ed4521cb8006080e807ed3bf79d3bf230c10f62100001100400600cd2d8021080011080006f0cd2d802108201108000686"
    "cd2d8021001811080006ffcd2d802100381100030601cd2d8021003bcd248021d38006097ed3be2310fa3e8ed3ff3e0fd3ff3e90d3ff3ee0d3bf3e81"
    "d3bfd3c0dbfc320360dbff320560d380dbfc32046018eb02a00eff037603046364000f63640002d0"
)
def rom():
    d = bytes.fromhex(HEX)
    return d + b"\xff" * (8192 - len(d))
if __name__ == "__main__":
    open(sys.argv[1], "wb").write(rom())
