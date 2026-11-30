#!/usr/bin/env python3
"""SOMA_429_MINERO: copiar y recuperar a un disco interno con NTFS (Windows) de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_429.py

Discos: SATA con MBR (p1 un NTFS nuevo de 128 MiB con dos archivos de antes puestos con ntfscp, p2 el ext4 del 409, p3 el NTFS del
408, p4 un NTFS con Windows hibernado) y un NVMe con el NTFS con borrados del 417. En SOMA: el hibernado no se deja desbloquear,
bloqueado por defecto, desbloquear el nuevo, copiar todo el ext4 (con Mayus.txt y mayus.txt: en Windows son el mismo nombre, asi
que uno sale renombrado) y una carpeta del otro NTFS, cortar desde NTFS no, recuperar los borrados del NVMe al NTFS, bloquear, y
se puede volver a desbloquear (el volumen quedo limpio). Desde el anfitrion: tests/ntfs_revisa.py, ntfsfix -n y ntfsresize -i -n
sin quejas; lo copiado y lo recuperado igual (contenido y fecha) que el original, leido con Python y con ntfscat; lo que ya habia
intacto y las demas particiones y el NVMe iguales byte a byte."""
import hashlib, os, re, shutil, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402
import test_minero_417 as T    # noqa: E402
import ntfs_revisa as R        # noqa: E402

ORDENES = [
    '@20000', 'minero',
    'minero desbloquea sda4',
    'minero cp sda2:/ sda1:/Linux',
    'minero desbloquea sda1', 'minero destinos',
    'minero cp sda2:/ sda1:/Linux', '@20000', 'minero estado',
    'minero cp sda3:/Carpeta sda1:/Rescate', '@8000', 'minero estado',
    'minero corta sda1:/Linux nvme0:/x',
    'minero ls sda1:/Linux',
    'minero borrados nvme0', '@8000', 'minero borrados nvme0',
    'minero recupera nvme0 sda1:/Recuperados', '@12000', 'minero estado',
    'minero bloquea sda1', 'minero cp sda3:/Carpeta sda1:/X', '@500',
    'minero desbloquea sda1', 'minero bloquea sda1',
]


def herramienta(n):
    for d in ('', '/sbin/', '/usr/sbin/'):
        p = shutil.which(d + n) if d else shutil.which(n)
        if p:
            return p
    return None


def ntfs(path, mib, etiqueta, poner=()):
    if os.path.exists(path):
        os.unlink(path)
    with open(path, 'wb') as f:
        f.truncate(mib << 20)
    subprocess.run([herramienta('mkntfs'), '-q', '-F', '-f', '-L', etiqueta, path], check=True, capture_output=True)
    for origen, destino in poner:
        subprocess.run([herramienta('ntfscp'), '-f', path, origen, destino], check=True, capture_output=True)


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)'); return 2
    if not shutil.which('qemu-system-x86_64') or not all(herramienta(n) for n in ('mkntfs', 'ntfscp', 'ntfscat', 'ntfsfix', 'ntfsresize', 'debugfs')):
        print('faltan qemu-system-x86_64, ntfs-3g (mkntfs, ntfscp, ntfscat, ntfsfix, ntfsresize) o e2fsprogs (debugfs)'); return 2
    fallos = 0
    esp = T.lista_esperada()
    borrados = [(crc, n, r) for k, crc, n, r in esp if k == 'B']
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        ya = os.path.join(d, 'ya_estaba.jpg'); open(ya, 'wb').write(os.urandom(300000))
        leeme = os.path.join(d, 'leeme.txt'); open(leeme, 'wb').write(b'lo de antes\n')
        nuevo = os.path.join(d, 'nuevo.img'); ntfs(nuevo, 128, 'WINDOWS', ((ya, '/ya_estaba.jpg'), (leeme, '/leeme.txt')))
        hib = os.path.join(d, 'hiberfil'); open(hib, 'wb').write(b'HIBR' + bytes(65532))
        hibernado = os.path.join(d, 'hibernado.img'); ntfs(hibernado, 16, 'HIBERNADO', ((hib, '/hiberfil.sys'),))
        partes, datos, lba = [], [], 2048
        for blob, t in ((open(nuevo, 'rb').read(), 0x07), (P.fija('ext4_409'), 0x83), (P.fija('ntfs_408'), 0x07), (open(hibernado, 'rb').read(), 0x07)):
            n = (len(blob) + 511) // 512
            partes.append((lba, n, t)); datos.append((lba, blob)); lba += (n + 2047) // 2048 * 2048
        with open(im['sata'], 'wb') as f:
            f.truncate((lba + 2048) * 512); f.write(P.mbr(partes))
            for l, b in datos:
                f.seek(l * 512); f.write(b)
        shutil.copy(T.fijo(d, 'ntfs'), im['nvme'])
        nvme_antes = hashlib.sha256(open(im['nvme'], 'rb').read()).hexdigest()

        def parte(i):
            l, n, _ = partes[i]
            with open(im['sata'], 'rb') as f:
                f.seek(l * 512); return f.read(n * 512)
        antes = {i: hashlib.sha256(parte(i)).hexdigest() for i in (1, 2, 3)}
        sal = P.qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '200')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
        nb = len(borrados)
        casos = [
            ('hibernado: no', 'minero desbloquea sda4', 0, r'hibernado'),
            ('bloqueado de entrada', 'minero cp sda2:/ sda1:/Linux', 0, r'bloqueado[\s\S]*minero desbloquea sda1'),
            ('se desbloquea el NTFS limpio', 'minero desbloquea sda1', 0, r'Desbloqueado: El Minero puede escribir en sda1[\s\S]*chkdsk /scan'),
            ('aparece en los destinos', 'minero destinos', 0, r'sda1:/ +\(disco interno, NTFS[^\n]*desbloqueado'),
            ('todo el ext4 del 409 al NTFS', 'minero estado', 0, r'terminada \(sda2:/ -> sda1:/Linux\)[\s\S]*166 de 166 archivos[\s\S]*errores 0'),
            ('una carpeta del otro NTFS', 'minero estado', 1, r'terminada \(sda3:/Carpeta -> sda1:/Rescate\)[\s\S]*verificados 2, errores 0'),
            ('cortar desde NTFS: no', 'minero corta sda1:/Linux nvme0:/x', 0, r'cortar de un disco con NTFS todavia no'),
            ('lo copiado se ve al explorar', 'minero ls sda1:/Linux', 0, r'\.txt'),
            ('recupera al NTFS', 'minero estado', 2, r'terminado\n +%d de %d archivos[\s\S]*comprobados %d, errores 0' % (nb, nb, nb)),
            ('bloqueado otra vez', 'minero cp sda3:/Carpeta sda1:/X', 0, r'bloqueado'),
            ('queda limpio: se vuelve a desbloquear', 'minero desbloquea sda1', 1, r'Desbloqueado: El Minero puede escribir en sda1'),
        ]
        for nombre, orden, n, patron in casos:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1; print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))
        print('--- desde el anfitrion')
        ok = all(hashlib.sha256(parte(i)).hexdigest() == antes[i] for i in antes) and hashlib.sha256(open(im['nvme'], 'rb').read()).hexdigest() == nvme_antes
        print(('OK   ' if ok else 'MAL  ') + 'las otras particiones del SATA y el NVMe no han cambiado ni un byte'); fallos += not ok
        escrito = os.path.join(d, 'escrito.img')
        open(escrito, 'wb').write(parte(0))
        q = R.revisa(escrito)
        print(('OK   ' if not q else 'MAL  ') + 'tests/ntfs_revisa.py: %s' % (q[:5] or 'sin quejas')); fallos += bool(q)
        for nombre, args in (('ntfsfix -n', ['ntfsfix', '-n', escrito]), ('ntfsresize -i -n', ['ntfsresize', '-i', '-f', '-n', escrito])):
            r = subprocess.run([herramienta(args[0])] + args[1:], capture_output=True, text=True)
            ok = r.returncode == 0 and 'rror' not in r.stdout + r.stderr
            print(('OK   ' if ok else 'MAL  ') + nombre); fallos += not ok
            if not ok: print('     ' + (r.stdout + r.stderr)[-600:].replace('\n', '\n     '))
        todo = {k: v for k, v in R.lista(escrito).items()}
        crc = {k: '%08x' % zlib.crc32(v[1]) for k, v in todo.items() if not v[0]}
        ok = crc.get('/ya_estaba.jpg') == '%08x' % zlib.crc32(open(ya, 'rb').read()) and crc.get('/leeme.txt') == '%08x' % zlib.crc32(b'lo de antes\n')
        print(('OK   ' if ok else 'MAL  ') + 'lo que ya habia sigue igual'); fallos += not ok
        ref = P.lista_ref('ext4_409')
        linux = sorted(v for k, v in crc.items() if k.startswith('/Linux/') and not k.endswith('/INFORME_MINERO.txt'))
        ok = linux == sorted(ref.values())
        dobles = [k for k in crc if k.startswith('/Linux') and re.search(r' \(2\)', k)]
        print(('OK   ' if ok else 'MAL  ') + 'ext4 -> NTFS: %d archivos iguales (renombrados por mayusculas: %s)' % (len(linux), dobles or 'ninguno')); fallos += not ok
        mal = []
        for k, v in ref.items():
            base, ext = os.path.splitext(k)
            if crc.get('/Linux' + k) != v and crc.get('/Linux' + base + ' (2)' + ext) != v: mal.append(k)
        ok = bool(dobles) and not mal
        print(('OK   ' if ok else 'MAL  ') + 'cada uno en su sitio, o al lado con (2) si choca en mayusculas (mal: %s)' % (mal[:5] or 'ninguno')); fallos += not ok
        r2 = {k: v for k, v in P.lista_ref('ntfs_408').items() if k.startswith('/Carpeta/')}
        mal = [k for k in r2 if crc.get('/Rescate' + k) != r2[k]]
        ok = len(r2) == 2 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'NTFS -> NTFS: %d archivos (distintos: %s)' % (len(r2), mal or 'ninguno')); fallos += not ok
        origen = os.path.join(d, 'origen.img'); open(origen, 'wb').write(parte(1))

        def mtime(img, r):
            o = subprocess.run([herramienta('debugfs'), '-R', 'stat "%s"' % r, img], capture_output=True, text=True).stdout
            m = re.search(r'mtime: (0x[0-9a-f]+)', o)
            return int(m.group(1), 16) if m else None
        prueba = [k for k in sorted(ref) if ('/Linux' + k) in todo][:12]
        mal = [k for k in prueba if mtime(origen, k) is None or mtime(origen, k) != todo['/Linux' + k][2]]
        ok = len(prueba) == 12 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'con la fecha de modificacion del original (%d mirados; distintos: %s)' % (len(prueba), mal or 'ninguno')); fallos += not ok
        mal = [k for k in list(crc)[:40] if subprocess.run([herramienta('ntfscat'), escrito, k], capture_output=True).stdout != todo[k][1]]
        ok = not mal
        print(('OK   ' if ok else 'MAL  ') + 'ntfscat (de ntfs-3g) lee lo mismo (40 mirados; distintos: %s)' % (mal or 'ninguno')); fallos += not ok
        ok = '/Rescate/INFORME_MINERO.txt' in todo and '/Linux/INFORME_MINERO.txt' in todo and b'chkdsk /scan' in todo['/Linux/INFORME_MINERO.txt'][1]
        print(('OK   ' if ok else 'MAL  ') + 'los informes (con el aviso de chkdsk)'); fallos += not ok
        malos = [r for c, n, r in borrados if n and crc.get('/Recuperados' + r) != c]
        ok = not malos and '/Recuperados/INFORME_RECUPERADOS.txt' in todo
        print(('OK   ' if ok else 'MAL  ') + 'borrados -> NTFS: %d en su carpeta e iguales (distintos: %s)' % (nb, malos or 'ninguno')); fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
