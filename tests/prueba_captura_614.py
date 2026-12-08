#!/usr/bin/env python3
"""SOMA_614_CAPTURA_BARRA: la camara de la barra, en QEMU con el escritorio de verdad y un disco para las capturas. Un clic abre
su cajon; «Foto de la pantalla» guarda un PNG del escritorio (sin el cajon); «Grabar video sin sonido» graba, la camara se vuelve
un punto rojo, y otro clic con «Parar y guardar» deja el AVI.
    make ARCH=x86_64 && python3 tests/prueba_captura_614.py"""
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

def main():
    from PIL import Image
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'; hdd = d + '/hdd.img'
    open(hdd, 'wb').truncate(512 * 1024 * 1024)
    ordenes = ['@9000', 'big format yes', 'echo LISTO', '@120000', 'big ls /capturas', 'captura estado', 'echo FIN', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-drive', f'file={hdd},if=virtio,format=raw',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=300):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    pos = [0, 0]
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        pos[0] = pos[1] = 0
        while x or y:
            dx = max(-100, min(100, x)); dy = max(-100, min(100, y)); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    def clic(x, y, e=1.2):
        ir(x, y); m('mouse_button 1', 0.15); m('mouse_button 0', e)
    def foto(n):
        m(f'screendump {d}/{n}.ppm', 1.5); return Image.open(f'{d}/{n}.ppm').convert('RGB')
    def ranuras(im):
        """los grupos de columnas con algo dibujado en la mitad derecha de la barra, de derecha a izquierda"""
        W, H = im.size; px = im.load(); fondo = px[W // 2, 2]
        col = [any(sum(abs(px[x, y][k] - fondo[k]) for k in range(3)) > 60 for y in range(8, 34)) for x in range(W // 2, W)]
        g = []; x = len(col) - 1
        while x >= 0:
            if col[x]:
                e = x
                while x >= 0 and (col[x] or (x > 2 and (col[x - 1] or col[x - 2]))): x -= 1
                g.append((W // 2 + x + 1, W // 2 + e))
            x -= 1
        return g
    res = {}
    try:
        espera('LISTO'); time.sleep(3); ir(300, 400); time.sleep(0.5)
        a = foto('a'); W, H = a.size
        g = ranuras(a); print('ranuras:', g[:9])
        # de derecha a izquierda: apagar, ayuda, hora, red, monitor, CAMARA, campana
        cam = g[5]; cx = (cam[0] + cam[1]) // 2; cy = 20
        clic(cx, cy); b = foto('b')
        cambio = sum(1 for yy in range(60, 360, 2) for xx in range(max(0, cx - 160), min(W, cx + 160), 2) if b.getpixel((xx, yy)) != a.getpixel((xx, yy)))
        res['cajon'] = cambio
        mx = max(12 + 150, min(W - 12 - 150, cx))   # el cajon, centrado en la camara
        clic(mx - 60, 40 + 44 + 18, 3.0)            # «Foto de la pantalla»
        ir(300, 400); time.sleep(0.5)
        clic(cx, cy); clic(mx - 60, 40 + 44 + 3 * 40 + 18, 2.5)   # «Grabar video sin sonido»
        ir(300, 400); time.sleep(3); c = foto('c')
        px = c.load(); res['rojo'] = sum(1 for y in range(0, 40) for x in range(cam[0] - 4, cam[1] + 4) if all(abs(px[x, y][k] - (0xEF, 0x44, 0x44)[k]) < 14 for k in range(3)))
        clic(cx, cy); clic(mx - 60, 40 + 44 + 18, 4.0)   # «Parar y guardar»
        ir(300, 400); time.sleep(2); e = foto('e')
        px = e.load(); res['rojo2'] = sum(1 for y in range(0, 40) for x in range(cam[0] - 4, cam[1] + 4) if all(abs(px[x, y][k] - (0xEF, 0x44, 0x44)[k]) < 14 for k in range(3)))
        espera('[CMD] uptime', 300); time.sleep(1)
        s = leer()
    finally:
        q.terminate()
    est = bloque(s, 'captura estado'); ls = bloque(s, 'big ls /capturas'); print(ls.strip())
    ck(res.get('cajon', 0) > 3000, 'un clic en la camara abre su cajon (%d puntos cambian)' % res.get('cajon', 0))
    ck(res.get('rojo', 0) > 40, 'grabando, la camara es un punto rojo (%d)' % res.get('rojo', 0))
    ck(res.get('rojo2', 99) < 10, 'al parar, vuelve la camara (%d)' % res.get('rojo2', 99))
    ck('captura_001.png' in ls, 'la foto se guarda')
    ck(('pantalla_001.avi' in ls or 'pantalla_001.mp4' in ls) and 'captura: lista' in est, 'el video se guarda')   # SOMA_616_GRABACION_HD: ahora MP4
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_captura_614:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
