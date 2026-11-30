#!/usr/bin/env python3
"""SOMA_418_MINERO: buscar por firmas de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_418.py

Un SATA de 32 MiB de basura con fotos, documentos y videos dentro (los de tests/test_minero_418.py), sin sistema de archivos que
los nombre. En SOMA: minero firmas sda (el disco entero), ver la lista, minero recupera. Desde el anfitrion: cada uno recuperado
igual que el original, y el disco sin cambios."""
import hashlib, os, random, re, shutil, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import test_minero_418 as T    # noqa: E402

ORDENES = ['@20000', 'minero firmas sda', '@30000', 'minero estado', 'minero firmas sda', 'minero firmas sda xyz',
           'minero recupera sda /usb/MINERO/Firmas', '@15000', 'minero estado', '@500']


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64'); return 2
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        rnd = random.Random(4180)
        disco = bytearray(rnd.randbytes(32 << 20))
        disco[510:512] = b'\0\0'                                         # sin tabla de particiones
        muestras = T.muestras(rnd)
        sec = 4096
        for ext, b in muestras:
            sec += rnd.randrange(1, 3000)
            disco[sec * 512:sec * 512 + len(b)] = b
            sec += (len(b) + 511) // 512
        open(im['sata'], 'wb').write(disco)
        antes = hashlib.sha256(disco).hexdigest()
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '150')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        n = len(muestras)
        casos = [
            ('empieza a buscar', 'minero firmas sda', 0, r'Buscando por firmas'),
            ('termina', 'minero estado', 0, r'Firmas en sda: \d+ encontrados \(enteros \d+'),
            ('lista lo encontrado', 'minero firmas sda', 1, r'bueno +[\d,]+ KB +/jpg/f\d{7}\.jpg[\s\S]*/docx/f\d{7}\.docx[\s\S]*/mov/f\d{7}\.mov'),
            ('tipo desconocido', 'minero firmas sda xyz', 0, r'no conozco alguno de esos tipos'),
            ('recupera', 'minero estado', 1, r'terminado\n +\d+ de \d+ archivos[\s\S]*errores 0'),
        ]
        for nombre, orden, k, patron in casos:
            texto = bloque(orden, k)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        ok = hashlib.sha256(open(im['sata'], 'rb').read()).hexdigest() == antes
        print(('OK   ' if ok else 'MAL  ') + 'el disco no ha cambiado ni un byte'); fallos += not ok
        usbf = P.usb_lista(im)
        crcs = {v for k, v in usbf.items() if k.startswith('/Firmas/')}
        bien = sum(1 for _, b in muestras if '%08x' % zlib.crc32(b) in crcs)
        ok = bien == n
        print(('OK   ' if ok else 'MAL  ') + '%d de %d recuperados iguales al original' % (bien, n)); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
