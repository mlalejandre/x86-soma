#!/usr/bin/env python3
"""SOMA_1211_PC_JUEGOS: los juegos de DOS de SOMA PC en QEMU: un C: con DOS (lo pone SYS desde el disquete, con su COMMAND.COM), dos «juegos» copiados desde la Terminal en
C:\\JUEGOS, y Jugar arranca cada uno con su maquina; despues, encender sin mas no lo arranca. Hacen falta nasm, mtools y un disquete con DOS, SYS.COM y
COMMAND.COM (docs/SOMA_PC.md):   PC_DOS=dos.img python3 tests/prueba_somapc_juegos_1211.py [CARPETA de capturas]"""
import os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_juegos_1211: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); coms = {}
    for n, a in (('MEMORIA.COM', 'pc_ext_1209.asm'), ('SUENA.COM', 'pc_suena_1207.asm')):
        p = os.path.join(d, n); subprocess.check_call(['nasm', '-f', 'bin', '-o', p, os.path.join(RAIZ, 'tests/asm', a)]); coms[n] = open(p, 'rb').read()
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(dos, 'rb').read())
        for n, b in coms.items():
            u.escribir('/DOS/' + n, b)
    C = '/usb/SOMA_PC'
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc modelo 486', 'abrir somapc crea 32', '@20000', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc juegos', 'abrir somapc enciende', 'sleep 14000',
                         'abrir somapc teclea sys c:~', 'sleep 25000', 'abrir somapc texto', 'abrir somapc apaga', 'sleep 2000',
                         'mkdir %s/JUEGOS' % C, 'mkdir %s/JUEGOS/MEMTOTAL' % C, 'mkdir %s/JUEGOS/MUSICA' % C, 'cp /usuario/DOS/MEMORIA.COM %s/JUEGOS/MEMTOTAL/MEMORIA.COM' % C, 'cp /usuario/DOS/SUENA.COM %s/JUEGOS/MUSICA/SUENA.COM' % C,
                         'abrir somapc juegos', 'sleep 2000', 'echo FOTOLISTA', 'sleep 3000', 'abrir somapc juega MEMTOTAL', 'sleep 14000', 'abrir somapc estado', 'abrir somapc texto', 'echo FOTOJUEGO', 'sleep 3000', 'abrir somapc apaga', 'sleep 2000',
                         'cat %s/AUTOEXEC.BAT' % C, 'cat %s/SOMA/JUEGO.BAT' % C, 'abrir somapc disco a fuera', 'abrir somapc enciende', 'sleep 14000', 'abrir somapc texto', 'abrir somapc apaga', 'sleep 2000',
                         'abrir somapc borra MUSICA', 'sleep 3000', 'ls %s/JUEGOS' % C, 'abrir somapc quita MEMTOTAL', 'abrir somapc juegos', 'abrir somapc muestra', 'abrir somapc juegos', 'sync', 'uptime'], 'juegos', cap)
    ck('No hay juegos' in sale(s, 'abrir somapc juegos'), 'sin juegos, dice donde se ponen')
    j = sale(s, 'abrir somapc juegos', 1); ck('MEMTOTAL  (MEMORIA.COM, 386' in j and 'MUSICA  (SUENA.COM' in j, 'los dos juegos, con su programa')
    ck('386, 4 MB' in sale(s, 'abrir somapc estado') and 'Juego: MEMTOTAL' in sale(s, 'abrir somapc estado'), 'Jugar enciende su maquina')
    t = sale(s, 'abrir somapc texto', 1); ck('3072 KB' in t and t.count(': bien') >= 4, 'el juego arranca solo')
    ck('JUEGO.BAT' in sale(s, 'cat %s/AUTOEXEC.BAT' % C) and 'SONIDO.BAT' in sale(s, 'cat %s/AUTOEXEC.BAT' % C), 'AUTOEXEC.BAT, con sus lineas')
    t = sale(s, 'abrir somapc texto', 2); ck('3072 KB' not in t and 'C:\\>' in t, 'encender sin mas no arranca el juego'); ck('PANIC' not in s, 'sin fallos del nucleo')
    l = sale(s, 'ls %s/JUEGOS' % C); ck('MEMTOTAL' in l and 'MUSICA' not in l, 'SOMA_1294: borrar un juego borra su carpeta y ninguna otra')
    j = sale(s, 'abrir somapc juegos', 2); ck('MEMTOTAL  (' not in j and '1 m' in j and 'quitados' in j, 'quitarlo solo lo saca de la lista'); ck('MEMTOTAL  (' in sale(s, 'abrir somapc juegos', 3), 'y se vuelve a ver')
    print('prueba_somapc_juegos_1211:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
