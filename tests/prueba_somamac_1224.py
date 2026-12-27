#!/usr/bin/env python3
"""SOMA_1224_MAC_VENTANA: SOMA MAC en QEMU, con un pendrive de SOMA de verdad (Mi unidad, exFAT): la carpeta de las ROM se crea sola, dice que falta la ROM, se copia una
desde la Terminal y se reconoce; se crea un disco duro, se enciende en su proceso aislado y se apaga. La ROM es la de prueba, propia (tests/mac_rom_1222.dat).
    make ARCH=x86_64 && python3 tests/prueba_somamac_1224.py [CARPETA de capturas]"""
import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); rom = open(os.path.join(RAIZ, 'tests', 'mac_rom_1222.dat'), 'rb').read(); rom += bytes(131072 - len(rom))
    disco = bytes((i * 7 + (i >> 9) * 13) & 255 for i in range(819200))
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Mac'); u.escribir('/Mac/plus.rom', rom); u.escribir('/Mac/sistema.dsk', disco); u.escribir('/Mac/carta.txt', b'hola')
    E = 'abrir somamac estado'
    s = arranca(d, img, ['@15000', 'abrir somamac', 'sleep 3000', E, 'abrir somamac enciende', 'echo FOTO1', 'sleep 3000', 'cp /usuario/Mac/plus.rom "/usuario/SOMA MAC/ROM/plus.rom"', 'sleep 3000', E, 'abrir somamac disquete 1 /usuario/Mac/sistema.dsk',
                         'abrir somamac crea 20', 'sleep 12000', E, 'echo FOTO2', 'sleep 3000', 'abrir somamac enciende', 'sleep 14000', E, 'abrir somamac informe', 'abrir somamac compartida pon', 'sleep 1500', 'echo FOTO3', 'sleep 3000', E, 'abrir somamac compartida quita', 'sleep 1000',
                         'abrir somamac apaga', 'sleep 1500', E, 'ps', 'ls "/usuario/SOMA MAC"', 'sync', 'uptime'], 'mac', cap)
    a = sale(s, E); ck('apagado' in a and 'Macintosh Plus: falta' in a and '/usuario/SOMA MAC/ROM' in a, 'dice donde van las ROM y que faltan')
    ck('Falta la ROM' in sale(s, 'abrir somamac enciende'), 'sin ROM no enciende, y lo explica')
    ck('Macintosh Plus: est' in sale(s, E, 1), 'reconoce la ROM en cuanto se copia')
    ck('Disco duro 1: /usuario/SOMA MAC/Disco duro.img' in sale(s, E, 2), 'crea el disco duro y lo pone')
    b = sale(s, E, 3); ck('encendido' in b and 'Disquete 1: vac' in b, 'enciende, y el disquete que expulsa el Mac sale de la ventana')
    ck('PC 40' in sale(s, 'abrir somamac informe') and 'hechas 0000' in sale(s, 'abrir somamac informe'), 'la maquina corre en su proceso')
    ck('puesta en el Mac' in sale(s, E, 4), 'la carpeta compartida se pone')
    c = sale(s, E, 5); ck('apagado' in c and 'somamac' not in sale(s, 'ps'), 'se apaga y su proceso termina')
    ck('PANIC' not in s and 'se ha detenido' not in s, 'sin fallos del nucleo')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); h = u.leer('/SOMA MAC/Disco duro.img'); ck(len(h) == 20 << 20 and h[1024:1026] == b'BD', 'el disco duro nuevo tiene su formato')
    print('prueba_somamac_1224:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
