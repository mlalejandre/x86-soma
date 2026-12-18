#!/usr/bin/env python3
"""SOMA_862_NUCLEOS: el reparto de smp_parallel en QEMU con 4 nucleos y 8 hilos (como el T480s).
Arranca SOMA con -smp 8,cores=4,threads=2 y comprueba:
  - que arrancan los 8 y que 'cpus prueba' reparte en 8;
  - con una consola en marcha (emula con un hilo de usuario en un secundario): el reparto sigue en 6, sin ese nucleo ni su
    hermano de hyperthreading (antes del 862: todo en el nucleo 0) y el sistema responde;
  - 'energia rendimiento' y vuelta a 'equilibrado' con la consola en marcha (el perfil llega tambien al nucleo ocupado al acabar);
  - al parar la consola, otra vez 8.
En QEMU no se mide velocidad (sin aceleracion y en un anfitrion de pocos nucleos): eso, en el ThinkPad con 'cpus prueba' y
make banco-escritorio.   make ARCH=x86_64 && python3 tests/prueba_nucleos_862.py [imagen.iso]"""
import os, re, subprocess, sys, tempfile, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')   # otra imagen: para comparar


def rom_md(ruta):
    t = open(os.path.join(RAIZ, 'tests', 'md_rom_prueba.h')).read()
    m = re.search(r'ROM_VDP\[\d+\] = \{(.*?)\};', t, re.S)
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', m.group(1)))
    open(ruta, 'wb').write(b.ljust(0x20000, b'\0'))


def main():
    if not os.path.exists(ISO):
        print('prueba_nucleos_862: falta', ISO, '(make ARCH=x86_64)'); return 2
    # SOMA_881_PRUEBAS_ROBUSTAS: 'cpus prueba' tres veces en cada tramo y cuenta el mayor reparto. Si el reparto esta ocupado en
    # ese instante (la consola tambien lo usa para dibujar), la prueba se hace en un solo nucleo y sale 1; con la maquina cargada
    # pasaba alguna vez ("con la consola deberian ser 6 (1)")
    ordenes = ['@9000', 'echo P862_A', 'cpus', 'cpus prueba', 'cpus prueba', 'cpus prueba',
               'megadrive qemu', '@8000', 'megadrive', 'echo P862_B', 'cpus', 'cpus prueba', 'cpus prueba', 'cpus prueba',
               'energia rendimiento', 'energia equilibrado', 'uptime',
               'megadrive para', '@2500', 'echo P862_C', 'cpus prueba', 'cpus prueba', 'cpus prueba', 'echo P862_FIN']
    with tempfile.TemporaryDirectory(prefix='soma_862_') as d:
        hdd, log, rom = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'rom.md'))
        open(hdd, 'wb').truncate(256 << 20)
        rom_md(rom)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '8,sockets=1,cores=4,threads=2',
                              '-cdrom', ISO, '-boot', 'd', '-drive', f'file={hdd},format=raw,if=virtio',
                              '-smbios', 'type=1,serial=soma-auto',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/rom,file={rom}',
                              '-serial', f'file:{log}', '-display', 'none', '-no-reboot'],
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        texto = ''
        try:
            fin = time.time() + 420
            while time.time() < fin and q.poll() is None:
                time.sleep(2)
                texto = open(log, errors='replace').read() if os.path.exists(log) else ''
                if 'P862_FIN' in texto:
                    time.sleep(2); texto = open(log, errors='replace').read(); break
        finally:
            q.kill(); q.wait()
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_nucleos_862.log'), 'w').write(texto)
    fallos = []

    def tramo(a, b):
        i = texto.find(a); j = texto.find(b, i + 1) if i >= 0 else -1
        return texto[i:j] if i >= 0 and j > i else ''

    def usados(t):
        m = re.findall(r'(\d+) nucleos?: ', t)
        return max(int(x) for x in m) if m else 0                 # SOMA_881: el mayor de los tres
    m = re.search(r'SMP: (\d+) nucleos en marcha de (\d+)', texto)
    if not m or m.group(1) != '8':
        fallos.append('no arrancan los 8: %s' % (m.group(0) if m else 'sin linea SMP'))
    a, b, c = tramo('P862_A', 'P862_B'), tramo('P862_B', 'P862_C'), tramo('P862_C', 'P862_FIN')
    print('  sin consola: reparto en', usados(a), '| con consola:', usados(b), '| despues:', usados(c))
    if usados(a) != 8: fallos.append('sin consola deberian ser 8 (%d)' % usados(a))
    if usados(b) != 6: fallos.append('con la consola deberian ser 6: sin su nucleo ni su hermano (%d)' % usados(b))
    if 'energia: perfil rendimiento' not in b or 'energia: perfil equilibrado' not in b: fallos.append('el cambio de perfil no responde con la consola')
    if usados(c) != 8: fallos.append('tras parar la consola deberian volver los 8 (%d)' % usados(c))
    for f in fallos:
        print('  FALLO', f)
    print('prueba_nucleos_862:', 'bien' if not fallos else '%d fallos' % len(fallos))
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
