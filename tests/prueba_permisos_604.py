#!/usr/bin/env python3
"""SOMA_604_PERMISOS: en QEMU con un pendrive de SOMA de verdad. Con el permiso quitado, un programa de Python no puede escribir en
Mi unidad y una captura de pantalla se niega; con el permiso dado, las dos cosas funcionan. Se mira el pendrive desde fuera.
    make ARCH=x86_64 && python3 tests/prueba_permisos_604.py"""
import os, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools')); sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import soma_disco as sd
from prueba_compresor_588 import arranca, bloque
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def py(n): return 'python -c "__import__(\'soma\').escribir(\'/usuario/p%d.txt\',, \'programa %d\')"' % (n, n)   # ",," = una coma para -fw_cfg
def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    ordenes = ['@3000', 'permisos usuario programas no', py(1), 'permisos usuario programas si', py(2),
               'permisos pantalla apps no', 'captura foto', 'permisos pantalla apps si', 'captura foto', 'permisos', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        s = arranca(img, ordenes, d)
        with open(img, 'rb') as f:
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            def lee(r):
                try: return u.leer(r)
                except sd.ErrorDisco: return None
            p1, p2 = lee('/p1.txt'), lee('/p2.txt')
    ck(p1 is None and '[permisos] denegado: Mi unidad (/usuario) para Tus programas' in s, 'sin permiso, el programa no escribe en Mi unidad')
    ck(p2 == b'programa 2', 'con permiso, si (%r)' % p2)
    s2 = s.replace(',,', ',')
    c1, c2 = s.split('[CMD] captura foto\n')[1:3] if s.count('[CMD] captura foto\n') >= 2 else ('', '')
    ck('denegado: Capturas' in c1 and 'denegado' not in c2.split('[CMD-FIN]')[0], 'la captura se niega sin permiso y funciona con el')
    ck('pantalla: apps=si agente=si' in bloque(s, 'permisos') and 'usuario: apps=si agente=si programas=si' in bloque(s, 'permisos'), 'la orden permisos lo cuenta')
    print('prueba_permisos_604:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    if fallos: print(s[s.find('[CMD] permisos usuario'):][:3000])
    return 1 if fallos else 0
if __name__ == '__main__':
    if main(): sys.exit(1)

# --- la barra: con la pantalla grabandose sale el indicador rojo (escritorio de verdad, captura de QEMU)
def barra():
    import socket, subprocess, time
    from PIL import Image
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    hdd = d + '/hdd.img'; open(hdd, 'wb').truncate(256 << 20)
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-drive', f'file={hdd},format=raw,if=virtio',
                          '-fw_cfg', 'name=opt/soma/cmds,string=big format yes;@9000;echo ANTES;@3000;captura iniciar video;echo REC', '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def rojos(f):
        im = Image.open(f).convert('RGB'); W, H = im.size; px = im.load()
        return sum(1 for y in range(0, 48) for x in range(W // 2, W) if abs(px[x, y][0] - 0xEF) < 12 and abs(px[x, y][1] - 0x44) < 12 and abs(px[x, y][2] - 0x44) < 12)
    try:
        for _ in range(240):
            if 'ANTES' in leer(): break
            time.sleep(0.5)
        time.sleep(1); m('screendump /tmp/pv0.ppm', 1.5)
        for _ in range(60):
            if 'REC' in leer(): break
            time.sleep(0.5)
        time.sleep(3); m('screendump /tmp/pv1.ppm', 1.5)
        a, b = rojos('/tmp/pv0.ppm'), rojos('/tmp/pv1.ppm')
    finally:
        q.terminate()
    ck(a < 5 and b > 20, 'grabando la pantalla, la barra lo dice (puntos rojos: %d antes, %d grabando)' % (a, b))

if __name__ == '__main__' and not fallos:
    barra()
    print('prueba_permisos_604 (barra):', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    sys.exit(1 if fallos else 0)
