#!/usr/bin/env python3
"""SOMA_1218_PC_ASPECTO: la ventana nueva de SOMA PC en SOMA entero con QEMU, el 286 (tests/asm/pc_286_1217.asm), el Pentium MMX
(pc_586_1213.asm), el turbo y un archivo a la carpeta compartida. Hacen falta nasm, mtools y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_aspecto_1218.py [CARPETA de capturas]"""
import os, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_aspecto_1218: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img, di = (os.path.join(d, n) for n in ('pen.img', 'dos.img')); shutil.copy(dos, di)
    for n, a in (('CUAL.COM', 'pc_586_1213'), ('DOS286.COM', 'pc_286_1217')):
        subprocess.check_call(['nasm', '-f', 'bin', '-o', os.path.join(d, n), os.path.join(RAIZ, 'tests/asm', a + '.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, os.path.join(d, n), '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    o = ['@15000', 'abrir somapc', 'abrir somapc modelo mmx', 'echo FOTOgaleria', 'sleep 3000', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc comparte /usuario/DOS/dos.img', 'sleep 6000', 'ls "/usuario/SOMA PC/Compartida"']
    for m, x in (('286', 'DOS286'), ('mmx', 'CUAL')):
        o += ['abrir somapc modelo ' + m, 'abrir somapc enciende', 'sleep 15000', 'abrir somapc teclea ' + x.lower() + '~', 'sleep 9000', 'echo MIRA ' + m, 'abrir somapc texto', 'abrir somapc estado', 'echo FOTO' + m, 'sleep 2500', 'abrir somapc apaga', 'sleep 1500']
    s = arranca(d, img, o[:-2] + ['abrir somapc turbo no', 'sleep 1000', 'echo FOTOlento', 'sleep 2500', 'uptime'], 'uptime', cap)
    q = s.split('MIRA ')
    def de(k): return next((t for t in q[::-1] if t.startswith(k)), '')
    a, b = de('286'), de('mmx')
    ck('dos.img' in sale(s, 'ls "/usuario/SOMA PC/Compartida"'), 'el archivo, en la carpeta compartida'); ck('LOADALL: bien' in a and 'Protegido: bien' in a, '286'); ck('GenuineIntel Pentium' in b and '65536' in b and 'Todo bien' in b, 'Pentium MMX con 64 MB'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('prueba_somapc_aspecto_1218:', 'OK' if not p4.fallos else 'FALLOS')
    if p4.fallos: print(a[-1500:], b[-1500:])
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
