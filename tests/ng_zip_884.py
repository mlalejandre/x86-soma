#!/usr/bin/env python3
"""SOMA_884_NEOGEO_ZIP: variantes del .zip de prueba del 694 como las que circulan: un texto delante y los chips con '_' y extension
.rom ("prueba_p1.rom"); y un .zip con una ROM de MSX de verdad (tiene que seguir siendo de MSX).
    python3 tests/ng_zip_884.py prueba_694.zip variante.zip msx.zip"""
import sys, zipfile

def main():
    ent, sal, msx = sys.argv[1], sys.argv[2], sys.argv[3]
    with zipfile.ZipFile(ent) as z, zipfile.ZipFile(sal, 'w', zipfile.ZIP_DEFLATED) as o:
        o.writestr('leeme.txt', b'juego de prueba\n')
        for n in z.namelist():
            chipn = n.split('-', 1)[1].split('.')[0]          # c1, p1, p2...
            ext = n.rsplit('.', 1)[1]
            if ext == 'sp2': chipn = 'p2'
            o.writestr('prueba_%s.rom' % chipn, z.read(n))
    rom = bytearray(0x4000); rom[0:2] = b'AB'; rom[2:4] = b'\x10\x40'
    with zipfile.ZipFile(msx, 'w', zipfile.ZIP_DEFLATED) as o:
        o.writestr('juego.rom', bytes(rom))

if __name__ == '__main__':
    main()
