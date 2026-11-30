#!/usr/bin/env python3
"""SOMA_423_MINERO: cortar de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_423.py

Discos: SATA con MBR (p1 el NTFS del 408, p2 un ext4 con fotos, documentos, un enlace y una carpeta grande), un NVMe en ext4 y el
USB de exFAT de tests/prueba_minero_414.py. En SOMA: no se corta de un disco bloqueado ni de un NTFS, ni un volumen entero;
desbloquear y cortar al USB y al NVMe; una carpeta con un enlace (que no se copia) no se quita del origen. Desde el anfitrion:
e2fsck -fn sin quejas en los dos ext4, lo cortado esta en el destino igual que era y ya no esta en el origen, lo demas sigue igual."""
import hashlib, os, re, shutil, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import prueba_minero_421 as Q  # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero corta sda2:/Fotos /usb/MINERO/Fotos',
    'minero corta sda1:/Carpeta /usb/MINERO/X',
    'minero desbloquea sda2', 'minero corta sda2:/ /usb/MINERO/Todo',
    'minero corta sda2:/Fotos /usb/MINERO/Cortado', '@8000', 'minero estado',
    'minero desbloquea nvme0', 'minero corta sda2:/Documentos nvme0:/Movido', '@10000', 'minero estado',
    'minero corta sda2:/ConEnlace nvme0:/ConEnlace', '@6000', 'minero estado',
    'minero ls sda2', '@500',
]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64') or not all(Q.herramienta(n) for n in ('mke2fs', 'debugfs', 'e2fsck')):
        print('faltan qemu-system-x86_64 o e2fsprogs'); return 2
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        src = os.path.join(d, 'origen')
        import random
        r = random.Random(423)
        for c in ('Fotos/2024', 'Documentos/viejos', 'ConEnlace', 'Queda'):
            os.makedirs(os.path.join(src, c))
        for i in range(12): open(os.path.join(src, 'Fotos/2024/IMG_%04d.jpg' % i), 'wb').write(r.randbytes(r.randrange(20000, 400000)))
        for i in range(300): open(os.path.join(src, 'Documentos/doc_%03d_con_nombre_largo.txt' % i), 'wb').write(r.randbytes(r.randrange(0, 3000)))
        open(os.path.join(src, 'Documentos/viejos/grande.bin'), 'wb').write(r.randbytes(6 << 20))
        open(os.path.join(src, 'ConEnlace/a.txt'), 'w').write('a')
        os.symlink('a.txt', os.path.join(src, 'ConEnlace/enlace'))
        open(os.path.join(src, 'Queda/no_se_toca.txt'), 'w').write('sigo aqui\n')
        ref = {}
        for raiz, _, fs in os.walk(src):
            for f in fs:
                p = os.path.join(raiz, f)
                if not os.path.islink(p): ref['/' + os.path.relpath(p, src)] = '%08x' % zlib.crc32(open(p, 'rb').read())
        ext = os.path.join(d, 'ext.img'); Q.ext4(ext, 96, 'DATOS', src)
        partes, datos, lba = [], [], 2048
        for blob, t in ((P.fija('ntfs_408'), 0x07), (open(ext, 'rb').read(), 0x83)):
            n = (len(blob) + 511) // 512
            partes.append((lba, n, t)); datos.append((lba, blob)); lba += (n + 2047) // 2048 * 2048
        with open(im['sata'], 'wb') as f:
            f.truncate((lba + 2048) * 512); f.write(P.mbr(partes))
            for l, b in datos:
                f.seek(l * 512); f.write(b)
        Q.ext4(im['nvme'], 64, 'RESCATE')

        def parte(i):
            l, n, _ = partes[i]
            with open(im['sata'], 'rb') as f:
                f.seek(l * 512); return f.read(n * 512)
        ntfs_antes = hashlib.sha256(parte(0)).hexdigest()
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '150')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        casos = [
            ('no se corta de un disco bloqueado', 'minero corta sda2:/Fotos /usb/MINERO/Fotos', 0, r'tiene que estar desbloqueado'),
            ('ni de un NTFS', 'minero corta sda1:/Carpeta /usb/MINERO/X', 0, r'tiene que estar desbloqueado'),
            ('ni un volumen entero', 'minero corta sda2:/ /usb/MINERO/Todo', 0, r'volumen entero'),
            ('corta al USB', 'minero estado', 0, r'terminada \(sda2:/Fotos -> /usb/MINERO/Cortado\)[\s\S]*errores 0[\s\S]*Cortado: copiado, comprobado y quitado de sda2'),
            ('corta al NVMe (ext4 a ext4)', 'minero estado', 1, r'terminada \(sda2:/Documentos -> nvme0:/Movido\)[\s\S]*Cortado: copiado, comprobado y quitado de sda2'),
            ('con un enlace no se quita nada', 'minero estado', 2, r'No se ha quitado nada del origen: habia cosas que no se copian'),
            ('el origen como queda', 'minero ls sda2', 0, r'ConEnlace/[\s\S]*Queda/'),
        ]
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        ok = hashlib.sha256(parte(0)).hexdigest() == ntfs_antes
        print(('OK   ' if ok else 'MAL  ') + 'el NTFS no ha cambiado ni un byte'); fallos += not ok
        orig = os.path.join(d, 'orig.img'); open(orig, 'wb').write(parte(1))
        for nombre, img in (('origen (SATA)', orig), ('NVMe', im['nvme'])):
            rc, txt = Q.fsck(img)
            print(('OK   ' if rc == 0 else 'MAL  ') + 'e2fsck -fn del ext4 %s: %d' % (nombre, rc)); fallos += rc != 0
            if rc: print('     ' + txt.replace('\n', '\n     '))
        queda = Q.saca(orig, d, '/')
        esperado = {k: v for k, v in ref.items() if k.startswith('/ConEnlace/') or k.startswith('/Queda/')}
        esperado['/ConEnlace/enlace'] = ref['/ConEnlace/a.txt']        # el enlace (debugfs lo saca como su destino)
        ok = queda == esperado
        print(('OK   ' if ok else 'MAL  ') + 'en el origen queda solo lo que no se corto (%d archivos)' % len(queda)); fallos += not ok
        if not ok: print('     sobra %s, falta %s' % (sorted(set(queda) - set(esperado))[:5], sorted(set(esperado) - set(queda))[:5]))
        usbf = P.usb_lista(im)
        mal = [k for k, v in ref.items() if k.startswith('/Fotos/') and usbf.get('/Cortado' + k) != v]
        ok = not mal
        print(('OK   ' if ok else 'MAL  ') + 'Fotos en el USB, iguales (distintos: %s)' % (mal or 'ninguno')); fallos += not ok
        nv = Q.saca(im['nvme'], d, '/')
        mal = [k for k, v in ref.items() if k.startswith('/Documentos/') and nv.get('/Movido' + k) != v]
        ok = not mal and '/Movido/INFORME_MINERO.txt' in nv
        print(('OK   ' if ok else 'MAL  ') + 'Documentos en el NVMe, iguales (distintos: %s)' % (mal[:5] or 'ninguno')); fallos += not ok
        inf = subprocess.run([Q.herramienta('debugfs'), '-R', 'cat /Movido/INFORME_MINERO.txt', im['nvme']], capture_output=True, text=True).stdout
        ok = 'QUITADO DEL ORIGEN /Documentos' in inf
        print(('OK   ' if ok else 'MAL  ') + 'el informe dice lo que se quito'); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
