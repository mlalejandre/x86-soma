#!/usr/bin/env python3
"""SOMA_868_USB_FLUIDO: escribir mucho en el pendrive del que arranca SOMA no debe parar el resto del sistema.
Arranca SOMA en QEMU con un pendrive de SOMA (Mi unidad, exFAT) en un controlador xHCI, como en el portatil, y ejecuta
'planificador usb 32': un hilo normal escribe 32 MiB en Mi unidad mientras un hilo interactivo duerme 3 ms una y otra vez y mide
cuanto llega tarde. Comprueba que la escritura termina bien y que el retraso maximo del hilo interactivo es pequeno: antes del 868
cada transferencia USB se esperaba dando vueltas sin ceder el nucleo 0 (en QEMU, maximo de cientos de ms; con el 868, unas decenas).
Acepta otra imagen para comparar.   make ARCH=x86_64 && python3 tests/prueba_usb_fluido_868.py [imagen.iso] [MiB]"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
MIB = int(sys.argv[2]) if len(sys.argv) > 2 else 32
MAX_MS = 60                                # el retraso maximo admitido (QEMU sin aceleracion, en un anfitrion compartido)
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd     # noqa: E402


def main():
    if not os.path.exists(ISO):
        print('prueba_usb_fluido_868: falta', ISO); return 2
    d = tempfile.mkdtemp(prefix='soma_868_')
    raw, img = os.path.join(d, 's.txt'), os.path.join(d, 'pendrive.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
    ordenes = ['@12000', 'echo U868_A', 'planificador usb %d' % MIB, 'echo U868_B', 'uptime', 'echo U868_FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
    texto = ''
    try:
        fin = time.time() + 600
        while time.time() < fin and q.poll() is None:
            time.sleep(2)
            texto = leer()
            if 'U868_FIN' in texto:
                time.sleep(1); texto = leer(); break
    finally:
        q.kill(); q.wait()
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_usb_fluido_868.log'), 'w').write(texto)
    fallos = []
    m = re.search(r'Escribir (\d+) MiB en Mi unidad \(USB\): (\d+) ms \((\d+) KiB/s\)\s+retraso al despertar de un hilo interactivo mientras tanto: '
                  r'media (\d+)\.(\d) ms, maxima (\d+) ms \(despertares: (\d+), rodajas cedidas: (\d+)\)', texto)
    if not m:
        e = re.search(r'Escribir .*', texto)
        fallos.append('sin resultado de planificador usb: %s' % (e.group(0) if e else 'nada'))
    else:
        ms, kbs, med, maxi = int(m.group(2)), int(m.group(3)), float(m.group(4) + '.' + m.group(5)), int(m.group(6))
        print('  %d MiB en %d ms (%d KiB/s); hilo interactivo: media %.1f ms, maxima %d ms, %s despertares, %s rodajas cedidas'
              % (MIB, ms, kbs, med, maxi, m.group(7), m.group(8)))
        if maxi > MAX_MS: fallos.append('el hilo interactivo llega hasta %d ms tarde (como mucho %d)' % (maxi, MAX_MS))
    if 'U868_FIN' not in texto: fallos.append('el sistema no termina las ordenes')
    for f in fallos: print('  FALLO', f)
    print('prueba_usb_fluido_868:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
