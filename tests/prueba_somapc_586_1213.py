#!/usr/bin/env python3
"""SOMA_1213_PC_PENTIUM: el 486 y el Pentium de SOMA PC en SOMA entero con QEMU: un programa que dice que procesador es y prueba lo suyo
(tests/asm/pc_586_1213.asm) y el del coprocesador (pc_x87_1212.asm). Hacen falta nasm, mtools y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_586_1213.py [CARPETA de capturas]"""
import os, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_586_1213: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img, di = (os.path.join(d, n) for n in ('pen.img', 'dos.img')); shutil.copy(dos, di)
    for n, a in (('CUAL.COM', 'pc_586_1213'), ('X87.COM', 'pc_x87_1212')):
        subprocess.check_call(['nasm', '-f', 'bin', '-o', os.path.join(d, n), os.path.join(RAIZ, 'tests/asm', a + '.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, os.path.join(d, n), '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    o = ['@15000', 'abrir somapc', 'abrir somapc disco a /usuario/DOS/dos.img']
    for m, x in (('486', 'CUAL'), ('pentium', 'CUAL'), ('pentium', 'X87')):
        o += ['abrir somapc modelo ' + m, 'abrir somapc enciende', 'sleep 14000', 'abrir somapc teclea ' + x.lower() + '~', 'sleep 9000', 'echo MIRA ' + m + x, 'abrir somapc texto', 'abrir somapc estado', 'echo FOTO' + m + x, 'sleep 2500', 'abrir somapc apaga', 'sleep 1500']
    s = arranca(d, img, o + ['echo FOTOapagado', 'sleep 2500', 'uptime'], 'uptime', cap)
    q = s.split('MIRA ')
    def de(k): return next((t for t in q[::-1] if t.startswith(k)), '')
    a, b, c = de('486CUAL'), de('pentiumCUAL'), de('pentiumX87')
    ck('GenuineIntel 486' in a and '16384' in a and 'Todo bien' in a, '486 con 16 MB'); ck('GenuineIntel Pentium' in b and '32768' in b and 'Todo bien' in b, 'Pentium con 32 MB')
    ck('314159265358979324' in c and 'Tareas: bien' in c and 'MAL' not in c, 'coprocesador'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('prueba_somapc_586_1213:', 'OK' if not p4.fallos else 'FALLOS')
    if p4.fallos: print(a[-1500:], b[-1500:], c[-1500:])
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
