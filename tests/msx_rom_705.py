#!/usr/bin/env python3
"""SOMA_705_MSX: cartucho de prueba (grafico II, sprites, tono del AY, teclado, joystick y el gancho H.TIMI).
Fuente: tests/asm/msx_705.s (se rehace con el ensamblador y tools/rom_prueba_py.py)."""
import sys
HEX = (
    "414230400000000000000000000000007dd3997cf640d399c9cd104078d3981b7ab320f8c9d3a07bd3a1c92100e034c9f321d94006080e807ed39979"
    "d399230c10f62100001100400600cd194021080011080006f0cd19402108201108000686cd194021001811080006ffcd19402100381100030601cd19"
    "4021003bcd104021e14006097ed3982310fa3e001efecd25403e011e00cd25403e071ebecd25403e081e0fcd25403ec3329ffd212b4022a0fd3ee0d3"
    "993e81d399fbdbaae6f0f608d3aadba93201e03e0f1e8fcd25403e0ed3a0dba23202e018e102a00eff037603046364000f63640002d0"
)
def rom():
    d = bytes.fromhex(HEX)
    return d + b"\xff" * (16384 - len(d))
if __name__ == "__main__":
    open(sys.argv[1], "wb").write(rom())
