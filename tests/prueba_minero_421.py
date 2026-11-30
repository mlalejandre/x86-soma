#!/usr/bin/env python3
"""SOMA_421_MINERO: copiar y recuperar a otro disco interno (ext4) de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_421.py

Discos: SATA con MBR (p1 el NTFS del 408, p2 un ext4 nuevo con cosas dentro, p3 el ext4 del 409 con el diario a medias, p4 el
NTFS con borrados del 417) y un NVMe entero en ext4. En SOMA: bloqueado por defecto, lo que no se deja desbloquear (NTFS, diario
pendiente), desbloquear, copiar del NTFS y de todo el ext4 al ext4 nuevo, no dentro del mismo volumen, recuperar borrados al NVMe
(y no al mismo disco), bloquear otra vez. Desde el anfitrion (e2fsprogs): e2fsck -fn sin quejas en los dos ext4 escritos, lo
copiado y lo recuperado igual que el original, lo que ya habia intacto y las demas particiones iguales byte a byte."""
import hashlib, os, re, shutil, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import test_minero_417 as T    # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero cp sda1:/Carpeta sda2:/Rescate',
    'minero desbloquea sda1', 'minero desbloquea sda3', 'minero desbloquea sda2', 'minero destinos',
    'minero cp sda1:/Carpeta sda2:/Rescate', '@8000', 'minero estado',
    'minero cp sda2:/Rescate sda2:/Otra',
    'minero cp sda3:/ sda2:/Linux', '@15000', 'minero estado',
    'minero ls sda2:/Rescate/Carpeta', 'minero',
    'minero borrados sda4', '@8000', 'minero borrados sda4',
    'minero recupera sda4 sda2:/Recuperados',
    'minero desbloquea nvme0', 'minero recupera sda4 nvme0:/Recuperados', '@10000', 'minero estado',
    'minero bloquea sda2', 'minero cp sda1:/Carpeta sda2:/X', '@500',
]


def herramienta(n):
    for d in ('', '/sbin/', '/usr/sbin/'):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p:
            return p
    return None


def ext4(path, mib, etiqueta, src=None):
    if os.path.exists(path):
        os.unlink(path)
    with open(path, 'wb') as f:
        f.truncate(mib << 20)
    subprocess.run([herramienta('mke2fs'), '-q', '-F', '-t', 'ext4', '-L', etiqueta, '-E', 'root_owner=0:0'] + (['-d', src] if src else []) + [path],
                   check=True, capture_output=True)


def saca(img, d, ruta):
    """{ruta: crc} de lo que hay en ruta dentro del ext4 (debugfs rdump)"""
    out = os.path.join(d, 'saca'); shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
    subprocess.run([herramienta('debugfs'), '-R', 'rdump %s %s' % (ruta, out), img], capture_output=True)
    res = {}
    for raiz, _, fs in os.walk(out):
        for f in fs:
            p = os.path.join(raiz, f)
            res['/' + os.path.relpath(p, out)] = '%08x' % zlib.crc32(open(p, 'rb').read())
    shutil.rmtree(out, ignore_errors=True)
    return res


def fsck(img):
    r = subprocess.run([herramienta('e2fsck'), '-fn', img], capture_output=True, text=True)
    return r.returncode, r.stdout[-800:]


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64') or not all(herramienta(n) for n in ('mke2fs', 'debugfs', 'e2fsck')):
        print('faltan qemu-system-x86_64 o e2fsprogs'); return 2
    fallos = 0
    esp = T.lista_esperada()
    borrados = [(crc, n, r) for k, crc, n, r in esp if k == 'B']
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        previo = os.path.join(d, 'previo'); os.makedirs(os.path.join(previo, 'Fotos'))
        open(os.path.join(previo, 'Fotos', 'ya_estaba.jpg'), 'wb').write(os.urandom(300000))
        open(os.path.join(previo, 'leeme.txt'), 'wb').write(b'lo de antes\n')
        nuevo = os.path.join(d, 'nuevo.img'); ext4(nuevo, 96, 'DATOS', previo)
        ref_previo = saca(nuevo, d, '/')
        partes, datos, lba = [], [], 2048
        for blob, t in ((P.fija('ntfs_408'), 0x07), (open(nuevo, 'rb').read(), 0x83), (P.fija('ext4_409'), 0x83), (open(T.fijo(d, 'ntfs'), 'rb').read(), 0x07)):
            n = (len(blob) + 511) // 512
            partes.append((lba, n, t)); datos.append((lba, blob)); lba += (n + 2047) // 2048 * 2048
        with open(im['sata'], 'wb') as f:
            f.truncate((lba + 2048) * 512); f.write(P.mbr(partes))
            for l, b in datos:
                f.seek(l * 512); f.write(b)
        ext4(im['nvme'], 64, 'RESCATE')

        def parte(i):
            l, n, _ = partes[i]
            with open(im['sata'], 'rb') as f:
                f.seek(l * 512); return f.read(n * 512)
        antes = {i: hashlib.sha256(parte(i)).hexdigest() for i in (0, 2, 3)}
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '170')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        nb = len(borrados)
        casos = [
            ('bloqueado de entrada', 'minero cp sda1:/Carpeta sda2:/Rescate', 0, r'bloqueado[\s\S]*minero desbloquea sda2'),
            ('en NTFS todavia no', 'minero desbloquea sda1', 0, r'en NTFS todavia no'),
            ('ext4 con el diario pendiente: no', 'minero desbloquea sda3', 0, r'no se desmonto bien'),
            ('se desbloquea el ext4 limpio', 'minero desbloquea sda2', 0, r'Desbloqueado: El Minero puede escribir en sda2'),
            ('aparece en los destinos', 'minero destinos', 0, r'sda2:/ +\(disco interno, ext4[^\n]*desbloqueado'),
            ('copia del NTFS al ext4', 'minero estado', 0, r'terminada \(sda1:/Carpeta -> sda2:/Rescate\)[\s\S]*verificados 2, errores 0'),
            ('no dentro del mismo volumen', 'minero cp sda2:/Rescate sda2:/Otra', 0, r'mismo volumen'),
            ('todo el ext4 del 409 al nuevo', 'minero estado', 1, r'terminada \(sda3:/ -> sda2:/Linux\)[\s\S]*166 de 166 archivos[\s\S]*errores 0'),
            ('lo copiado se ve al explorar', 'minero ls sda2:/Rescate/Carpeta', 0, r'Sub/|\.txt'),
            ('sale como desbloqueado', 'minero', 1, r'sda2[^\n]*\n[^\n]*desbloqueado: El Minero puede escribir'),
            ('no al mismo disco de donde se recupera', 'minero recupera sda4 sda2:/Recuperados', 0, r'mismo disco'),
            ('recupera al NVMe', 'minero estado', 2, r'terminado\n +%d de %d archivos[\s\S]*comprobados %d, errores 0' % (nb, nb, nb)),
            ('bloqueado otra vez', 'minero cp sda1:/Carpeta sda2:/X', 0, r'bloqueado'),
        ]
        casos = [c if c[0] != 'en NTFS todavia no' else ('NTFS: desde el 429 se puede (aqui no se escribe en el)', c[1], 0, r'Desbloqueado: El Minero puede escribir en sda1|no se puede escribir en sda1') for c in casos]   # SOMA_429_MINERO
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        ok = all(hashlib.sha256(parte(i)).hexdigest() == antes[i] for i in antes)
        print(('OK   ' if ok else 'MAL  ') + 'las otras particiones del SATA no han cambiado ni un byte'); fallos += not ok
        escrito = os.path.join(d, 'escrito.img')
        open(escrito, 'wb').write(parte(1))
        rc, txt = fsck(escrito)
        print(('OK   ' if rc == 0 else 'MAL  ') + 'e2fsck -fn del ext4 del SATA: %d' % rc); fallos += rc != 0
        if rc: print('     ' + txt.replace('\n', '\n     '))
        rc, txt = fsck(im['nvme'])
        print(('OK   ' if rc == 0 else 'MAL  ') + 'e2fsck -fn del ext4 del NVMe: %d' % rc); fallos += rc != 0
        if rc: print('     ' + txt.replace('\n', '\n     '))
        todo = saca(escrito, d, '/')
        mal = [k for k, v in ref_previo.items() if todo.get(k) != v]
        ok = not mal
        print(('OK   ' if ok else 'MAL  ') + 'lo que ya habia sigue igual (distintos: %s)' % (mal or 'ninguno')); fallos += not ok
        ref = {k: v for k, v in P.lista_ref('ntfs_408').items() if k.startswith('/Carpeta/')}
        mal = [k for k in ref if todo.get('/Rescate' + k) != ref[k]]
        ok = len(ref) == 2 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'NTFS -> ext4: %d archivos (distintos: %s)' % (len(ref), mal or 'ninguno')); fallos += not ok
        ref = P.lista_ref('ext4_409')
        mal = [k for k, v in ref.items() if todo.get('/Linux' + k) != v]
        ok = not mal
        print(('OK   ' if ok else 'MAL  ') + 'ext4 -> ext4: %d archivos, con Mayus.txt y mayus.txt (distintos: %s)' % (len(ref), mal[:5] or 'ninguno')); fallos += not ok
        origen = os.path.join(d, 'origen.img'); open(origen, 'wb').write(parte(2))

        def mtime(img, r):
            o = subprocess.run([herramienta('debugfs'), '-R', 'stat "%s"' % r, img], capture_output=True, text=True).stdout
            m = re.search(r'mtime: (0x[0-9a-f]+)', o)
            return m.group(1) if m else None
        prueba = sorted(ref)[:12]
        mal = [k for k in prueba if mtime(origen, k) is None or mtime(origen, k) != mtime(escrito, '/Linux' + k)]
        ok = not mal
        print(('OK   ' if ok else 'MAL  ') + 'con la fecha de modificacion del original (%d mirados; distintos: %s)' % (len(prueba), mal or 'ninguno')); fallos += not ok
        ok = '/Rescate/INFORME_MINERO.txt' in todo and '/Linux/INFORME_MINERO.txt' in todo
        print(('OK   ' if ok else 'MAL  ') + 'los informes'); fallos += not ok
        rec = saca(im['nvme'], d, '/')
        malos = [r for crc, n, r in borrados if n and rec.get('/Recuperados' + r) != crc]
        ok = not malos and '/Recuperados/INFORME_RECUPERADOS.txt' in rec
        print(('OK   ' if ok else 'MAL  ') + 'borrados -> NVMe ext4: %d en su carpeta e iguales (distintos: %s)' % (nb, malos or 'ninguno')); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
