#!/usr/bin/env python3
"""SOMA_1205_PC_COMPARTIDA: la unidad S: de SOMA PC, en QEMU con un pendrive de SOMA de verdad: la Terminal deja un archivo en la carpeta
compartida, DOS lo ve en S:, lo copia, hace una carpeta y borra; y todo se ve desde SOMA con la maquina encendida.
Hace falta un disquete con DOS y LASTDRIVE=Z en su CONFIG.SYS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_s_1205.py [CARPETA de capturas]"""
import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, CARTA


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_s_1205: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(dos, 'rb').read()); u.escribir('/carta de Ana.txt', CARTA)
    S = '"/usuario/SOMA PC/Compartida"'
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc crea 32', '@20000', 'abrir somapc velocidad 3', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 14000',
                         'abrir somapc teclea c:\\soma\\s~', 'sleep 3000', 'cp "/usuario/carta de Ana.txt" "/usuario/SOMA PC/Compartida/carta de Ana.txt"',
                         'abrir somapc teclea s:~dir~md nueva~copy *.txt nueva\\copia.txt~copy a:\\command.com~', 'sleep 9000', 'abrir somapc texto', 'echo FOTOS', 'sleep 3000', 'ls ' + S,
                         'cat "/usuario/SOMA PC/Compartida/NUEVA/COPIA.TXT"', 'abrir somapc teclea del command.com~dir~', 'sleep 4000', 'ls ' + S, 'abrir somapc apaga', 'sleep 2000', 'sync', 'uptime'], 's', cap)
    ck('CART~' in sale(s, 'abrir somapc texto').upper(), 'DOS ve en S: el archivo que ha dejado SOMA con la maquina encendida')
    ck('COMMAND.COM' in sale(s, 'ls ' + S), 'SOMA ve lo que DOS ha copiado en S:')
    ck('Hola desde SOMA' in sale(s, 'cat "/usuario/SOMA PC/Compartida/NUEVA/COPIA.TXT"'), 'y lo que ha copiado en una carpeta nueva')
    ck('carta de Ana.txt' in sale(s, 'ls ' + S, 1) and 'COMMAND.COM' not in sale(s, 'ls ' + S, 1), 'DOS lo borra, y SOMA deja de verlo')
    ck('PANIC' not in s, 'sin fallos del nucleo')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); ck(u.leer('/SOMA PC/Compartida/NUEVA/COPIA.TXT') == CARTA, 'desde fuera, entero')
    print('prueba_somapc_s_1205:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
