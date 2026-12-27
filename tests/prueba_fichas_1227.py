#!/usr/bin/env python3
"""SOMA_1227_FICHAS: la enciclopedia de SOMA PC y SOMA MAC en QEMU: se abre una ficha en cada ventana, la foto que ya esta en Mi unidad se decodifica (en imgdec, ring 3) y se
ve, y sin Internet lo demas sigue ahi. La foto es una imagen hecha aqui, con el nombre de la de verdad.
    make ARCH=x86_64 && python3 tests/prueba_fichas_1227.py [CARPETA de capturas]"""
import io, os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import arranca, sale, ck, sd, ISO


def main():
    try:
        from PIL import Image
    except ImportError:
        print('hace falta PIL'); return 2
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); b = io.BytesIO(); Image.new('RGB', (1280, 960), (0, 160, 60)).save(b, 'JPEG', quality=85)
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/SOMA FICHAS'); [u.escribir('/SOMA FICHAS/' + n, b.getvalue()) for n in ('Compaq_Deskpro_386_16Mhz.jpg', 'Macintosh_classic.jpg')]
    s = arranca(d, img, ['@15000', 'abrir somapc', 'sleep 2500', 'abrir somapc ficha 386', 'sleep 4000', 'echo FOTOPC', 'sleep 2500', 'abrir somapc ficha 486', 'sleep 3000', 'abrir somamac', 'sleep 2500', 'abrir somamac ficha classic', 'sleep 4000', 'echo FOTOMAC', 'sleep 2500',
                         'abrir somamac ficha quadra650', 'sleep 3000', 'abrir somamac estado', 'ps', 'uptime'], 'fichas', cap)
    ck('Compaq Deskpro 386' in sale(s, 'abrir somapc ficha 386'), 'la ficha del 386, en la Terminal'); ck('999' in sale(s, 'abrir somamac ficha classic'), 'y la del Classic')
    for m in ('FOTOPC', 'FOTOMAC'):
        r = os.path.join(cap, m.lower() + '.png')
        n = sum(1 for p in zip(*[iter(Image.open(r).convert('RGB').tobytes())] * 3) if abs(p[0]) < 12 and abs(p[1] - 160) < 12 and abs(p[2] - 60) < 12) if os.path.exists(r) else -1
        ck(n > 20000, '%s: la foto guardada se ve (%d puntos)' % (m, n))
    ck('PANIC' not in s and 'se ha detenido' not in s, 'sin fallos del nucleo')
    print('prueba_fichas_1227:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
