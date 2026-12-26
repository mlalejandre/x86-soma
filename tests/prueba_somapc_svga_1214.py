#!/usr/bin/env python3
"""SOMA_1214_PC_SVGA: SOMA PC en 800x600 con 65.536 colores dentro de SOMA entero con QEMU (tests/asm/pc_vesa_1214.asm), con una captura que mirar. Hacen falta nasm, mtools y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_svga_1214.py [CARPETA de capturas]"""
import os, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_svga_1214: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img, di = (os.path.join(d, n) for n in ('pen.img', 'dos.img')); shutil.copy(dos, di)
    for n, a in (('VESA.COM', 'pc_vesa_1214'),):
        subprocess.check_call(['nasm', '-f', 'bin', '-o', os.path.join(d, n), os.path.join(RAIZ, 'tests/asm', a + '.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, os.path.join(d, n), '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    o = ['@15000', 'abrir somapc', 'abrir somapc disco a /usuario/DOS/dos.img']
    o += ['abrir somapc modelo 486', 'echo FOTOapagado', 'sleep 2500', 'abrir somapc enciende', 'sleep 14000', 'abrir somapc teclea vesa~', 'sleep 5000', 'echo FOTOvesa', 'sleep 3000', 'abrir somapc teclea ~', 'sleep 1500', 'abrir somapc teclea ver~',
          'sleep 1500', 'abrir somapc texto', 'abrir somapc apaga', 'sleep 1500']
    s = arranca(d, img, o + ['uptime'], 'uptime', cap)
    ck('FreeCom' in sale(s, 'abrir somapc texto'), 'vuelve a texto'); ck('PANIC' not in s, 'sin fallos del nucleo')
    if cap:                                          # el degradado: arriba a la izquierda, casi negro; abajo a la derecha, rojo, verde y azul altos
        from PIL import Image
        a = Image.open(os.path.join(cap, 'fotovesa.png')).convert('RGB'); w, h = a.size; c = a.crop((0, h // 8, w, h)); ck(len(c.getcolors(1 << 20)) > 3000, 'miles de colores')
    print('prueba_somapc_svga_1214:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
