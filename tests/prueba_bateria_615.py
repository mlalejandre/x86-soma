#!/usr/bin/env python3
"""SOMA_615_BATERIA: la bateria en la barra y sus avisos, en QEMU con una bateria simulada ('bateria simula'). Sin bateria no hay
hueco; con ella, la pila y el %; al 18 % ambar y aviso de bateria baja; al 9 % roja y aviso urgente; cargando, el rayo; al 100 %
cargando, aviso de cargada; los avisos quedan en el centro de avisos; un clic abre su cajon con el modo de energia.
    make ARCH=x86_64 && python3 tests/prueba_bateria_615.py"""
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
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    pasos = [('50', 'A'), ('18', 'B'), ('9', 'C'), ('9 cargando', 'D'), ('100 cargando', 'E')]
    ordenes = ['@9000', 'echo INI', '@6000']
    for v, e in pasos: ordenes += ['bateria simula ' + v, 'echo PASO_' + e, '@10000']
    ordenes += ['avisos', 'echo FIN', '@20000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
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
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = max(-100, min(100, x)); dy = max(-100, min(100, y)); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    def foto(n):
        m(f'screendump {d}/{n}.ppm', 1.5); return Image.open(f'{d}/{n}.ppm').convert('RGB')
    def cuenta(im, rgb, x0=0):
        W, H = im.size; px = im.load()
        return sum(1 for y in range(0, 40) for x in range(max(x0, W // 2), W) if all(abs(px[x, y][k] - rgb[k]) < 16 for k in range(3)))
    im = {}; cajon = 0
    try:
        espera('INI'); ir(300, 400); time.sleep(2); im['INI'] = foto('ini')
        for v, e in pasos:
            espera('[CMD] echo PASO_' + e); time.sleep(3); im[e] = foto(e)
        W, H = im['E'].size
        # un clic en la bateria (la pila esta justo a la izquierda de la hora): se busca el verde del 100 %
        px = im['E'].load(); pts = [x for y in range(8, 32) for x in range(W // 2, W) if all(abs(px[x, y][k] - (0x86, 0xEF, 0xAC)[k]) < 16 for k in range(3))]
        if pts:
            bx = (min(pts) + max(pts)) // 2
            # la red tambien es verde: la pila es el grupo mas a la derecha
            der = [x for x in pts if x > max(pts) - 30]; bx = (min(der) + max(der)) // 2
            ir(bx, 20); m('mouse_button 1', 0.15); m('mouse_button 0', 1.5); f = foto('cajon')
            cajon = sum(1 for yy in range(60, 220, 2) for xx in range(max(0, bx - 150), min(W, bx + 150), 2) if f.getpixel((xx, yy)) != im['E'].getpixel((xx, yy)))
            f.crop((W - 500, 0, W, 260)).save('/tmp/bateria_cajon.png')
            m('sendkey esc', 1.0)
        espera('[CMD] uptime', 120)
        s = leer()
    finally:
        q.terminate()
    blanco, ambar, rojo, rayo = (0xE2, 0xE8, 0xF0), (0xF5, 0x9E, 0x0B), (0xEF, 0x44, 0x44), (0xFD, 0xE0, 0x47)
    ck(cuenta(im['INI'], ambar) < 5, 'sin bateria no se ensena nada')
    ck(cuenta(im['B'], ambar) > 20, 'al 18 %% la pila es ambar (%d)' % cuenta(im['B'], ambar))
    ck(cuenta(im['C'], rojo) > 20, 'al 9 %% la pila es roja (%d)' % cuenta(im['C'], rojo))
    ck(cuenta(im['D'], rayo) > 4 and cuenta(im['C'], rayo) < 2, 'cargando sale el rayo (%d)' % cuenta(im['D'], rayo))
    ck('[bateria] Batería baja (18 %)' in s, 'aviso de bateria baja')
    ck('[bateria] Batería muy baja (9 %)' in s, 'aviso urgente de bateria muy baja')
    ck('[bateria] Batería cargada' in s, 'aviso de cargada')
    av = bloque(s, 'avisos'); print(av.strip())
    ck('baja (18 %)' in av and 'muy baja (9 %)' in av, 'los avisos quedan en el centro de avisos')
    ck(s.count('[bateria] ') == 3, 'ni uno mas (%d)' % s.count('[bateria] '))
    ck(cajon > 2000, 'un clic en la bateria abre su cajon (%d)' % cajon)
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_bateria_615:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
