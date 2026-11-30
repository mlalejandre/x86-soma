#!/usr/bin/env python3
"""SOMA_416_MINERO: imagenes de disco de El Minero de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_416.py

Los discos de tests/prueba_minero_414.py, con un USB de destino mas grande. En SOMA:
  - imagen de una particion (sda1, NTFS), de un disco sin tabla (nvme0) cortada a la mitad y seguida, y del disco SATA entero
  - otra vez la de sda1: como ya esta terminada, sale una nueva "sda1 (2).img"
  - una copia mientras se hace una imagen: no se deja; el disco del sistema: tampoco
Desde el anfitrion: cada imagen es igual byte a byte a su origen, su .sha256 es el de hashlib, hay informe y los discos internos
no han cambiado."""
import hashlib, os, re, shutil, subprocess, sys, tempfile

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402

D = '/usb/MINERO/imagenes'
ORDENES = [
    '@20000', 'minero',
    'minero imagen sda1 ' + D, '@8000', 'minero estado',
    'minero imagen nvme0 ' + D, '@700', 'minero cancelar', '@3000', 'minero estado',
    'minero imagen nvme0 ' + D, '@45000', 'minero estado',
    'minero imagen sda ' + D, 'minero cp sda1:/Carpeta /usb/MINERO/x', '@70000', 'minero estado',
    'minero imagen sda1 ' + D, '@8000', 'minero estado',
    'minero imagen vda ' + D, 'minero imagen nada ' + D, '@500',
]
ESPERADO = [
    ('imagen de sda1 nueva', 'minero imagen sda1 ' + D, 0, r'Imagen nueva: /usb/MINERO/imagenes/sda1\.img'),
    ('sda1 terminada y comprobada', 'minero estado', 0, r'terminada[\s\S]*SHA-256: [0-9a-f]{64} \(comprobada'),
    ('nvme0 cancelada', 'minero estado', 1, r'parada[\s\S]*cancelada'),
    ('nvme0 sigue donde iba', 'minero imagen nvme0 ' + D, 1, r'Se sigue la imagen que estaba a medias: /usb/MINERO/imagenes/nvme0\.img'),
    ('nvme0 terminada', 'minero estado', 2, r'terminada[\s\S]*SHA-256: [0-9a-f]{64} \((comprobada|no se puede comparar)'),
    ('sin copias durante la imagen', 'minero cp sda1:/Carpeta /usb/MINERO/x', 0, r'se esta haciendo una imagen'),
    ('disco entero terminado', 'minero estado', 3, r'terminada \(el disco entero sda[\s\S]*SHA-256: [0-9a-f]{64} \(comprobada'),
    ('una terminada no se pisa', 'minero imagen sda1 ' + D, 1, r'Imagen nueva: /usb/MINERO/imagenes/sda1 \(2\)\.img'),
    ('el disco del sistema no', 'minero imagen vda ' + D, 0, r'disco del sistema'),
    ('lo que no existe', 'minero imagen nada ' + D, 0, r'no conozco ese disco'),
]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64'); return 2
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        # USB de destino de 300 MiB (caben las cuatro imagenes)
        part, vacio = os.path.join(d, 'usbgrande.img'), os.path.join(d, 'vacio2')
        os.makedirs(vacio)
        subprocess.run([im['exe'], '--hazexfat', part, '300', vacio], check=True, stdout=subprocess.DEVNULL)
        pb = open(part, 'rb').read()
        with open(im['usb'], 'wb') as f:
            f.truncate((2048 + len(pb) // 512 + 2048) * 512); f.write(P.mbr([(2048, len(pb) // 512, 0x07)]))
            f.seek(2048 * 512); f.write(pb)
        antes = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '330')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        for nombre, orden, n, patron in ESPERADO:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        despues = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        ok = antes == despues
        print(('OK   ' if ok else 'MAL  ') + 'los discos internos no han cambiado ni un byte'); fallos += not ok
        sale = os.path.join(d, 'sale'); os.makedirs(sale)
        subprocess.run([im['exe'], im['usb'], '--lba', '2048', '--copia', '/imagenes', sale], capture_output=True)
        dentro = os.path.join(sale, 'Minero', 'imagenes')
        sata = open(im['sata'], 'rb').read()
        lba1 = int.from_bytes(sata[446 + 8:446 + 12], 'little'); n1 = int.from_bytes(sata[446 + 12:446 + 16], 'little')
        origenes = {'sda1.img': sata[lba1 * 512:(lba1 + n1) * 512], 'nvme0.img': open(im['nvme'], 'rb').read(), 'sda.img': sata,
                    'sda1 (2).img': sata[lba1 * 512:(lba1 + n1) * 512]}
        for nombre, esp in origenes.items():
            r = os.path.join(dentro, nombre)
            got = open(r, 'rb').read() if os.path.exists(r) else b''
            ok = got == esp
            h = open(r + '.sha256').read().split() if os.path.exists(r + '.sha256') else ['', '']
            ok2 = h[0] == hashlib.sha256(esp).hexdigest() and h[1] == nombre.split(' ')[0] or (h[0] == hashlib.sha256(esp).hexdigest() and nombre in ' '.join(h[1:]))
            inf = open(r + '.txt', encoding='utf-8', errors='replace').read() if os.path.exists(r + '.txt') else ''
            print(('OK   ' if ok else 'MAL  ') + '%s: igual al origen (%d bytes)' % (nombre, len(esp))); fallos += not ok
            print(('OK   ' if ok2 else 'MAL  ') + '%s.sha256 como sha256sum' % nombre); fallos += not ok2
            ok3 = 'Resultado: terminada' in inf and 'SHA-256 de la imagen' in inf
            print(('OK   ' if ok3 else 'MAL  ') + '%s.txt (el informe)' % nombre); fallos += not ok3
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
