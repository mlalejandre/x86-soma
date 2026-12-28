#!/usr/bin/env python3
"""SOMA_1276_TECLAS_F: con un ordenador emulado delante, F1-F12, Alt y Alt+F4 son suyos. Dos ThinkPad de mentira (tests/asm/hkey_1276.asl): uno que deja poner el
bloqueo Fn desde el sistema y otro que no; en ese, el volumen y el silencio (lo que manda F1-F3) le llegan al PC como F1, F2 y F3.
    make ARCH=x86_64 && python3 tests/prueba_teclas_f_1276.py [CARPETA de capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
# iasl [-D CON_BLOQUEO] tests/asm/hkey_1276.asl
AML = { 'con': '53534454cb0000000270534f4d410000484b45593132373601000000494e544c28062320a00a00155c5f53425f0600104b095c5f53425f5b824209484b4559085f4849440c30ae026808464c5f5f005b804442475f010ae9015b810b4442475f0144425f5f0814095f53544100a40a0f140a4d484b5600a40b0001140a4d484b4100a40bffff14064d484b430114084d484b5000a4001410474d4b5308a47d464c5f5f0b0206001423534d4b53097b6801464c5f5fa00c464c5f5f700a4644425f5fa108700a4d44425f5f',
        'sin': '535344549600000002ee534f4d410000484b45593132373601000000494e544c28062320a00a00155c5f53425f06001046065c5f53425f5b824d05484b4559085f4849440c30ae026808464c5f5f005b804442475f010ae9015b810b4442475f0144425f5f0814095f53544100a40a0f140a4d484b5600a40b0001140a4d484b4100a40bffff14064d484b430114084d484b5000a400' }


def corre(cual, d, cap):
    prog = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', open(os.path.join(RAIZ, 'tests', 'pc_prog_1202.h')).read()))
    usb, raw, mon, dbg, aml, fd = (os.path.join(d, cual + x) for x in ('usb', 'serie', 'mon', 'dbg', 'aml', 'fd'))
    open(fd, 'wb').write(prog + bytes(1474560 - len(prog))); open(aml, 'wb').write(bytes.fromhex(AML[cual]))
    subprocess.check_call(['mformat', '-C', '-T', '65536', '-h', '64', '-s', '32', '-v', 'PCDISCOS', '-i', usb, '::'])
    subprocess.check_call(['mcopy', '-i', usb, fd, '::prueba.img'])
    ordenes = ['@12000', 'abrir somapc', 'abrir somapc disco a /usb/PCDISCOS/prueba.img', 'abrir somapc enciende', 'sleep 6000', 'echo TECLEA', 'sleep 9000', 'brillo', 'abrir somapc texto', 'abrir somapc estado',
               'ajustes accesibilidad', 'sleep 2500', 'brillo', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x', '-drive', 'if=none,id=u,format=raw,file=' + usb,
                          '-device', 'usb-storage,drive=u,bus=x.0', '-smbios', 'type=1,serial=soma-auto', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw,
                          '-acpitable', 'file=' + aml, '-debugcon', 'file:' + dbg, '-global', 'isa-debugcon.iobase=0xe9', '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def leer():
        return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    hecho = 0
    for _ in range(300):
        time.sleep(1); s = leer()
        if '[CMD] echo TECLEA' in s and not hecho:
            hecho = 1; c = socket.socket(socket.AF_UNIX); c.connect(mon); time.sleep(0.5)
            for t in ('f1 200', 'f3 200', 'audiomute 200', 'volumedown 200', 'alt 300', 'alt-f4 200', 'ctrl-dot 200', 'f10 200'):
                c.send(('sendkey %s\n' % t).encode()); time.sleep(0.8)
            if cap:
                p = os.path.join(d, 'f.ppm'); c.send(('screendump %s\n' % p).encode()); time.sleep(1.5)
                from PIL import Image
                os.makedirs(cap, exist_ok=True); Image.open(p).save(os.path.join(cap, 'teclas_f_%s.png' % cual))
            c.close()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1] or q.poll() is not None:
            break
    q.terminate()
    try:
        q.wait(10)
    except subprocess.TimeoutExpired:
        q.kill()
    if cap:
        open(os.path.join(cap, 'serie_%s.txt' % cual), 'w').write(leer())
    return leer(), open(dbg).read() if os.path.exists(dbg) else ''


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None; mal = 0
    with tempfile.TemporaryDirectory() as d:
        for cual in ('con', 'sin'):
            s, b = corre(cual, d, cap)
            pan = s.split('[CMD] abrir somapc texto\n')[-1].split('[CMD-FIN]')[0]
            tec = re.findall(r'TECLAS ([0-9A-F ]+)', pan); tec = tec[-1].split() if tec else []
            quiero = ['3B00', '3D00', '6B00', '4400'] if cual == 'con' else ['3B00', '3D00', '3B00', '3C00', '6B00', '4400']
            pruebas = [
                ('F1, F3, Alt+F4 y F10 le llegan al PC (%s)' % ' '.join(tec), tec == quiero),
                ('Alt+F4 no cierra SOMA PC', 'encendido' in s.split('[CMD] abrir somapc estado')[-1].split('[CMD-FIN]')[0].lower() or 'encendida' in s.split('[CMD] abrir somapc estado')[-1].split('[CMD-FIN]')[0].lower()),
                ('el bloqueo Fn se pone y se quita (%r)' % b, b.count('F') == 1 and b.rstrip().endswith('M') if cual == 'con' else 'F' not in b),
                ('la orden brillo lo dice', ('bloqueo Fn del firmware' if cual == 'con' else 'traducidas') in s),
                ('sin fallos del nucleo', 'PANIC' not in s and 'se ha detenido' not in s),
            ]
            for t, r in pruebas:
                print(' ', 'OK  ' if r else 'FALLO', cual, t); mal += not r
    print('prueba_teclas_f_1276:', 'OK' if not mal else '%d fallos' % mal)
    return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
