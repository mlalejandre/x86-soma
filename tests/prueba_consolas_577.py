#!/usr/bin/env python3
"""SOMA_577_EMULADORES_FUERA: las cinco consolas emulan en su proceso de ring 3 (src/user/emusvc.c). SOMA arrancado en QEMU con dos
nucleos juega la ROM de prueba de cada una (Mega Drive, Master System, NES y Super Nintendo; la Game Gear es el mismo emulador que la
Master System), guarda y carga partida (el estado viaja por la region compartida), para el juego (el proceso se va) y comprueba que
la ventana muestra la imagen, que se emula en un nucleo secundario y que el sistema sigue respondiendo.
    make ARCH=x86_64 && python3 tests/prueba_consolas_577.py      (deja build/tests/consolas_577_*.png)"""
import os, re, socket, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

def rom_md(ruta):
    t = open(os.path.join(RAIZ, 'tests', 'md_rom_prueba.h')).read()
    m = re.search(r'ROM_VDP\[\d+\] = \{(.*?)\};', t, re.S)
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', m.group(1)))
    open(ruta, 'wb').write(b.ljust(0x20000, b'\0'))

def rom_gen(script):
    return lambda ruta: subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', script), ruta], check=True)

CONSOLAS = [('md', 'md', rom_md), ('sms', 'sms', rom_gen('sms_rom_378.py')), ('nes', 'nes', rom_gen('nes_rom_379.py')),
            ('snes', 'sfc', rom_gen('snes_rom_380.py'))]

def una(c):
    nombre, ext, hace = c
    png = os.path.join(RAIZ, 'build', 'tests', 'consolas_577_%s.png' % nombre)
    abre = 'megadrive qemu' + ('' if ext == 'md' else ' ' + ext)
    ordenes = ['@9000', abre, '@8000', 'megadrive', 'megadrive guarda 2', 'megadrive carga 2', '@500', 'megadrive para', '@1500', 'megadrive']
    if nombre == 'md':                   # el emulador "se rompe" (se para su proceso): aviso, el juego se para y se puede volver a jugar
        ordenes += [abre, '@4000', 'megadrive mata', '@1000', 'megadrive', abre, '@4000', 'megadrive']
    ordenes += ['uptime']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, ppm, r = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'p.ppm', 'rom.bin'))
        open(hdd, 'wb').truncate(256 << 20); hace(r)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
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
        for _ in range(int(os.environ.get('PLAZO', '200'))):
            time.sleep(1); sal = leer()
            if '[CMD] megadrive guarda 2' in sal: break
        captura(ppm)
        for _ in range(60):
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        datos = open(ppm, 'rb').read() if os.path.exists(ppm) else b''
    sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal.replace('\r', ''))
    def bloque(o, n=1):
        partes = sal.split('[CMD] ' + o + '\n')
        return partes[n].split('[CMD-FIN]')[0] if len(partes) > n else ''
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
            Image.frombytes('RGB', (w, h), px[:w * h * 3]).save(png)
        except ImportError:
            pass
    estado = bloque('megadrive')
    pruebas = [
        ('%s: la ROM se abre' % nombre, 'jugando' in bloque('megadrive qemu' + ('' if ext == 'md' else ' ' + ext))),
        ('%s: se juega en un nucleo secundario (%s)' % (nombre, estado.split('\n')[0].strip()), 'Jugando:' in estado and 'núcleo 1' in estado),
        ('%s: guarda partida' % nombre, 'guardada en la ranura 2' in bloque('megadrive guarda 2')),
        ('%s: carga partida' % nombre, 'cargada de la ranura 2' in bloque('megadrive carga 2')),
        ('%s: parar el juego' % nombre, 'Jugando:' not in bloque('megadrive', 2) and 'Juego parado' in bloque('megadrive para')),
        ('%s: la ventana muestra el juego (%d colores)' % (nombre, colores), colores >= 3),
        ('%s: sin fallos de la consola' % nombre, nombre == 'md' or ('La consola se ha detenido' not in sal and 'dejado de responder' not in sal)),
        ('%s: el sistema sigue respondiendo' % nombre, 'Uptime' in bloque('uptime')),
    ]
    if nombre == 'md':
        pruebas += [
            ('md: si el emulador se rompe, se avisa', 'La consola se ha detenido' in bloque('megadrive mata')),
            ('md: y el juego se para', 'Jugando:' not in bloque('megadrive', 3)),
            ('md: y se puede volver a jugar', 'Jugando:' in bloque('megadrive', 4)),
        ]
    return pruebas, sal

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    with ThreadPoolExecutor(max_workers=int(os.environ.get('HILOS', '4'))) as ex:
        res = list(ex.map(una, CONSOLAS))
    total = mal = 0
    for pruebas, sal in res:
        malas = [n for n, ok in pruebas if not ok]
        for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
        if malas: print(sal[-int(os.environ.get("COLA", "2500")):])
        total += len(pruebas); mal += len(malas)
    print('prueba_consolas_577: %d de %d' % (total - mal, total))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
