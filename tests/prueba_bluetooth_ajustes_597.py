#!/usr/bin/env python3
"""SOMA_597_BLUETOOTH_AJUSTES: la pagina Bluetooth de Ajustes con clics de verdad (raton PS/2 de QEMU, 1:1): encender, buscar,
elegir y emparejar el raton, olvidarlo y apagar. Mientras tanto se mueve el raton y se comprueba que el escritorio lo dibuja
(no se congela). Capturas en /tmp/g*.ppm.
    make ARCH=x86_64 && python3 tests/prueba_bluetooth_ajustes_597.py"""
import os, re, socket, subprocess, sys, tempfile, time
sys.path.insert(0, 'tests')
from bt_falso_8265 import Falso, Perif
sfi_r, ddc_r = 'firmware/ibt-12-16.sfi', 'firmware/ibt-12-16.ddc'
f = Falso(open(sfi_r,'rb').read(), open(ddc_r,'rb').read()); f.raton = Perif(f, sc=True, se_va=False)
puerto = f.escucha()
d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', 'build/x86_64/soma.iso', '-boot', 'd',
    '-device', 'qemu-xhci,id=x', '-chardev', f'socket,id=bt,host=127.0.0.1,port={puerto},nodelay=on', '-device', 'usb-redir,chardev=bt,bus=x.0',
    '-fw_cfg', f'name=opt/soma/ibt-12-16.sfi,file={sfi_r}', '-fw_cfg', f'name=opt/soma/ibt-12-16.ddc,file={ddc_r}',
    '-fw_cfg', 'name=opt/soma/cmds,string=@9000;ajustes bluetooth;echo LISTO', '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
def m(o, e=0.3):
    s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
for _ in range(200):
    time.sleep(0.5)
    if 'LISTO' in leer(): break
time.sleep(3)
m('screendump /tmp/c0.ppm', 1.5)
from PIL import Image
def ir(x, y):
    for _ in range(12): m('mouse_move -200 -200', 0.03)
    while x or y:
        dx = max(-100, min(100, x)); dy = max(-100, min(100, y)); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
def clic(x, y): ir(x, y); m('mouse_button 1', 0.15); m('mouse_button 0', 0.3)
def cursor(n):
    im = Image.open('/tmp/%s.ppm' % n).convert('RGB'); W, H = im.size; px = im.load()
    best = None
    for yy in range(0, H, 2):
        for xx in range(0, W, 2):
            r, g, b = px[xx, yy]
            if r > 245 and g > 245 and b > 245 and (best is None or yy < best[1]): pass
    return None
resp = []
def prueba_vivo(tag, x):         # mueve el raton y mira enseguida si el escritorio lo ha dibujado (no congelado)
    ir(x, 200); t = time.time(); m('screendump /tmp/v.ppm', 0.6)
    im = Image.open('/tmp/v.ppm').convert('RGB'); px = im.load()
    vis = any(px[xx, yy][0] > 230 and px[xx, yy][1] > 230 and px[xx, yy][2] > 230 for xx in range(x - 2, x + 10) for yy in range(198, 220))
    resp.append((tag, vis))
clic(713, 598)                                  # interruptor: encender
for k, x in enumerate((900, 1100, 1300)): time.sleep(0.15); prueba_vivo('encendiendo %d' % k, x)
for _ in range(60):
    time.sleep(0.5)
    if 'BT: encendido' in leer(): break
time.sleep(1); m('screendump /tmp/g1.ppm', 1)
clic(669, 818)                                  # Buscar
for k, x in enumerate((900, 1100, 1300, 1500)): time.sleep(0.6); prueba_vivo('buscando %d' % k, x)
time.sleep(10); m('screendump /tmp/g2.ppm', 1)
print('VIVO', resp)
clic(330, 896); time.sleep(0.8); m('screendump /tmp/g3.ppm', 1)   # elegir el raton
clic(680, 896)                                                     # Emparejar
for k, x in enumerate((900, 1100)): time.sleep(0.3); prueba_vivo('emparejando %d' % k, x)
time.sleep(6); m('screendump /tmp/g4.ppm', 1)
print('VINCULADO', [p.vinculado for p in f.perifs], f.mal)
clic(689, 757); time.sleep(3); m('screendump /tmp/g5.ppm', 1)       # Olvidar (fila de Mis dispositivos)
clic(713, 598); time.sleep(3); m('screendump /tmp/g6.ppm', 1)       # apagar
q.terminate()
ok = all(v for _, v in resp) and [p.vinculado for p in f.perifs] == [True] and not f.mal
print('VIVO2', resp)
print('prueba_bluetooth_ajustes_597:', 'bien' if ok else 'FALLO')
sys.exit(0 if ok else 1)

