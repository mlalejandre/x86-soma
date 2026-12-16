#!/usr/bin/env python3
"""SOMA_854_JUEGOTECA_EXPORTA: en QEMU, con un pendrive de SOMA de verdad (Mi unidad en exFAT, con una ROM de Mega Drive) y otro
USB exFAT (KINGSTON): se apunta algo en la coleccion, se exporta todo a Mi unidad (un ZIP de verdad, el del Compresor), se mira lo
que lleva, se cambia la nota y se importa (vuelve la de antes); y se exporta solo los datos al pendrive.
    make ARCH=x86_64 && python3 tests/prueba_juegoteca_854.py"""
import os, re, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def usb_exfat(path, etiqueta, mib=64):
    n = mib * 2048
    with open(path, 'wb') as f:
        f.truncate((n + 2048) * 512)
        m = bytearray(512); struct.pack_into('<B3sB3sII', m, 446, 0, b'\0\0\0', 0x07, b'\0\0\0', 2048, n); m[510:512] = b'\x55\xAA'
        f.write(bytes(m))
    with open(path, 'r+b') as f:
        sd.exfat_formatear(sd.Disco(f, n + 2048), 2048, n, etiqueta)

def rom_md():
    r = bytearray(0x20000)
    struct.pack_into('>II', r, 0, 0x00FFFE00, 0x00000200)
    r[0x100:0x110] = b'SEGA MEGA DRIVE '
    r[0x150:0x160] = b'PRUEBA 854      '
    r[0x200:0x204] = b'\x60\xFE\x4E\x71'                    # bra . (y un nop)
    return bytes(r)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); img = os.path.join(d, 'pen.img'); usb = os.path.join(d, 'usb.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/roms/megadrive'); u.escribir('/roms/megadrive/Prueba 854 (Europe).md', rom_md())
    usb_exfat(usb, 'KINGSTON')
    ordenes = ['@9000', 'megadrive roms busca', 'megadrive nota sonic the hedgehog 9', 'megadrive apunta sonic the hedgehog: lo compre en 1992',
               'megadrive juegoteca exporta todo', 'comprimido /usuario/Juegoteca.zip', 'megadrive nota sonic the hedgehog 5',
               'megadrive juegoteca importa /usuario/Juegoteca.zip', 'megadrive apunta sonic the hedgehog: despues', 'echo ANTES',
               'megadrive juegoteca exporta datos en /usb/KINGSTON', 'comprimido /usb/KINGSTON/Juegoteca.zip', 'megadrive juegoteca importa /usuario/nada.zip', 'echo FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,port=1,drive=u',
                          '-drive', f'if=none,id=c,file={usb},format=raw', '-device', 'usb-storage,bus=x.0,port=2,drive=c',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    try:
        for _ in range(500):
            if '[CMD] echo FIN' in leer(): break
            time.sleep(0.5)
        time.sleep(2)
    finally:
        q.kill()
    s = leer()
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive roms'):])
    trozo = lambda a, b: s[s.find('[CMD] ' + a):s.find('[CMD] ' + b)] if '[CMD] ' + a in s else ''
    e1 = trozo('megadrive juegoteca exporta todo', 'comprimido /usuario')
    ck('Exportada en /usuario/Juegoteca.zip' in e1 and 'juegos con datos' in e1 and '1 ROM en la lista' in e1 and '1 archivos de ROM' in e1, 'exportar todo a Mi unidad: ' + e1.strip()[-160:])
    c1 = trozo('comprimido /usuario/Juegoteca.zip', 'megadrive nota sonic the hedgehog 5')
    ck(all(x in c1 for x in ('juegoteca.txt', 'coleccion.txt', 'roms.txt', 'roms/megadrive/Prueba 854 (Europe).md')), 'el ZIP lleva sus archivos: ' + ' '.join(c1.split())[:300])
    i1 = trozo('megadrive juegoteca importa /usuario/Juegoteca.zip', 'megadrive apunta sonic the hedgehog: despues')
    ck('Importada:' in i1 and 'juegos con datos' in i1 and '1 ROM que ya ten' in i1, 'importar: ' + i1.strip()[-200:])
    n1 = trozo('megadrive apunta sonic the hedgehog: despues', 'echo ANTES')
    ck('Sonic' in n1, 'la nota de Sonic, despues de importar: ' + n1.strip()[:200])
    e2 = trozo('megadrive juegoteca exporta datos en /usb/KINGSTON', 'comprimido /usb/KINGSTON')
    ck('Exportada en /usb/KINGSTON/Juegoteca.zip' in e2, 'exportar los datos al pendrive: ' + e2.strip()[-160:])
    c2 = trozo('comprimido /usb/KINGSTON/Juegoteca.zip', 'megadrive juegoteca importa /usuario/nada.zip')
    ck('coleccion.txt' in c2 and 'roms/' not in c2, 'solo los datos: ' + ' '.join(c2.split())[:200])
    ck('No encuentro ese archivo' in trozo('megadrive juegoteca importa /usuario/nada.zip', 'echo FIN'), 'un archivo que no esta')
    print('prueba_juegoteca_854:', 'BIEN' if not fallos else '%d FALLOS' % fallos)
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
