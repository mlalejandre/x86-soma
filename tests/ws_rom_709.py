#!/usr/bin/env python3
"""SOMA_709_WONDERSWAN: cartucho de prueba de la WonderSwan y la Color (plano, sprite, retrazados, temporizador, cruces y un la de 440 Hz).
Fuente: tests/asm/ws_709.asm (se rehace con el ensamblador y tools/rom_prueba_py.py)."""
import sys
HEX = (
    "fa31c08ed88ec08ed0bc0020e4a0a20218b0f0e61cb048e61db010e620e630b032e621e631bf1020b90800c705f00083c702e2f7bf2020b90800c705"
    "ffff83c702e2f7bf0010b90004b80100f3abc706001c0220c606021c3cc606031c64b002e607b00ee60430c0e605b001e606f6060218027416b080e6"
    "60c70600feff0fc70602fe000fc70606fff000b005e600b001e614c70638001301c7063a0000f0c7063c001e01c7063e0000f0b008e6b0b00ae6a430"
    "c0e6a5b003e6a2c70600180000c70606180000bf8003b90800b0fff3aab9080030c0f3aab00ee68fb026e680b007e681b0ffe688b001e690b009e691"
    "b0c0e6b2fbf4b020e6b5e4b5a20418b010e6b5e4b5a20818b040e6b5e4b5a20518ebe250ff060018b040e6b658cf50ff060618b080e6b658cf"
)
COLA = "ea000000f00042010100000004000000"
def rom():
    d = bytes.fromhex(HEX)
    c = bytes.fromhex(COLA)
    return d + b"\xff" * (65536 - len(d) - len(c)) + c
if __name__ == "__main__":
    open(sys.argv[1], "wb").write(rom())
