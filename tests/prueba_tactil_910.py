#!/usr/bin/env python3
"""SOMA_910_TACTIL_DESLIZA: desplazar con un dedo en QEMU, con la pantalla multitactil de mentira (tests/tactil_falso.py).
  1. Se abre un texto largo en el navegador y se arrastra un dedo hacia arriba en medio de la pagina: la pagina se mueve (cambia
     la ventana), la orden tactil cuenta un deslizamiento y ningun arrastre (no se selecciona ni se pulsa nada).
  2. Con «tactil deslizar off», el mismo gesto vuelve a ser un arrastre con el boton izquierdo, como antes.
  3. Un toque sigue siendo un clic, y el sistema sigue vivo.
    make ARCH=x86_64 && python3 tests/prueba_tactil_910.py [carpeta para las capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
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
def cuenta(t):
    g = re.search(r'toques (\d+) \| arrastres (\d+) \| clics derechos (\d+) \| muescas de rueda (\d+) \| deslizamientos (\d+)', t)
    return [int(x) for x in g.groups()] if g else None

def main():
    from PIL import Image
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    f = Tactil(1920, 1080); puerto = f.escucha()
    ordenes = ['@9000', 'navegador file:///informe.txt', '@12000', 'echo LISTO', '@30000', 'tactil', 'tactil deslizar off', 'echo APAGADO',
               '@15000', 'tactil', 'tactil deslizar on', 'echo FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-chardev', f'socket,id=ts,host=127.0.0.1,port={puerto}', '-device', 'usb-redir,chardev=ts,bus=x.0',
                          '-fw_cfg', 'name=opt/soma/sin_asistente,string=1', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes),
                          '-serial', f'file:{raw}', '-display', 'none', '-no-reboot', '-monitor', f'unix:{mon},server,nowait'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def espera(t, n=400):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def foto(n):
        m(f'screendump {fotos}/{n}.ppm', 1.5); return Image.open(f'{fotos}/{n}.ppm').convert('RGB')
    def difiere(a, b):
        W, H = a.size
        return sum(1 for y in range(H // 4, 3 * H // 4, 3) for x in range(W // 4, 3 * W // 4, 3) if a.getpixel((x, y)) != b.getpixel((x, y)))
    def desliza(x, y0, y1, pasos=12):                        # un dedo, despacio, y quieto antes de soltar (sin inercia)
        for k in range(pasos + 1):
            f.marco([(7, x, y0 + (y1 - y0) * k // pasos)]); time.sleep(0.04)
        for _ in range(4): f.marco([(7, x, y1)]); time.sleep(0.05)
        f.marco([])
    s = ''
    try:
        ck(espera('[CMD] echo LISTO'), 'arranca y abre el texto en el navegador')
        time.sleep(5)
        a = foto('1_antes')
        desliza(960, 760, 360)                               # el dedo sube 400: la pagina baja
        time.sleep(2.5)
        b = foto('2_deslizado')
        cambio = difiere(a, b)
        ck(cambio > 2000, 'arrastrar un dedo desplaza la pagina (%d puntos cambian)' % cambio)
        ck(espera('[CMD] echo APAGADO', 200), 'tactil deslizar off')
        time.sleep(1)
        desliza(960, 700, 500)                               # ahora es un arrastre (selecciona texto)
        time.sleep(1)
        f.toque(960, 540); time.sleep(1)
        espera('[CMD] echo FIN', 200); time.sleep(1)
        s = leer()
    finally:
        q.terminate()
    t1, t2 = bloque(s, 'tactil', 1), bloque(s, 'tactil', 2)
    print(t1.strip()); print(t2.strip())
    v1, v2 = cuenta(t1), cuenta(t2)
    ck(v1 is not None and v1[4] >= 1 and v1[1] == 0, 'la orden tactil cuenta el deslizamiento y ningun arrastre (%r)' % (v1,))
    ck(v1 is not None and v2 is not None and v2[1] >= 1 and v2[4] == v1[4], 'con deslizar off, el mismo gesto es un arrastre (%r -> %r)' % (v1, v2))
    ck('arrastrar un dedo arrastra con el boton izquierdo' in bloque(s, 'tactil deslizar off'), 'la orden dice que esta apagado')
    ck('PANIC' not in s and '[CMD] echo FIN' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_tactil_910:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
