#!/usr/bin/env python3
"""SOMA_703_SG1000: escribe el generador en Python de una ROM de prueba a partir del binario ensamblado, para que las pruebas no
necesiten el ensamblador (la fuente queda en tests/asm/). Guarda solo hasta el ultimo byte distinto de 0xFF.
    python3 tools/rom_prueba_py.py rom.bin TAMANO tests/x_rom_NNN.py "descripcion" tests/asm/x.s [COLA]
SOMA_706_PCENGINE: COLA (opcional) guarda tambien los ultimos COLA bytes (los vectores al final de la ROM)."""
import sys
b = open(sys.argv[1], 'rb').read(); tam = int(sys.argv[2], 0)
cola = int(sys.argv[6], 0) if len(sys.argv) > 6 else 0
fin = b[len(b) - cola:] if cola else b''
if cola: b = b[:len(b) - cola]
k = len(b)
while k and b[k - 1] == 0xFF: k -= 1
h = b[:k].hex()
lineas = [h[i:i + 120] for i in range(0, len(h), 120)]
src = sys.argv[5]
out = ['#!/usr/bin/env python3', '"""%s' % sys.argv[4], 'Fuente: %s (se rehace con el ensamblador y tools/rom_prueba_py.py)."""' % src,
       'import sys', 'HEX = (', *['    "%s"' % l for l in lineas], ')',
       *(['COLA = "%s"' % fin.hex()] if cola else []),
       'def rom():', '    d = bytes.fromhex(HEX)',
       *(['    c = bytes.fromhex(COLA)', '    return d + b"\\xff" * (%d - len(d) - len(c)) + c' % tam] if cola else
         ['    return d + b"\\xff" * (%d - len(d))' % tam]),
       'if __name__ == "__main__":', '    open(sys.argv[1], "wb").write(rom())', '']
open(sys.argv[3], 'w').write('\n'.join(out))
