#!/usr/bin/env python3
"""SOMA_703_SG1000: ROM de prueba de la SG-1000 (modo grafico II, dos sprites que chocan, un tono, mandos, NMI y la RAM del cartucho).
Fuente: tests/asm/sg_703.s (se rehace con el ensamblador y tools/rom_prueba_py.py)."""
import sys
HEX = (
    "f331f0c7ed56c38600fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff5dbbf32"
    "01c03a00c03c3200c0f1fbed4dfffffffffffffffffffffffffffffffffffffffffffffffffffffffffff53a02c03c3202c0f1ed457dd3bf7cf640d3"
    "bfc9cd710078d3be1b7ab320f8c9210c0106080e807ed3bf79d3bf230c10f62100001100400600cd7a0021080011080006f0cd7a0021082011080006"
    "86cd7a0021001811080006ffcd7a002100381100030601cd7a0021003bcd710021140106097ed3be2310fa3e8ed37f3e0fd37f3e90d37f3ee0d3bf3e"
    "81d3bffbdbdc3203c0dbdd3204c03a00c03200803a00803205c018e802a00eff037603046364000f63640002d0"
)
def rom():
    d = bytes.fromhex(HEX)
    return d + b"\xff" * (8192 - len(d))
if __name__ == "__main__":
    open(sys.argv[1], "wb").write(rom())
