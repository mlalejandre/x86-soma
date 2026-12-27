#!/usr/bin/env python3
"""SOMA_1219_PC_CD: el lector de CD de SOMA PC en SOMA entero con QEMU: DOS lee D: de un .iso, se cambia con la maquina encendida por un .cue con
musica y se saca. Hacen falta mtools y un disquete con DOS cuyo CONFIG.SYS diga LASTDRIVE=Z (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_cd_1219.py [CARPETA de capturas]"""
import os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_cd_1219: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); subprocess.check_call([sys.executable, os.path.join(RAIZ, 'tests/pc_cd_1219.py'), d])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(dos, 'rb').read())
        for n in ('cd.iso', 'cd.cue', 'cd.bin'): u.escribir('/DOS/' + n, open(os.path.join(d, n), 'rb').read())
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc crea 32', '@20000', 'abrir somapc velocidad 6', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc disco d /usuario/DOS/cd.iso',
                         'abrir somapc enciende', 'sleep 14000', 'abrir somapc teclea c:\\soma\\s~', 'sleep 3000', 'abrir somapc teclea cls~dir d:~type d:\\leeme.txt~', 'sleep 5000', 'echo MIRA1', 'abrir somapc texto',
                         'abrir somapc teclea copy d:\\datos\\grande.dat c:\\~', 'sleep 5000', 'abrir somapc disco d /usuario/DOS/cd.cue', 'sleep 1500', 'abrir somapc teclea cls~type d:\\datos\\mas\\fondo.txt~', 'sleep 4000', 'echo FOTOcd', 'sleep 2500',
                         'echo MIRA2', 'abrir somapc texto', 'abrir somapc estado', 'abrir somapc disco d fuera', 'sleep 1000', 'abrir somapc teclea cls~dir d:~f', 'sleep 4000', 'echo MIRA3', 'abrir somapc texto', 'abrir somapc apaga', 'sleep 3000',
                         'ls "/usuario/SOMA PC/Disco C"', 'sync', 'uptime'], 'uptime', cap)
    q = s.split('MIRA'); a, b, c = (next((t for t in q[::-1] if t.startswith(k)), '') for k in '123')
    ck('SOMACD1219' in a and 'hola desde el CD' in a, 'DOS lee el .iso en D:'); ck('en el fondo' in b, 'otro CD, con la maquina encendida'); ck('cd.cue' in b, 'y el estado lo dice')
    ck('LEEME' not in c and 'cd.cue' not in c, 'fuera, ya no se lee'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('prueba_somapc_cd_1219:', 'OK' if not p4.fallos else 'FALLOS')
    if p4.fallos: print(a[-1500:], b[-1500:], c[-1500:])
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
