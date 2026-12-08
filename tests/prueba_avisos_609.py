#!/usr/bin/env python3
"""SOMA_609_AVISOS: el centro de avisos, en QEMU con el escritorio de verdad. Los avisos largos quedan en el historial (los breves
no); la campana de la barra lleva un circulo rojo con los que hay sin leer; con «no molestar» se guardan sin ensenarse y la campana
sale tachada; el mismo aviso seguido se cuenta en vez de repetirse; el agente puede leerlos y poner uno, pero no silenciarlos.
    make ARCH=x86_64 && python3 tests/prueba_avisos_609.py"""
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
    ordenes = ['@9000', 'avisos nuevo Primer aviso', 'avisos nuevo Segundo aviso', 'avisos nuevo Segundo aviso', 'echo DOS', '@14000',
               'avisos', 'avisos nomolestar si', 'avisos nuevo Callado', 'echo TRES', '@2500', 'avisos', 'avisos nomolestar no',
               'avisos borra', 'avisos', 'echo FIN', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def cuenta(f, rgb):
        im = Image.open(f).convert('RGB'); W, H = im.size; px = im.load()
        return sum(1 for y in range(0, 48) for x in range(W // 2, W) if all(abs(px[x, y][k] - rgb[k]) < 14 for k in range(3)))
    def espera(t):
        for _ in range(300):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    try:
        espera('DOS'); time.sleep(1.5); m(f'screendump {d}/a.ppm', 1.5)
        im = Image.open(f'{d}/a.ppm').convert('RGB'); W, H = im.size; px = im.load()
        pts = [(x, y) for y in range(0, 48) for x in range(W // 2, W) if all(abs(px[x, y][k] - (0xEF, 0x44, 0x44)[k]) < 14 for k in range(3))]
        abierto = 0
        if pts:
            bx = sum(p[0] for p in pts) // len(pts) - 9; by = sum(p[1] for p in pts) // len(pts) + 9
            for _ in range(12): m('mouse_move -200 -200', 0.03)
            x, y = bx, by
            while x or y:
                dx = max(-100, min(100, x)); dy = max(-100, min(100, y)); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
            m('mouse_button 1', 0.15); m('mouse_button 0', 1.2); m(f'screendump {d}/d.ppm', 1.5)
            im2 = Image.open(f'{d}/d.ppm').convert('RGB'); p2 = im2.load()
            abierto = sum(1 for yy in range(60, 400, 2) for xx in range(W // 2, W, 2) if p2[xx, yy] != px[xx, yy])
            im2.crop((W // 2, 0, W, 420)).save('/tmp/avisos_cajon.png')
            m('sendkey esc', 1.0); m('mouse_move -100 300', 0.3)   # el cursor fuera de la barra
        espera('TRES'); time.sleep(2); m(f'screendump {d}/b.ppm', 1.5)
        espera('[CMD] uptime'); time.sleep(2); m(f'screendump {d}/c.ppm', 1.5)
        s = leer()
    finally:
        q.terminate()
    rojo, tachado = (0xEF, 0x44, 0x44), (0xFB, 0x71, 0x85)
    a_r, b_r, c_r = cuenta(f'{d}/a.ppm', rojo), cuenta(f'{d}/b.ppm', rojo), cuenta(f'{d}/c.ppm', rojo)
    b_t, a_t = cuenta(f'{d}/b.ppm', tachado), cuenta(f'{d}/a.ppm', tachado)
    l1, l2, l3 = bloque(s, 'avisos', 1), bloque(s, 'avisos', 2), bloque(s, 'avisos', 3)
    print(l1.strip()); print(l2.strip())
    ck('Primer aviso' in l1 and 'Segundo aviso  (x2)' in l1 and 'Segundo aviso\n' not in l1, 'los dos avisos, el repetido contado (x2)')
    ck(a_r > 30, 'la campana lleva el circulo rojo de los sin leer (%d puntos)' % a_r)
    ck('Callado' in l2 and 'no molestar activado' in l2, 'con no molestar, el aviso se guarda igual')
    ck(b_t > a_t + 10 and b_r < 10, 'con no molestar, la campana sale tachada y sin circulo (%d/%d/%d)' % (a_t, b_t, b_r))   # el boton de apagar es del mismo rosa
    ck('avisos: 0' in l3 and c_r < 10, 'borrar los quita y el circulo se va (%d)' % c_r)
    ck(abierto > 3000, 'un clic en la campana abre el cajon de avisos (%d puntos cambian)' % abierto)
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_avisos_609:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
