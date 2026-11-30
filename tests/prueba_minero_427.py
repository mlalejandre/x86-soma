#!/usr/bin/env python3
"""SOMA_427_MINERO: restaurar una imagen y clonar, de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_427.py

Discos: SATA con MBR (p1 el NTFS del 408; p2 una particion vacia algo mayor; p3 una pequena), el NVMe y el USB de
tests/prueba_minero_414.py. En SOMA: imagen de sda1 al USB; restaurarla en el NVMe entero; clonar sda1 a sda2; y lo que no se
deja: sin confirmar, sin sitio, encima del origen, al mismo USB de la imagen. Desde el anfitrion: el NVMe empieza por los bytes
exactos de sda1, sda2 tambien, y sda1 y sda3 no han cambiado."""
import hashlib, os, re, shutil, subprocess, sys, tempfile

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero imagen sda1 /usb/MINERO/Img', '@10000', 'minero estado',
    'minero restaura /usb/MINERO/Img/sda1.img nvme0',
    'minero restaura /usb/MINERO/Img/sda1.img usb0',
    'minero restaura /usb/MINERO/Img/sda1.img sda3 sda3',
    'minero restaura /usb/MINERO/Img/sda1.img nvme0 nvme0', '@10000', 'minero estado',
    'minero clona sda sda2 sda2',
    'minero clona sda1 sda2 sda2', '@10000', 'minero estado', 'minero', '@500',
]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64'); return 2
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        ntfs = P.fija('ntfs_408')
        n1 = (len(ntfs) + 511) // 512
        partes = [(2048, n1, 0x07), (2048 + (n1 + 2047) // 2048 * 2048, n1 + 4096, 0x83)]
        partes.append((partes[1][0] + (partes[1][1] + 2047) // 2048 * 2048, 4096, 0x83))
        fin = partes[2][0] + partes[2][1] + 2048
        with open(im['sata'], 'wb') as f:
            f.truncate(fin * 512); f.write(P.mbr(partes))
            f.seek(2048 * 512); f.write(ntfs)
            f.seek(partes[1][0] * 512); f.write(b'\xAA' * (partes[1][1] * 512))
            f.seek(partes[2][0] * 512); f.write(b'\x55' * (partes[2][1] * 512))

        def parte(i, n=None):
            l, m, _ = partes[i]
            with open(im['sata'], 'rb') as f:
                f.seek(l * 512); return f.read((n or m) * 512)
        origen = parte(0)
        antes3 = hashlib.sha256(parte(2)).hexdigest()
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '170')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        casos = [
            ('la imagen de sda1', 'minero estado', 0, r'Imagen: terminada'),
            ('sin confirmar no se hace', 'minero restaura /usb/MINERO/Img/sda1.img nvme0', 0, r'CUIDADO: se borra todo lo que hay en nvme0 [\s\S]*repite el nombre'),
            ('al USB de la imagen no', 'minero restaura /usb/MINERO/Img/sda1.img usb0', 0, r'la imagen esta en un USB'),
            ('si no cabe, no', 'minero restaura /usb/MINERO/Img/sda1.img sda3 sda3', 0, r'no cabe'),
            ('restaurada y comprobada', 'minero estado', 1, r'Restaurar: terminado[\s\S]*comprobado: el destino es igual[\s\S]*la imagen estaba igual que cuando se hizo'),
            ('encima del origen no', 'minero clona sda sda2 sda2', 0, r'se pisa con el origen'),
            ('clonada y comprobada', 'minero estado', 2, r'Clonar: terminado \(sda1[\s\S]*comprobado: el destino es igual'),
        ]
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        ok = parte(0) == origen and hashlib.sha256(parte(2)).hexdigest() == antes3
        print(('OK   ' if ok else 'MAL  ') + 'sda1 (el origen) y sda3 no han cambiado'); fallos += not ok
        nv = open(im['nvme'], 'rb').read(len(origen))
        ok = nv == origen
        print(('OK   ' if ok else 'MAL  ') + 'el NVMe empieza por sda1, byte a byte'); fallos += not ok
        p2 = parte(1)
        ok = p2[:len(origen)] == origen and p2[len(origen):] == b'\xAA' * (len(p2) - len(origen))
        print(('OK   ' if ok else 'MAL  ') + 'sda2 tiene sda1 y, despues, lo que ya tenia'); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
