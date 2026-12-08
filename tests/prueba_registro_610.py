#!/usr/bin/env python3
"""SOMA_610_REGISTRO: el registro del sistema persiste entre arranques, en QEMU con un disco de verdad.
  1. Primer arranque: se escribe una marca en el registro y se reinicia (el registro se guarda al reiniciar).
  2. Segundo: `registro anterior` tiene la marca del primero; `registro errores` solo trae errores; se provoca un fallo del
     nucleo (crash) a los 70 s, cuando ya se ha hecho al menos una copia periodica.
  3. Tercero: el anterior termino con un fallo: se dice en `registro anterior` y sale el aviso; el Monitor del sistema ensena la
     seccion Registro (captura).
    make ARCH=x86_64 && python3 tests/prueba_registro_610.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def arranca(hdd, ordenes, d, nombre, fin, plazo=400, mon=None, accion=None):
    raw = os.path.join(d, nombre + '.txt')
    args = ['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
            '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes),
            '-serial', f'file:{raw}', '-display', 'none', '-no-reboot']
    if mon: args += ['-monitor', f'unix:{mon},server,nowait']
    q = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    t0 = time.time()
    while time.time() - t0 < plazo and q.poll() is None:
        time.sleep(1)
        if fin(leer()): break
        if accion: accion(leer())
    time.sleep(1)
    if q.poll() is None: q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

_hecha = []
def captura(s, mon, d):
    if _hecha or 'CAPTURA' not in s.split('[CMD] echo CAPTURA')[-1] or '[CMD] echo CAPTURA' not in s: return
    _hecha.append(1)
    def m(o, e=0.6):
        k = socket.socket(socket.AF_UNIX); k.connect(mon); time.sleep(0.1); k.send((o + '\n').encode()); time.sleep(e); k.close()
    m('sendkey 9', 2.0)
    m(f'screendump {d}/mon.ppm', 1.5)

def main():
    d = tempfile.mkdtemp(); hdd = d + '/hdd.img'; open(hdd, 'wb').truncate(256 << 20)
    s1 = arranca(hdd, ['big format yes', '@4000', 'echo MARCA_PRIMERO_610', 'registro 5', 'reboot'], d, 'a1',
                 lambda s: '[REBOOT]' in s and 'Sincronizando' in s.split('[REBOOT]')[-1])
    ck('MARCA_PRIMERO_610' in bloque(s1, 'registro 5'), 'el registro de este arranque tiene lo ultimo')
    s2 = arranca(hdd, ['@4000', 'registro anterior MARCA_PRIMERO', 'registro errores 10', 'echo MARCA_SEGUNDO_610', '@70000', 'crash'], d, 'a2',
                 lambda s: 'KERNEL PANIC' in s or 'PANIC' in s.split('[CMD] crash')[-1] if '[CMD] crash' in s else False, plazo=300)
    ra = bloque(s2, 'registro anterior MARCA_PRIMERO'); re_ = bloque(s2, 'registro errores 10')
    print(ra.strip()[:300])
    ck('MARCA_PRIMERO_610' in ra and 'no se cerro bien' not in ra, 'el segundo arranque lee el registro del primero (que se cerro bien)')
    lineas = [l for l in re_.split('\n')[1:] if l.strip() and l.strip() != '(nada)']
    ck(all(l.startswith('E ') for l in lineas), 'solo errores con el filtro (%d lineas)' % len(lineas))
    ck('[CMD] crash' in s2, 'se provoco el fallo')
    mon = d + '/m.sock'
    s3 = arranca(hdd, ['@4000', 'registro anterior MARCA_SEGUNDO', '@25000', 'monitor', '@3000', 'echo CAPTURA', '@4000', 'uptime'], d, 'a3',
                 lambda s: '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1], mon=mon,
                 accion=lambda s: captura(s, mon, d))
    ra3 = bloque(s3, 'registro anterior MARCA_SEGUNDO')
    print(ra3.strip()[:300])
    ck('no se cerro bien' in ra3 and 'MARCA_SEGUNDO_610' in ra3, 'el anterior termino con un fallo y se dice')
    ck('no se cerr' in s3 or 'no se cerr' in ra3, 'y sale el aviso')
    ck('[CMD] uptime' in s3, 'el sistema sigue vivo')
    if os.path.exists(d + '/mon.ppm'):
        from PIL import Image
        im = Image.open(d + '/mon.ppm').convert('RGB'); im.save('/tmp/registro_610.png')
        W, H = im.size; px = im.load()
        ambar = sum(1 for y in range(0, H, 2) for x in range(0, W, 2) if (abs(px[x, y][0] - 0xFB) < 10 and abs(px[x, y][1] - 0xBF) < 12 and abs(px[x, y][2] - 0x24) < 14) or (abs(px[x, y][0] - 0xFB) < 10 and abs(px[x, y][1] - 0x71) < 12 and abs(px[x, y][2] - 0x85) < 14))
        ck(ambar > 20, 'el Monitor ensena el Registro con avisos y errores marcados (%d)' % ambar)
    print('prueba_registro_610:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
