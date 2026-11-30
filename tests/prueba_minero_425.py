#!/usr/bin/env python3
"""SOMA_425_MINERO: por firmas solo en lo libre, de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_425.py

Un SATA con MBR y un NTFS (mkntfs) con una foto y un PDF que siguen ahi (ntfscp) y otras dos fotos escritas en sitios libres (como
si se hubieran borrado). En SOMA: minero firmas sda1 libre solo encuentra las de lo libre; minero firmas sda1 (todo) las encuentra
todas; sobre un disco entero, "libre" no se deja (no hay sistema de archivos que diga que esta libre). Desde el anfitrion: el disco
no ha cambiado."""
import hashlib, os, re, shutil, subprocess, sys, tempfile

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import test_minero_418 as B   # noqa: E402
import test_minero_425 as L   # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero firmas sda libre',
    'minero firmas sda1 libre', '@8000', 'minero estado', 'minero firmas sda1',
    'minero firmas sda1 jpg', '@12000', 'minero estado', 'minero firmas sda1', '@500',
]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64') or not all(L.herramienta(n) for n in ('mkntfs', 'ntfscp')):
        print('faltan qemu-system-x86_64 o ntfs-3g'); return 2
    fallos = 0
    import random
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        exe, _ = L.compila(d)
        rnd = random.Random(4250)
        sigue = [B.jpeg(rnd, 150000), B.pdf(rnd, 30000)]
        fuera = [B.jpeg(rnd, 220000), B.jpeg(rnd, 60000)]
        ntfs = os.path.join(d, 'ntfs.img')
        with open(ntfs, 'wb') as f: f.truncate(64 << 20)
        subprocess.run([L.herramienta('mkntfs'), '-q', '-F', '-f', ntfs], check=True, capture_output=True)
        for i, x in enumerate(sigue):
            p = os.path.join(d, 's%d.bin' % i); open(p, 'wb').write(x)
            subprocess.run([L.herramienta('ntfscp'), '-f', ntfs, p, 'sigue%d.bin' % i], check=True, capture_output=True)
        for x, s in zip(fuera, L.sitios_libres(exe, ntfs, fuera, 8)):
            with open(ntfs, 'r+b') as f: f.seek(s * 512); f.write(x)
        blob = open(ntfs, 'rb').read()
        with open(im['sata'], 'wb') as f:
            f.truncate((2048 + len(blob) // 512 + 2048) * 512); f.write(P.mbr([(2048, len(blob) // 512, 0x07)]))
            f.seek(2048 * 512); f.write(blob)
        antes = hashlib.sha256(open(im['sata'], 'rb').read()).hexdigest()
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '120')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        casos = [
            ('libre no vale con un disco entero', 'minero firmas sda libre', 0, r'hace falta un volumen'),
            ('busca solo en lo libre', 'minero firmas sda1 libre', 0, r'solo en lo libre de sda1'),
            ('encuentra las dos borradas', 'minero estado', 0, r'Firmas en sda1: \(solo en lo libre\) 2 encontrados \(enteros 2'),
            ('en todo y solo fotos: las tres', 'minero estado', 1, r'Firmas en sda1: 3 encontrados \(enteros 3'),
        ]
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        ok = hashlib.sha256(open(im['sata'], 'rb').read()).hexdigest() == antes
        print(('OK   ' if ok else 'MAL  ') + 'el disco no ha cambiado ni un byte'); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
