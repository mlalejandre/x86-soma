#!/usr/bin/env python3
"""SOMA_414_MINERO: El Minero de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_414.py

Discos de prueba:
  - SATA (AHCI) con MBR: p1 NTFS (imagen del 408), p2 ext4 (la del 409, con el diario a medias),
    p3 FAT32 (tools/mkfat.py) y p4 un BitLocker falso
  - NVMe sin tabla, todo exFAT (hecho con el exfat.c de SOMA)
  - USB con MBR y una particion exFAT "MINERO": el destino (/usb/MINERO)
En SOMA: minero discos, avisos (BitLocker, diario), listar carpetas, copiar al USB, errores claros.
Despues, desde el anfitrion: los discos internos siguen igual byte a byte y lo copiado al USB coincide
con el original (CRC32 de cada archivo, leyendo el exFAT con tests/test_minero_413.c).
"""
import base64, gzip, hashlib, os, random, re, shutil, struct, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import mkfat  # noqa: E402

ORDENES = [
    '@20000', 'minero', 'minero destinos', 'minero ls sda1', 'minero ls sda2:/Carpeta', 'minero ls sda3',
    'minero ls nvme0:/Proyecto', 'minero ls sda4',
    'minero cp sda1:/Carpeta /usb/MINERO/Rescate', '@8000', 'minero estado',
    'minero cp nvme0:"/Proyecto" /usb/MINERO/Rescate', '@12000', 'minero estado',
    'minero cp nvme0:/NoExiste /usb/MINERO/Rescate',
    'minero cp sda4:/ /usb/MINERO/X',
    'minero cp sda1:/ /sistema',
    'minero cp sda2:/ /usb/MINERO/Linux', '@15000', 'minero estado',
    'minero cp sda1:/residente.txt /usb/MINERO', '@4000', 'minero estado', '@500',
]

ESPERADO = [
    ('el NTFS se ve', 'minero', 0, r'sda1 +NTFS'),
    ('el ext4 se ve y avisa del diario', 'minero', 0, r'sda2 +ext4[^\n]*\n +AVISO: no se apago bien'),
    ('el FAT32 se ve', 'minero', 0, r'sda3 +FAT'),
    ('el BitLocker se reconoce', 'minero', 0, r'sda4 +BitLocker[^\n]*\n +AVISO: cifrado con BitLocker'),
    ('el NVMe exFAT se ve', 'minero', 0, r'nvme0 +exFAT'),
    ('el USB aparece como destino', 'minero destinos', 0, r'/usb/MINERO'),
    ('lista la raiz del NTFS', 'minero ls sda1', 0, r'Carpeta/[\s\S]*residente\.txt'),
    ('lista una carpeta del ext4', 'minero ls sda2:/Carpeta', 0, r'Sub/'),
    ('lista el FAT32', 'minero ls sda3', 0, r'Carpeta/'),
    ('lista el exFAT', 'minero ls nvme0:/Proyecto', 0, r'informe final\.pdf'),
    ('el cifrado no se lista', 'minero ls sda4', 0, r'cifrado'),
    ('copia del NTFS terminada', 'minero estado', 0, r'terminada[\s\S]*verificados 2, errores 0'),
    ('copia del exFAT con comillas', 'minero estado', 1, r'terminada \(nvme0:/Proyecto[\s\S]*31 de 31 archivos[\s\S]*errores 0'),
    ('origen que no existe: nada en el destino', 'minero cp nvme0:/NoExiste /usb/MINERO/Rescate', 0, r'minero: no existe'),
    ('el cifrado no se copia', 'minero cp sda4:/ /usb/MINERO/X', 0, r'BitLocker'),
    ('el destino tiene que ser una unidad', 'minero cp sda1:/ /sistema', 0, r'tiene que estar en el pendrive'),
    ('copia a la raiz del USB', 'minero estado', 3, r'terminada \(sda1:/residente\.txt[\s\S]*1 de 1 archivos'),
    ('copia de todo el ext4', 'minero estado', 2, r'terminada \(sda2:/[\s\S]*166 de 166 archivos[\s\S]*verificados 166, errores 0'),
]


def fija(n):
    return gzip.decompress(base64.b64decode(''.join(open(os.path.join(RAIZ, 'tests', n + '.img.gz.b64')).read().split())))


def mbr(partes):
    m = bytearray(512)
    for i, (lba, n, t) in enumerate(partes):
        struct.pack_into('<B3sB3sII', m, 446 + 16 * i, 0, b'\0\0\0', t, b'\0\0\0', lba, n)
    m[510:512] = b'\x55\xAA'
    return bytes(m)


def lista_ref(n):
    return {l.split('\t')[1]: l.split('\t')[3].strip() for l in open(os.path.join(RAIZ, 'tests', n + '.lista'), encoding='utf-8') if l.startswith('F\t')}


def prepara(d):
    """Compila el lector del anfitrion y hace los tres discos en la carpeta d. Lo usa tambien tests/prueba_minero_415.py."""
    exe = os.path.join(d, 't')
    cc = os.environ.get('HOST_CC') or os.environ.get('CC') or 'cc'
    subprocess.run([cc, '-std=gnu11', '-O1', '-D_FILE_OFFSET_BITS=64', '-iquote', os.path.join(RAIZ, 'src/core'),
                    os.path.join(RAIZ, 'tests/test_minero_413.c')] +
                   [os.path.join(RAIZ, 'src/core', n + '.c') for n in ('minero_core', 'ntfs', 'ext4', 'fat', 'exfat')] + ['-o', exe], check=True)
    # SATA: MBR con NTFS, ext4, FAT32 y un BitLocker falso
    fd = mkfat.Disk(70000, 32, mbr=False)
    for p, b in mkfat.sample_files(True).items():
        fd.add_file(p, b)
    bitlocker = bytearray(4 << 20)
    bitlocker[0:3] = b'\xEB\x58\x90'; bitlocker[3:11] = b'-FVE-FS-'; bitlocker[510:512] = b'\x55\xAA'
    partes, datos, lba = [], [], 2048
    for blob, t in ((fija('ntfs_408'), 0x07), (fija('ext4_409'), 0x83), (fd.build(), 0x0C), (bytes(bitlocker), 0x07)):
        n = (len(blob) + 511) // 512
        partes.append((lba, n, t)); datos.append((lba, blob)); lba += (n + 2047) // 2048 * 2048
    sata = os.path.join(d, 'sata.img')
    with open(sata, 'wb') as f:
        f.truncate((lba + 2048) * 512); f.write(mbr(partes))
        for l, b in datos:
            f.seek(l * 512); f.write(b)
    # NVMe: exFAT sin tabla
    src = os.path.join(d, 'src'); os.makedirs(os.path.join(src, 'Proyecto', 'datos'))
    r = random.Random(5)
    for i in range(30):
        open(os.path.join(src, 'Proyecto', 'datos', 'm%02d.csv' % i), 'wb').write(r.randbytes(3000 + i * 100))
    open(os.path.join(src, 'Proyecto', 'informe final.pdf'), 'wb').write(r.randbytes(900000))
    nvme = os.path.join(d, 'nvme.img')
    subprocess.run([exe, '--hazexfat', nvme, '48', src], check=True, stdout=subprocess.DEVNULL)
    # USB destino: MBR + exFAT "MINERO"
    part, vacio = os.path.join(d, 'usbpart.img'), os.path.join(d, 'vacio')
    os.makedirs(vacio)
    subprocess.run([exe, '--hazexfat', part, '120', vacio], check=True, stdout=subprocess.DEVNULL)
    pb = open(part, 'rb').read()
    usb = os.path.join(d, 'usb.img')
    with open(usb, 'wb') as f:
        f.truncate((2048 + len(pb) // 512 + 2048) * 512); f.write(mbr([(2048, len(pb) // 512, 0x07)]))
        f.seek(2048 * 512); f.write(pb)
    hdd = os.path.join(d, 'hdd.img')
    with open(hdd, 'wb') as f:
        f.truncate(256 << 20)
    return {'exe': exe, 'sata': sata, 'nvme': nvme, 'usb': usb, 'hdd': hdd, 'src': src}


def qemu(d, im, ordenes, plazo, extra=()):
    """Arranca SOMA con los discos de prepara() y las ordenes; devuelve la salida de la serie (sin colores)."""
    raw = os.path.join(d, 'serie.txt')
    a = ['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-cdrom', ISO, '-boot', 'd',
         '-drive', 'file=%s,format=raw,if=virtio' % im['hdd'],
         '-drive', 'file=%s,format=raw,if=none,id=s0' % im['sata'], '-device', 'ide-hd,drive=s0,bus=ide.0',
         '-drive', 'file=%s,format=raw,if=none,id=n0' % im['nvme'], '-device', 'nvme,drive=n0,serial=minero',
         '-device', 'qemu-xhci,id=xhci', '-drive', 'file=%s,format=raw,if=none,id=u0' % im['usb'],
         '-device', 'usb-storage,bus=xhci.0,port=1,drive=u0',
         '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes),
         '-serial', 'file:' + raw, '-display', 'none', '-no-reboot'] + list(extra)
    try:
        subprocess.run(a, timeout=plazo, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        pass
    sal = open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')
    return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal)


def usb_lista(im):
    """{ruta: crc} de los archivos del USB de destino, leidos con el exFAT de SOMA en el anfitrion"""
    o = subprocess.run([im['exe'], im['usb'], '--lba', '2048', '--lista'], capture_output=True, text=True).stdout
    return {l.split('\t')[1]: l.split('\t')[3].strip() for l in o.splitlines() if l.startswith('F\t')}


def main():
    if not os.path.exists(ISO):
        print('falta', ISO, '(make ARCH=x86_64)')
        return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64')
        return 2
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = prepara(d)
        exe, sata, nvme, usb, src = im['exe'], im['sata'], im['nvme'], im['usb'], im['src']
        antes = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (sata, nvme)]
        sal = qemu(d, im, ORDENES, int(os.environ.get('PLAZO', '150')))

        def bloque(orden, n=0):
            p = sal.split('[CMD] ' + orden + '\n')
            return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''

        for nombre, orden, n, patron in ESPERADO:
            texto = bloque(orden, n)
            ok = re.search(patron, texto) is not None
            print(('OK   ' if ok else 'MAL  ') + nombre)
            if not ok:
                fallos += 1
                print('     ' + (texto.strip().replace('\n', '\n     ') or '(sin salida)'))

        print('--- desde el anfitrion')
        despues = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (sata, nvme)]
        ok = antes == despues
        print(('OK   ' if ok else 'MAL  ') + 'los discos internos no han cambiado ni un byte')
        fallos += not ok
        usbf = usb_lista(im)
        # exFAT: lo copiado del NVMe
        mal = vistos = 0
        for raiz, _, fs in os.walk(os.path.join(src, 'Proyecto')):
            for f in fs:
                ar = os.path.join(raiz, f)
                rel = '/Rescate/Proyecto' + ar[len(os.path.join(src, 'Proyecto')):]
                vistos += 1
                mal += usbf.get(rel) != '%08x' % zlib.crc32(open(ar, 'rb').read())
        ok = vistos == 31 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'exFAT -> USB: %d archivos, %d distintos' % (vistos, mal))
        fallos += not ok
        # NTFS: /Carpeta
        ref = {k: v for k, v in lista_ref('ntfs_408').items() if k.startswith('/Carpeta/')}
        mal = [k for k in ref if usbf.get('/Rescate' + k) != ref[k]]
        ok = len(ref) == 2 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'NTFS -> USB: %d archivos, distintos %s' % (len(ref), mal or 'ninguno'))
        fallos += not ok
        # ext4 entero: Mayus.txt y mayus.txt chocan en exFAT; el segundo queda como "mayus (2).txt"
        ref = lista_ref('ext4_409')
        mal = []
        for k, v in ref.items():
            got = usbf.get('/Linux' + k)
            if got is None and k == '/mayus.txt':
                got = usbf.get('/Linux/mayus (2).txt')
            if got != v:
                mal.append(k)
        ok = len(ref) == 166 and not mal
        print(('OK   ' if ok else 'MAL  ') + 'ext4 -> USB: %d archivos, distintos %s' % (len(ref), mal[:5] or 'ninguno'))
        fallos += not ok
        sale = os.path.join(d, 'informe'); os.makedirs(sale)
        subprocess.run([exe, usb, '--lba', '2048', '--copia', '/Linux/INFORME_MINERO.txt', sale], capture_output=True)
        inf = ''
        for raiz, _, fs in os.walk(sale):
            for f in fs:
                inf += open(os.path.join(raiz, f), encoding='utf-8', errors='replace').read()
        ok = re.search(r'RENOMBRADO /mayus\.txt[^\n]*\n +queda como [^\n]*mayus \(2\)\.txt', inf) is not None and 'SALTADO /tuberia' in inf
        print(('OK   ' if ok else 'MAL  ') + 'el informe dice que se renombro y que se salto')
        if not ok:
            fallos += 1; print(inf[:1500])
        ok = usbf.get('/residente.txt') == lista_ref('ntfs_408').get('/residente.txt')
        print(('OK   ' if ok else 'MAL  ') + 'NTFS -> raiz del USB: residente.txt igual')
        fallos += not ok
        ok = '/Rescate/INFORME_MINERO.txt' in usbf and '/Linux/INFORME_MINERO.txt' in usbf and not any(k.startswith('/X') for k in usbf)
        print(('OK   ' if ok else 'MAL  ') + 'informes en el USB y nada de las copias rechazadas')
        fallos += not ok
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
