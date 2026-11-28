#!/usr/bin/env python3
"""SOMA_372_MEGADRIVE: SOMA arrancado en QEMU juega la ROM de prueba del VDP (tests/md_rom_prueba.h, la misma cuya imagen es igual
a la de Genesis Plus GX): `megadrive qemu` la toma de fw_cfg, se abre la ventana, el hilo de la consola la mueve y se captura la
pantalla. Comprueba que la orden funciona, que la ventana muestra el juego (muchos colores distintos donde va la imagen), que
`megadrive` informa de lo que se esta jugando, que guardar partida funciona dentro de SOMA y que el sistema sigue respondiendo.
    make ARCH=x86_64 && python3 tests/prueba_megadrive_372.py      (deja build/tests/megadrive_372.png)"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

def rom():
    t = open(os.path.join(RAIZ, 'tests', 'md_rom_prueba.h')).read()
    m = re.search(r'ROM_VDP\[\d+\] = \{(.*?)\};', t, re.S)
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', m.group(1)))
    return b.ljust(0x20000, b'\0')

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    png = os.path.join(RAIZ, 'build', 'tests', 'megadrive_372.png')
    ordenes = ['@9000', 'megadrive qemu', '@12000', 'megadrive', 'megadrive guarda 3', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, ppm, r = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'p.ppm', 'rom.md'))
        open(hdd, 'wb').truncate(256 << 20); open(r, 'wb').write(rom())
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/rom,file={r}',
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
        def captura(ruta):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3)
                s.send(('screendump ' + ruta + '\n').encode()); time.sleep(2); s.close()
            except OSError: pass
        sal = ''
        for _ in range(int(os.environ.get('PLAZO', '150'))):
            time.sleep(1); sal = leer()
            if '[CMD] megadrive guarda 3' in sal and '[CMD-FIN]' in sal.split('[CMD] megadrive guarda 3')[-1]: break
        time.sleep(1); captura(ppm)
        for _ in range(30):
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        datos = open(ppm, 'rb').read() if os.path.exists(ppm) else b''
    sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal.replace('\r', ''))
    bloque = lambda o: sal.split('[CMD] ' + o + '\n')[-1].split('[CMD-FIN]')[0] if '[CMD] ' + o + '\n' in sal else ''
    colores = 0
    if datos.startswith(b'P6'):
        cab = datos.split(b'\n', 3); w, h = map(int, cab[1].split()); px = cab[3]
        vistos = set()
        for y in range(h // 4, h * 3 // 4, 3):
            for x in range(w // 4, w * 3 // 4, 3):
                i = (y * w + x) * 3; vistos.add(px[i:i + 3])
        colores = len(vistos)
        try:
            from PIL import Image
            Image.frombytes('RGB', (w, h), px[:w * h * 3]).save(png); print('captura:', png)
        except ImportError:
            open(png[:-4] + '.ppm', 'wb').write(datos)
    pruebas = [
        ('megadrive qemu abre la ROM', 'jugando' in bloque('megadrive qemu')),
        ('megadrive dice lo que se juega', 'Jugando: PRUEBA SOMA' in bloque('megadrive')),
        ('guardar partida dentro de SOMA', 'guardada en la ranura 3' in bloque('megadrive guarda 3')),
        ('la ventana muestra el juego (%d colores en el centro)' % colores, colores >= 40),
        ('el sistema sigue respondiendo', 'Uptime' in bloque('uptime')),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal: print(sal[-3000:])
    print('prueba_megadrive_372: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
