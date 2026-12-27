#!/usr/bin/env python3
"""SOMA_1226_MAC_IICX: el Macintosh IIcx de SOMA MAC en QEMU, en su proceso aislado y con una ROM de prueba propia (tests/mac_rom_1226.dat): se reconoce, enciende, pinta en
color, se cambia de velocidad, y se apaga y vuelve a encender como un Plus.
    make ARCH=x86_64 && python3 tests/prueba_somamac_color_1226.py [CARPETA de capturas]"""
import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO, RAIZ


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); r = [open(os.path.join(RAIZ, 'tests', 'mac_rom_%d.dat' % k), 'rb').read() for k in (1226, 1222, 1244)]
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/SOMA MAC/ROM'); u.escribir('/SOMA MAC/ROM/iicx.rom', r[0] + bytes(262144 - len(r[0]))); u.escribir('/SOMA MAC/ROM/plus.rom', r[1] + bytes(131072 - len(r[1]))); u.escribir('/SOMA MAC/ROM/512.rom', b'\x28\xBA\x4E\x50' + r[1][4:8] + b'\x01' + r[1][9:] + bytes(65536 - len(r[1]))); u.escribir('/SOMA MAC/ROM/iici.rom', b'\x36\x8C\xAD\xFE' + r[0][4:] + bytes(524288 - len(r[0])))
        a = open(os.path.join(RAIZ, 'tests', 'ap_rom_1243.dat'), 'rb').read(); u.escribir('/SOMA MAC/ROM/apple1.bin', a[:256]); u.escribir('/SOMA MAC/ROM/apple2.bin', bytes(10240) + a[256:2304]); u.escribir('/apple.dsk', a[2304:] + bytes(143360 - 256))
        u.escribir('/SOMA MAC/ROM/lc3.rom', b'\xEC\xBB\xC4\x1C' + r[2][4:] + bytes(1048576 - len(r[2]))); u.escribir('/SOMA MAC/ROM/lc2.rom', b'\x35\xC2\x8F\x5F' + r[2][4:0x1C] + b'\x00\xA0' + r[2][0x1E:] + bytes(524288 - len(r[2])))      # SOMA_1244_MAC_LC
        u.escribir('/sistema.dsk', bytes(819200))
        l = open(os.path.join(RAIZ, 'tests', 'lisa_rom_1251.dat'), 'rb').read(); l += bytes(16384 - len(l)); u.escribir('/SOMA MAC/ROM/341-0175-h', l[::2]); u.escribir('/SOMA MAC/ROM/341-0176-h', l[1::2])      # SOMA_1251_LISA
        c = bytearray(419284); c[0] = 4; c[0x52] = 1; c[0x41:0x43] = b'\x06\x40'; c[0x46:0x48] = b'\x25\x80'; u.escribir('/lisa.dc42', bytes(c))
    E = 'abrir somamac estado'
    s = arranca(d, img, ['@15000', 'abrir somamac', 'sleep 3000', 'abrir somamac modelo iicx', 'abrir somamac disquete 1 /usuario/sistema.dsk', E, 'abrir somamac enciende', 'sleep 14000', 'abrir somamac informe', 'echo FOTOCOLOR', 'sleep 3000', 'abrir somamac velocidad 2', 'sleep 1500', E,
                         'abrir somamac apaga', 'sleep 1500', 'abrir somamac modelo plus', 'abrir somamac enciende', 'sleep 5000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500',
                         'abrir somamac modelo se30', 'abrir somamac enciende', 'sleep 9000', 'abrir somamac informe', 'echo FOTOSE', 'sleep 2500', 'abrir somamac apaga', 'sleep 1500', 'abrir somamac modelo 512k', 'abrir somamac enciende', 'sleep 5000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500',
                         'abrir somamac modelo iici', 'abrir somamac enciende', 'sleep 9000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500',
                         'abrir somamac modelo apple2', 'abrir somamac disquete 1 /usuario/apple.dsk', 'abrir somamac enciende', 'sleep 4000', 'abrir somamac informe', 'echo FOTOAPPLE', 'sleep 2500', 'abrir somamac apaga', 'sleep 1500', 'abrir somamac modelo apple1', 'abrir somamac enciende', 'sleep 3000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500',
                         'abrir somamac modelo lisa', 'abrir somamac disquete 1 /usuario/lisa.dc42', 'abrir somamac crea 5', 'sleep 8000', 'abrir somamac enciende', 'sleep 14000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500', 'abrir somamac modelo lciii', 'abrir somamac enciende', 'sleep 8000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500', 'abrir somamac modelo lcii', 'abrir somamac enciende', 'sleep 8000', 'abrir somamac informe', 'abrir somamac apaga', 'sleep 1500', 'ps', 'uptime'], 'color', cap)
    ck('Macintosh IIcx: est' in sale(s, E), 'reconoce la ROM del IIcx')
    a = sale(s, 'abrir somamac informe'); ck('Macintosh IIcx' in a and 'PC 408' in a and 'PARADO' not in a and 'Video: modo 3' in a, 'el 68030 corre en su proceso y la tarjeta esta en 256 colores')
    b = sale(s, E, 1); ck('encendido' in b and ('32 MHz' in b or '16 MHz' in b), 'cambia de velocidad en marcha')
    try:
        from PIL import Image
        im = Image.open(os.path.join(cap, 'fotocolor.png')).convert('RGB'); n = sum(1 for p in zip(*[iter(im.tobytes())] * 3) if p == (0, 0x80, 0xFF)); ck(n > 50000, 'y se ve en color (%d puntos azules)' % n)
    except ImportError:
        print('  (sin PIL no se mira la captura)')
    ck('Macintosh Plus' in sale(s, 'abrir somamac informe', 1), 'despues, un Plus')
    c = sale(s, 'abrir somamac informe', 2); ck('Macintosh SE/30' in c and 'PARADO' not in c and 'MMU' in c, 'el SE/30, con la misma ROM que el IIcx')      # SOMA_1241_MAC_MAS
    c = sale(s, 'abrir somamac informe', 3); ck('Macintosh 512K' in c, 'y el 512K')
    c = sale(s, 'abrir somamac informe', 4); ck('Macintosh IIci' in c and 'RBV' in c and 'PARADO' not in c, 'y el IIci')      # SOMA_1242_MAC_IICI
    c = sale(s, 'abrir somamac informe', 5); ck('Apple II' in c and 'PC 08' in c, 'el Apple II arranca de su disquete')      # SOMA_1243_APPLE_1_Y_II
    c = sale(s, 'abrir somamac informe', 6); ck('Apple 1' in c and 'PC FF' in c, 'y el Apple 1 espera una tecla')
    c = sale(s, 'abrir somamac informe', 7); ck('Apple Lisa' in c and 'bloques 00000006' in c and 'serie' in c and 'Disquete 000' in c, 'el Lisa, con la ROM en dos mitades, lee y escribe en su ProFile y expulsa el disquete')      # SOMA_1251_LISA
    for i, n in ((8, 'Macintosh LC III'), (9, 'Macintosh LC II')):      # SOMA_1244_MAC_LC
        c = sale(s, 'abrir somamac informe', i); ck(n in c and 'Egret' in c and '< 01 00 01' in c and 'PARADO' not in c, 'el %s habla con Egret' % n)
    ck('somamac' not in sale(s, 'ps') and 'PANIC' not in s and 'se ha detenido' not in s, 'se apaga, y sin fallos del nucleo')
    print('prueba_somamac_color_1226:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
