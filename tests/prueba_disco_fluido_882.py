#!/usr/bin/env python3
"""SOMA_882_DISCO_FLUIDO: escribir un archivo grande en el disco del sistema no debe parar el resto del sistema.
Arranca SOMA en QEMU con un disco virtio en blanco (SOMAFS y BIGFS, como el disco del sistema) y ejecuta tres veces
'planificador disco 16': un hilo normal escribe un archivo de 16 MiB con vfs_write mientras un hilo interactivo duerme 3 ms una y
otra vez y mide cuanto llega tarde. Antes del 882, la escritura entera se hacia sin ceder el nucleo 0 (el driver esperaba a cada
peticion dando vueltas y el VFS copiaba los 16 MiB de una vez): maximo de ~240 ms en QEMU. Con el 882, unas decenas como mucho.
Acepta otra imagen para comparar.   make ARCH=x86_64 && python3 tests/prueba_disco_fluido_882.py [imagen.iso]"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
MAX_MS = 60                                # el retraso maximo admitido (QEMU sin aceleracion, en un anfitrion compartido)


def main():
    if not os.path.exists(ISO):
        print('prueba_disco_fluido_882: falta', ISO); return 2
    ordenes = ['@9000', 'echo D882_A'] + ['planificador disco 16'] * 3 + ['uptime', 'echo D882_FIN']
    with tempfile.TemporaryDirectory(prefix='soma_882_') as d:
        raw, hdd = os.path.join(d, 's.txt'), os.path.join(d, 'hdd.img')
        open(hdd, 'wb').truncate(256 << 20)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-smbios', 'type=1,serial=soma-auto',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                              '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
        texto = ''
        try:
            fin = time.time() + 420
            while time.time() < fin and q.poll() is None:
                time.sleep(2)
                texto = leer()
                if 'D882_FIN' in texto:
                    time.sleep(1); texto = leer(); break
        finally:
            q.kill(); q.wait()
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_disco_fluido_882.log'), 'w').write(texto)
    fallos = []
    tramo = texto[texto.find('D882_A'):] if 'D882_A' in texto else ''
    res = re.findall(r'Escribir 16 MiB en el disco del sistema: (\d+) ms \((\d+) KiB/s\)\s+retraso al despertar de un hilo interactivo '
                     r'mientras tanto: media (\d+)\.(\d) ms, maxima (\d+) ms \(despertares: (\d+), rodajas cedidas: (\d+)\)', tramo)
    vistos = []
    for r in res:                                           # la consola repite cada salida: una vez cada medida
        if r not in vistos: vistos.append(r)
    if len(vistos) < 3 and len(res) < 3:
        e = re.search(r'Escribir .*', tramo)
        fallos.append('sin las tres medidas de planificador disco: %s' % (e.group(0) if e else 'nada'))
    maxima = 0
    for r in vistos:
        print('  16 MiB en %s ms (%s KiB/s); hilo interactivo: media %s.%s ms, maxima %s ms, %s despertares, %s rodajas cedidas' % r)
        maxima = max(maxima, int(r[4]))
    if vistos and maxima > MAX_MS: fallos.append('el hilo interactivo llega hasta %d ms tarde (como mucho %d)' % (maxima, MAX_MS))
    if 'error' in ''.join(re.findall(r'Escribir 16 MiB en el disco del sistema: [^\n]*', tramo)): fallos.append('la escritura falla')
    if 'D882_FIN' not in texto: fallos.append('el sistema no termina las ordenes')
    for f in fallos: print('  FALLO', f)
    print('prueba_disco_fluido_882:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
