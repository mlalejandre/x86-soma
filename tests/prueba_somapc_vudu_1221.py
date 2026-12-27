#!/usr/bin/env python3
"""SOMA_1221_PC_VOODOO: la Voodoo de SOMA PC en SOMA entero con QEMU: C:\\SOMA\\VUDU.COM, que SOMA deja en el disco, en el Pentium MMX. Hacen falta mtools y un
disquete con DOS (docs/SOMA_PC.md):    PC_DOS=dos.img python3 tests/prueba_somapc_vudu_1221.py [CARPETA de capturas]"""
import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_vudu_1221: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(dos, 'rb').read())
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc modelo mmx', 'abrir somapc crea 32', '@20000', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 16000', 'abrir somapc teclea c:\\soma\\vudu~', 'sleep 9000',
                         'echo FOTOvudu', 'sleep 3000', 'abrir somapc estado', 'abrir somapc teclea x', 'sleep 3000', 'echo MIRA', 'abrir somapc texto', 'uptime'], 'uptime', cap)
    t = s.split('MIRA')[-1]
    ck('Voodoo Graphics:' in t and 'cuadros por segundo' in t, 'la demostracion corre y vuelve a DOS'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('\n'.join(l for l in t.splitlines() if 'Voodoo' in l)); print('prueba_somapc_vudu_1221:', 'OK' if not p4.fallos else 'FALLOS')
    if p4.fallos: print(s[-3000:])
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
