#!/usr/bin/env python3
"""SOMA_1256_ADELANTO: lo que tarda el disco duro de SOMA PC dentro de SOMA, en QEMU: 8000 sectores seguidos de uno en uno y 2000 salteados (tests/asm/pc_disco_1256.asm), y que
lo leido es lo que hay en la imagen aunque a la vez se pida el texto de la pantalla cada dos por tres.
    make ARCH=x86_64 && python3 tests/prueba_somapc_adelanto_1256.py"""
import os, re, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    N = 16 * 63 * 20
    duro = bytearray(b''.join(struct.pack('<I', (i * 2654435761 + 7) & 0xFFFFFFFF) for i in range(N * 128))); duro[:512] = bytes(510) + b'\x55\xAA'
    pal = lambda s, o: struct.unpack_from('<I', duro, s * 512 + o)[0]
    suma = lambda a, n, p: sum(pal(a + i * p, 0) + pal(a + i * p, 508) for i in range(n)) & 0xFFFFFFFF
    quiere = ('%08X' % suma(64, 8000, 1), '%08X' % suma(9000, 2000, 5))
    ordenes = ['@12000', 'abrir somapc', 'abrir somapc modelo 486', 'abrir somapc disco a /usb/PCDISCOS/prueba.img', 'abrir somapc disco c /usb/PCDISCOS/duro.img', 'abrir somapc enciende'] + ['sleep 200', 'abrir somapc texto'] * 90 + ['abrir somapc apaga', 'sleep 1000', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        usb, raw, fd, hd = (os.path.join(d, n) for n in ('usb.img', 'serie.txt', 'prueba.img', 'duro.img'))
        subprocess.check_call(['nasm', '-f', 'bin', os.path.join(RAIZ, 'tests', 'asm', 'pc_disco_1256.asm'), '-o', fd])
        with open(fd, 'ab') as f:
            f.write(bytes(1474560 - 512))
        open(hd, 'wb').write(duro)
        subprocess.check_call(['mformat', '-C', '-T', '131072', '-h', '64', '-s', '32', '-v', 'PCDISCOS', '-i', usb, '::'])
        subprocess.check_call(['mcopy', '-i', usb, fd, hd, '::'])
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', os.environ.get('NUCLEOS', '2'), '-cdrom', os.environ.get('ISO', ISO), '-boot', 'd', '-device', 'qemu-xhci,id=x',
                              '-drive', 'if=none,id=u,format=raw,file=' + usb, '-device', 'usb-storage,drive=u,bus=x.0', '-smbios', 'type=1,serial=soma-auto',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw, '-display', 'none'], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        s = ''; t1 = t3 = 0.0; fin = time.time() + int(os.environ.get('ESPERA', '240'))
        while time.time() < fin and not t3 and q.poll() is None:
            time.sleep(0.05); s = open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '') if os.path.exists(raw) else ''; u = s.split('EMPIEZA ')[-1] if 'EMPIEZA ' in s else ''
            if u and not t1: t1 = time.time()
            if t1 and 'HECHO' in u: t3 = time.time()
        q.kill(); q.wait()
    m = re.search(r'EMPIEZA ([0-9A-F]{8}) ([0-9A-F]{8}) HECHO', s)
    if not m or not t3:
        print('prueba_somapc_adelanto_1256: FALLO: no ha acabado'); print(s[-1500:]); return 1
    print('  8000 sectores seguidos y 2000 salteados: %.1f s' % (t3 - t1))
    ok = m.groups() == quiere and 'PANIC' not in s
    if not ok:
        print('  sale', m.groups(), 'y tenia que salir', quiere)
    print('prueba_somapc_adelanto_1256:', 'OK' if ok else 'FALLO: lo leido no es lo que hay'); return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
