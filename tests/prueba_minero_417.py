#!/usr/bin/env python3
"""SOMA_417_MINERO: recuperar borrados de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_417.py

Un SATA con MBR y las imagenes de tests/rec_*_417 (NTFS borrado por ntfs-3g, FAT32 y FAT16 borrados por mtools) y el USB de
tests/prueba_minero_414.py como destino. En SOMA: minero borrados (buscar, ver, filtrar), minero recupera (todo, o solo lo que
casa con un trozo del nombre). Desde el anfitrion: cada archivo recuperado esta en su carpeta de antes e igual al que se borro, y
los discos internos no han cambiado."""
import hashlib, os, re, shutil, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import test_minero_417 as T    # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero borrados sda1', '@6000', 'minero estado', 'minero borrados sda1', 'minero borrados sda1 jpg',
    'minero recupera sda1 /usb/MINERO/Rescate', '@8000', 'minero estado',
    'minero borrados sda2', '@8000', 'minero borrados sda2',
    'minero recupera sda2 /usb/MINERO/DesdeFAT arta', '@5000', 'minero estado',
    'minero recupera sda2 /sistema',
    'minero borrados nvme0', '@5000', 'minero estado', '@500',
]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64'); return 2
    fallos = 0
    esp = T.lista_esperada()
    borrados = [(crc, n, r) for k, crc, n, r in esp if k == 'B']
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        partes, datos, lba = [], [], 2048
        for nombre, tipo in (('ntfs', 0x07), ('fat32', 0x0C), ('fat16', 0x06)):
            blob = open(T.fijo(d, nombre), 'rb').read()
            n = (len(blob) + 511) // 512
            partes.append((lba, n, tipo)); datos.append((lba, blob)); lba += (n + 2047) // 2048 * 2048
        with open(im['sata'], 'wb') as f:
            f.truncate((lba + 2048) * 512); f.write(P.mbr(partes))
            for l, b in datos:
                f.seek(l * 512); f.write(b)
        antes = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '150')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        nb = len(borrados)
        casos = [
            ('busca en el NTFS', 'minero borrados sda1', 0, r'Buscando los borrados'),
            ('los encuentra todos', 'minero estado', 0, r'Borrados en sda1: %d encontrados \(buenos %d' % (nb, nb)),
            ('los lista con su carpeta', 'minero borrados sda1', 1, r'bueno +[\d,]+ KB +/Fotos/2024/IMG_0001\.jpg[\s\S]*/Viejo/dentro/a\.bin'),
            ('filtra por el nombre', 'minero borrados sda1 jpg', 0, r'IMG_0001\.jpg[\s\S]*vacaciones en la monta'),
            ('recupera del NTFS', 'minero estado', 1, r'terminado\n +%d de %d archivos[\s\S]*comprobados %d, errores 0' % (nb, nb, nb)),
            ('busca en el FAT32', 'minero borrados sda2', 1, r'Borrados en sda2: %d encontrados' % nb),
            ('recupera solo lo que casa', 'minero estado', 2, r'terminado\n +1 de 1 archivos'),
            ('exFAT sin borrados', 'minero estado', 3, r'Borrados en nvme0: 0 encontrados'),
            ('el destino tiene que ser una unidad', 'minero recupera sda2 /sistema', 0, r'tiene que ir al pendrive'),
        ]
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        despues = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        ok = antes == despues
        print(('OK   ' if ok else 'MAL  ') + 'los discos internos no han cambiado ni un byte'); fallos += not ok
        usbf = P.usb_lista(im)
        malos = [r for crc, n, r in borrados if n and usbf.get('/Rescate' + r) != crc]
        ok = not malos
        print(('OK   ' if ok else 'MAL  ') + 'NTFS: %d borrados recuperados en su carpeta e iguales (distintos: %s)' % (nb, malos or 'ninguno')); fallos += not ok
        ok = '/Rescate/INFORME_RECUPERADOS.txt' in usbf
        print(('OK   ' if ok else 'MAL  ') + 'el informe'); fallos += not ok
        carta = [(crc, r) for crc, n, r in borrados if 'carta' in r][0]
        got = [k for k in usbf if k.startswith('/DesdeFAT/') and not k.endswith('INFORME_RECUPERADOS.txt')]
        ok = len(got) == 1 and usbf[got[0]] == carta[0] and T.parecido(carta[1], got[0][len('/DesdeFAT'):], True)
        print(('OK   ' if ok else 'MAL  ') + 'FAT32: solo la carta, que perdio la primera letra (%s), igual' % got); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
