#!/usr/bin/env python3
"""SOMA_1209_PC_386: el 386 de 4 MB de SOMA PC en SOMA entero con QEMU: MEMORIA.COM (tests/asm/pc_ext_1209.asm) desde DOS, y S: despues, con
la misma maquina. Hacen falta nasm, mtools y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_386_1209.py [CARPETA de capturas]"""
import os, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_386_1209: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img, di, com = (os.path.join(d, n) for n in ('pen.img', 'dos.img', 'MEMORIA.COM'))
    shutil.copy(dos, di); subprocess.check_call(['nasm', '-f', 'bin', '-o', com, os.path.join(RAIZ, 'tests/asm/pc_ext_1209.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, com, '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc modelo 386', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 14000', 'abrir somapc modelo classic', 'abrir somapc teclea memoria~',
                         'sleep 6000', 'abrir somapc texto', 'echo FOTO386', 'sleep 3000', 'abrir somapc estado', 'abrir somapc apaga', 'sleep 1500', 'uptime'], '386', cap)
    t = sale(s, 'abrir somapc texto')
    ck('3072 KB' in t, 'DOS ve 3 MB de memoria extendida'); ck(t.count(': bien') >= 4 and 'MAL' not in t, 'modo protegido, interrupciones y las dos vueltas')
    ck('4 MB' in sale(s, 'abrir somapc estado'), 'encendida no se cambia de maquina'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('prueba_somapc_386_1209:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
