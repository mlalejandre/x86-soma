#!/usr/bin/env python3
"""SOMA_617_TACTIL: la pantalla tactil en QEMU.
  1. Una pantalla multitactil USB de mentira (tests/tactil_falso.py, como la del T480s) por usbredir: SOMA la reconoce, le pone el
     modo multitactil (Input Mode = 2), un toque en la campana de la barra abre el centro de avisos, y los demas gestos (arrastrar,
     mantener pulsado, dos dedos) llegan como arrastre, clic derecho y rueda.
  2. La tableta de QEMU (usb-tablet, puntero absoluto que dice ser raton): un clic con posicion absoluta (QMP) en la campana abre el
     mismo cajon.
    make ARCH=x86_64 && python3 tests/prueba_tactil_617.py"""
import json, os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from tactil_falso import Tactil
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def campana(im):
    """la campana: el septimo grupo de la derecha de la barra (apagar, ayuda, hora, red, monitor, camara, campana)"""
    W, H = im.size; px = im.load(); fondo = px[W // 2, 2]
    col = [any(sum(abs(px[x, y][k] - fondo[k]) for k in range(3)) > 60 for y in range(8, 34)) for x in range(W // 2, W)]
    g = []; x = len(col) - 1
    while x >= 0:
        if col[x]:
            e = x
            while x >= 0 and (col[x] or (x > 2 and (col[x - 1] or col[x - 2]))): x -= 1
            g.append((W // 2 + x + 1, W // 2 + e))
        x -= 1
    c = g[6] if len(g) > 6 else (0, 0)
    return (c[0] + c[1]) // 2, 20

def arranca(extra, d, ordenes, qmp=False):
    raw = d + '/s.txt'; mon = d + '/m.sock'
    arg = ['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x'] + extra + [
           '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot']
    arg += ['-qmp', f'unix:{mon},server,nowait'] if qmp else ['-monitor', f'unix:{mon},server,nowait']
    return subprocess.Popen(arg, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL), raw, mon

def main():
    from PIL import Image
    leer = lambda raw: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def espera(raw, t, n=400):
        for _ in range(n):
            if t in leer(raw): return True
            time.sleep(0.5)
        return False
    # ---------------------------------------------------------------- 1. multitactil
    d = tempfile.mkdtemp(); f = Tactil(1920, 1080); puerto = f.escucha()
    q, raw, mon = arranca(['-chardev', f'socket,id=ts,host=127.0.0.1,port={puerto}', '-device', 'usb-redir,chardev=ts,bus=x.0'], d,
                          ['@9000', 'echo LISTO', '@60000', 'tactil', 'usb hid', 'uptime'])
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    cambio = 0
    try:
        espera(raw, '[CMD] echo LISTO'); time.sleep(4)
        m(f'screendump {d}/a.ppm', 1.5); a = Image.open(f'{d}/a.ppm').convert('RGB')
        cx, cy = campana(a); print('campana en', cx, cy)
        f.toque(cx, cy); time.sleep(2)
        m(f'screendump {d}/b.ppm', 1.5); b = Image.open(f'{d}/b.ppm').convert('RGB')
        W = a.size[0]
        cambio = sum(1 for yy in range(60, 300, 2) for xx in range(max(0, cx - 220), min(W, cx + 220), 2) if a.getpixel((xx, yy)) != b.getpixel((xx, yy)))
        b.crop((W - 700, 0, W, 360)).save('/tmp/tactil_cajon.png')
        m('sendkey esc', 1.0)
        f.arrastra(600, 500, 900, 600); time.sleep(1)
        f.mantiene(700, 700, 1.0); time.sleep(1)
        m('sendkey esc', 1.0)
        f.dos_dedos(900, 400, 700); time.sleep(1)
        f.toque(1000, 500); time.sleep(0.5)                 # (y un toque mas para el contador)
        espera(raw, '[CMD] uptime', 300); time.sleep(1)
        s = leer(raw)
    finally:
        q.terminate()
    t = bloque(s, 'tactil'); print(t.strip()); print([l for l in s.splitlines() if 'USB: pantalla' in l or 'USB: puntero' in l])
    ck(s.count('USB: pantalla tactil (1FD2:8102, 2 dedos por informe, modo multitactil)') == 1, 'la reconoce como pantalla tactil')
    ck(f.modo == 2, 'le pone el modo multitactil (Input Mode = %r)' % f.modo)
    ck(cambio > 3000, 'un toque en la campana abre el centro de avisos (%d puntos cambian)' % cambio)
    mt = re.search(r'toques (\d+) \| arrastres (\d+) \| clics derechos (\d+) \| muescas de rueda (\d+)', t)
    v = [int(x) for x in mt.groups()] if mt else [0, 0, 0, 0]
    ck(v[0] >= 2 and v[1] >= 1 and v[2] >= 1 and v[3] >= 5, 'gestos: toques %d, arrastres %d, clics derechos %d, rueda %d' % tuple(v))
    ck('tactiles 1' in bloque(s, 'usb hid'), 'la orden usb hid la cuenta')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    # ---------------------------------------------------------------- 2. tableta de QEMU (QMP)
    d = tempfile.mkdtemp()
    q, raw, mon = arranca(['-device', 'usb-tablet,bus=x.0'], d, ['@9000', 'echo LISTO', '@40000', 'tactil', 'uptime'], qmp=True)
    cambio2 = 0
    try:
        espera(raw, '[CMD] echo LISTO'); time.sleep(4)
        qs = socket.socket(socket.AF_UNIX); qs.connect(mon); fq = qs.makefile('rw')
        fq.readline(); fq.write(json.dumps({'execute': 'qmp_capabilities'}) + '\n'); fq.flush(); fq.readline()
        def qmp(cmd, **a):
            fq.write(json.dumps({'execute': cmd, 'arguments': a}) + '\n'); fq.flush()
            while True:
                l = json.loads(fq.readline())
                if 'return' in l or 'error' in l: return l
        qmp('screendump', filename=f'{d}/a.ppm'); time.sleep(1.5); a = Image.open(f'{d}/a.ppm').convert('RGB')
        cx, cy = campana(a); W, H = a.size
        ev = lambda *e: qmp('input-send-event', events=list(e))
        absx = {'type': 'abs', 'data': {'axis': 'x', 'value': int(cx * 32767 / (W - 1))}}
        absy = {'type': 'abs', 'data': {'axis': 'y', 'value': int(cy * 32767 / (H - 1))}}
        ev(absx, absy); time.sleep(0.3)
        ev({'type': 'btn', 'data': {'down': True, 'button': 'left'}}); time.sleep(0.15)
        ev({'type': 'btn', 'data': {'down': False, 'button': 'left'}}); time.sleep(2)
        qmp('screendump', filename=f'{d}/b.ppm'); time.sleep(1.5); b = Image.open(f'{d}/b.ppm').convert('RGB')
        cambio2 = sum(1 for yy in range(60, 300, 2) for xx in range(max(0, cx - 220), min(W, cx + 220), 2) if a.getpixel((xx, yy)) != b.getpixel((xx, yy)))
        espera(raw, '[CMD] uptime', 200); time.sleep(1)
        s = leer(raw)
    finally:
        q.terminate()
    print([l for l in s.splitlines() if 'USB: puntero' in l])
    ck(s.count('USB: puntero absoluto (0627:0001)') == 1, 'la tableta de QEMU es un puntero absoluto')
    ck(cambio2 > 3000, 'un clic de la tableta en la campana abre el centro de avisos (%d)' % cambio2)
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo (tableta)')
    print('prueba_tactil_617:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
