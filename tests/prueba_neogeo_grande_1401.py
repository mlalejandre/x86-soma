#!/usr/bin/env python3
"""SOMA_1401_NEOGEO_INSPECTOR: el cartucho de Neo Geo mas grande que admite la maquina (173,5 MiB, SOMA_1400) y el mismo juego en un .zip de MAME, en un
pendrive exFAT, con su BIOS de prueba al lado. SOMA arrancado en QEMU los abre y los juega, y el inspector los mide.
    make ARCH=x86_64 && python3 tests/prueba_neogeo_grande_1401.py      (VER=1 ensena la consola serie)"""
import os, re, struct, subprocess, sys, tempfile, time, zipfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(RAIZ, 'tests'), os.path.join(RAIZ, 'tools')]
from prueba_juegoteca_854 import usb_exfat, sd, ISO
fallos = 0

def ck(ok, d):
    global fallos
    fallos += not ok
    print(('  ok   ' if ok else '  FALLO'), d)

def juego(d):
    r, b = os.path.join(d, 'j.neo'), os.path.join(d, 'b.rom')
    subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'ng_rom_692.py'), r, b], check=True)
    x = open(r, 'rb').read()
    P, S, M, V1, V2, C = struct.unpack('<6I', x[4:28]); o = 4096 + P + S + M
    cab = bytearray(x[:4096]); struct.pack_into('<6I', cab, 4, 9 << 20, 512 << 10, 4 << 20, 16 << 20, 16 << 20, 128 << 20)
    c = x[o + V1 + V2:] + os.urandom(1 << 20) * 128
    p, q, m = x[4096:4096 + P], x[4096 + P:4096 + P + S], x[4096 + P + S:o]
    neo = bytes(cab) + p.ljust(9 << 20, b'\0') + q.ljust(512 << 10, b'\0') + m.ljust(4 << 20, b'\0') + bytes(32 << 20) + c[:128 << 20]
    assert len(neo) == 4096 + (173 << 20) + (512 << 10)
    swap = lambda q: b''.join(q[i + 1:i + 2] + q[i:i + 1] for i in range(0, len(q), 2))
    zp = os.path.join(d, 'j.zip')                                  # SOMA_1403_NEOGEO_MONTON: el .zip, tambien al maximo y sin comprimir apenas (eran 64 MiB)
    with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for i in range(4):                                         # 8 chips C de 16 MiB; V: 2 de 16
            par = c[i << 25:(i + 1) << 25]; z.writestr('692-c%d.bin' % (2 * i + 1), par[0::2]); z.writestr('692-c%d.bin' % (2 * i + 2), par[1::2])
        z.writestr('692-m1.m1', m.ljust(4 << 20, b'\0')); z.writestr('692-p1.p1', swap(p.ljust(9 << 20, b'\0'))); z.writestr('692-s1.s1', q.ljust(512 << 10, b'\0'))
        for i in (1, 2): z.writestr('692-v%d.v%d' % (i, i), os.urandom(16 << 20))
    return neo, open(zp, 'rb').read(), open(b, 'rb').read()

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    with tempfile.TemporaryDirectory() as d:
        usb, raw = os.path.join(d, 'usb.img'), os.path.join(d, 's.txt')
        neo, zp, bios = juego(d)
        usb_exfat(usb, 'JUEGOS', 448)
        with open(usb, 'r+b') as f:
            u = sd.ExFat(sd.Disco(f, 448 * 2048 + 2048), 2048, 448 * 2048)
            u.mkdirs('/ng'); u.escribir('/ng/grande.neo', neo); u.escribir('/ng/grande.zip', zp); u.escribir('/ng/neo-epo.bin', bios)
        print('  .neo de %d MiB y .zip de %d MiB' % (len(neo) >> 20, len(zp) >> 20), flush=True)
        ordenes = ['@9000']
        for x in ('neo', 'zip'):
            ordenes += ['megadrive /usb/JUEGOS/ng/grande.' + x, '@90000', 'megadrive', 'megadrive inspector', '@5000', 'megadrive inspector', 'megadrive para', '@1500']
        ordenes += ['echo FIN']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x',
                              '-drive', f'if=none,id=c,file={usb},format=raw', '-device', 'usb-storage,bus=x.0,port=2,drive=c',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        try:
            for _ in range(500):
                if '[CMD] echo FIN' in leer(): break
                time.sleep(1)
        finally:
            q.kill()
        s = leer()
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive /usb'):][:6000])
    partes = s.split('[CMD] megadrive /usb/JUEGOS/ng/grande.')
    for x, t in zip(('neo', 'zip'), partes[1:] + ['', '']):
        ck('Jugando:' in t, 'el .%s se juega (%s)' % (x, (re.search(r'Jugando:.*', t) or [''])[0][:90]))
        ck('1 de 96 en la l\u00ednea 100' in t, 'y su sprite sale (el inspector: %s)' % (re.search(r'Sprites por l.*', t) or [''])[0][:70])
    print('prueba_neogeo_grande_1401:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
