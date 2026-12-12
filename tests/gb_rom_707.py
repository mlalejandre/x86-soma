#!/usr/bin/env python3
"""SOMA_707_GAMEBOY: cartucho de prueba de la Game Boy y la Color (fondo, sprite, cuadros, temporizador, mando y un la de 440 Hz).
Fuente: tests/asm/gb_707.s (se rehace con el ensamblador y tools/rom_prueba_py.py)."""
import sys
HEX = (
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffc31202ffffffffffffffffffffffffffc31c02ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffff00c35001ceed6666cc0d000b03730083000c000d0008111f8889000edccc6ee6ddddd999bbbb67636e0eeccc"
    "dddc999fbbb9333e534f4d4120505255454241ffffffff80ffffff000000ffffff62fffff331feffea04c0f044fe9038faafe04021108006083ef022"
    "af220520f821208006103eff220520fc2100980100043e01220b78b120f82100fe06a0af220520fc2100fe3e5822223e0222af773ee4e047e0483e80"
    "e0683effe0693e7fe0693e1fe069afe0693e86e06a3ee0e06b3e03e06bafe0063e04e0073e80e0263effe0253e77e0243e80e0163ef0e0173ed6e018"
    "3e86e019afea00c0ea01c03e05eaffffafe00f3e93e040fb3e20e000f000f000ea02c03e10e000f000f000ea03c0760018e6f5fa00c03cea00c0f1d9"
    "f5fa01c03cea01c0f1d9"
)
def rom():
    d = bytes.fromhex(HEX)
    return d + b"\xff" * (32768 - len(d))
if __name__ == "__main__":
    open(sys.argv[1], "wb").write(rom())
