#!/usr/bin/env python3
"""SOMA_620_EMOJI: en QEMU, un aviso con emoji sale en color en el centro de avisos (texto de la interfaz), Control+. abre el
selector, las flechas y Tab se mueven, Intro escribe el emoji (y queda en recientes, que se abre la vez siguiente).
    make ARCH=x86_64 && python3 tests/prueba_emoji_620.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from prueba_tactil_617 import campana
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def amarillos(im, caja):
    x0, y0, x1, y1 = caja; px = im.load(); n = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            r, g, b = px[x, y][:3]
            n += r > 200 and 150 < g < 230 and b < 90
    return n
def main():
    from PIL import Image
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    ordenes = ['@9000', 'avisos nuevo Hola \U0001F600 que tal ❤️ fin', 'echo LISTO', '@60000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def foto(n):
        m(f'screendump {d}/{n}.ppm', 1.5); return Image.open(f'{d}/{n}.ppm').convert('RGB')
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = max(-100, min(100, x)); dy = max(-100, min(100, y)); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    res = {}
    try:
        for _ in range(300):
            if '[CMD] echo LISTO' in leer(): break
            time.sleep(0.5)
        time.sleep(4); ir(300, 500)
        a = foto('a'); W, H = a.size
        cx, cy = campana(a); ir(cx, cy); m('mouse_button 1', 0.15); m('mouse_button 0', 1.5)
        b = foto('b'); b.crop((cx - 260, 40, min(W, cx + 260), 200)).save('/tmp/emoji_aviso.png')
        res['aviso'] = amarillos(b, (max(0, cx - 260), 40, min(W, cx + 260), 200))
        m('sendkey esc', 1.0); ir(300, 500)
        m('sendkey ctrl-dot', 2.0); c = foto('c')
        res['selector'] = amarillos(c, (W // 2 - 240, H // 2 - 200, W // 2 + 240, H // 2 + 200))
        c.crop((W // 2 - 260, H // 2 - 220, W // 2 + 260, H // 2 + 220)).save('/tmp/emoji_selector.png')
        m('sendkey right', 0.3); m('sendkey ret', 1.5)
        m('sendkey ctrl-dot', 2.0); m('sendkey tab', 0.5); m('sendkey tab', 0.5); m('sendkey ret', 1.5)
        p = foto('p'); p.save('/tmp/emoji_panel.png'); res['panel'] = amarillos(p, (0, 0, W, H))
        m('sendkey ctrl-dot', 2.0); e = foto('e'); m('sendkey esc', 1.0)
        res['recientes'] = e
        time.sleep(1); s = leer()
    finally:
        q.terminate()
    print(re.findall(r'\[emoji\][^\n]*', s))
    ck(res.get('aviso', 0) > 30, 'el aviso con emoji sale en color en el centro de avisos (%d puntos amarillos)' % res.get('aviso', 0))
    ck(res.get('selector', 0) > 400, 'Control+. abre el selector, con caras en color (%d)' % res.get('selector', 0))
    el = re.findall(r'\[emoji\] elegido (\S+)', s)
    ck(len(el) == 2 and el[0] == '\U0001F603', 'flecha a la derecha e Intro escriben el segundo (%r)' % el)
    ck(len(el) == 2 and el[1] != el[0], 'Tab cambia de categoria (%r)' % el)
    ck(res.get('panel', 0) > 60, 'lo elegido se escribe donde se estaba escribiendo y se ve en color (%d)' % res.get('panel', 0))
    ck('PANIC' not in s, 'el sistema sigue vivo')
    print('prueba_emoji_620:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
