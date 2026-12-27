#!/usr/bin/env python3
"""SOMA_1206_PC_VGA: el raton y los modos graficos de SOMA PC en QEMU: DIBUJA.COM (tests/asm/pc_dibuja_1206.asm, 640x480 de 16 colores) dentro
de la ventana; se arrastra el raton y la raya sale justo por donde ha pasado; sobre la pantalla hay un puntero, no dos; con el boton
derecho se sale. Hacen falta nasm, mtools, Pillow y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_vga_1206.py [CARPETA de capturas]"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
from PIL import Image
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0


def ck(ok, d):
    global fallos
    fallos += not ok
    print(('  bien  ' if ok else '  MAL   ') + d)


def main(completa=False):      # completa: SOMA_1210_PC_COMPLETA, lo mismo a pantalla completa (tests/prueba_somapc_completa_1210.py)
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_vga_1206: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img, di, com = (os.path.join(d, n) for n in ('pen.img', 'dos.img', 'DIBUJA.COM'))
    shutil.copy(dos, di); subprocess.check_call(['nasm', '-f', 'bin', '-o', com, os.path.join(RAIZ, 'tests/asm/pc_dibuja_1206.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, com, '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    raw, mon = os.path.join(d, 's.txt'), os.path.join(d, 'm')
    ordenes = ['@15000', 'abrir somapc', 'abrir somapc velocidad 6', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 14000', 'abrir somapc teclea dibuja~', 'sleep 3000'] + (['abrir somapc completa', 'sleep 6000'] if completa else []) + ['echo RATON', 'sleep 40000', 'abrir somapc texto', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x', '-drive', 'if=none,id=u,format=raw,file=' + img,
                          '-device', 'usb-storage,bus=x.0,drive=u', '-smbios', 'type=1,serial=soma-auto', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw, '-display', 'none',
                          '-monitor', 'unix:%s,server,nowait' % mon, '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def leer():
        return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''

    def espera(t, s):
        for _ in range(s):
            time.sleep(1)
            if t in leer():
                return True
        return False
    ck(espera('[CMD] echo RATON', int(os.environ.get('ESPERA', '300'))), 'llega a DIBUJA')
    k = socket.socket(socket.AF_UNIX); k.connect(mon)

    def m(o, e=0.05):
        k.send((o + '\n').encode()); time.sleep(e)

    def foto(n):
        p = os.path.join(d, n + '.ppm'); m('screendump ' + p, 1.5); im = Image.open(p).convert('RGB')
        if cap:
            os.makedirs(cap, exist_ok=True); im.save(os.path.join(cap, n + '.png'))
        return im
    a = foto('g1_dibuja')
    if completa:
        W, H = a.size; orilla = (W - H * 4 // 3) // 2 - 4
        ck(max(max(a.getpixel((x, y))) for x in range(0, orilla, 7) for y in range(0, H, 7)) == 0, 'a pantalla completa, a los lados, negro: ni barra ni ventana')
    # la pantalla del PC: el rectangulo negro grande de la ventana (donde aun no hay nada pintado)
    W, H = a.size
    for _ in range(14):
        m('mouse_move -200 -200')
    def ir(dx, dy):
        while dx or dy:
            sx = max(-60, min(60, dx)); sy = max(-60, min(60, dy)); m('mouse_move %d %d' % (sx, sy)); dx -= sx; dy -= sy
    ir(W // 2 - 80, H // 2 - 60); time.sleep(0.5); m('mouse_button 1', 0.3)
    for _ in range(20):
        m('mouse_move 6 4', 0.08)
    m('mouse_button 0', 0.5); b = foto('g2_raya')
    v = [(x, y) for y in range(H) for x in range(W) if b.getpixel((x, y))[1] > 200 and b.getpixel((x, y))[0] < 130 and b.getpixel((x, y))[2] < 130 and a.getpixel((x, y))[1] < 60]
    ck(len(v) > 60, 'la raya verde (%d puntos)' % len(v))
    if v:
        x0, y0, x1, y1 = min(p[0] for p in v), min(p[1] for p in v), max(p[0] for p in v), max(p[1] for p in v); print('  raya de %d,%d a %d,%d' % (x0, y0, x1, y1)); ck(80 < x1 - x0 < 400 and 50 < y1 - y0 < 300, 'va por donde ha ido el raton')
        # un solo puntero: cerca del final hay una flecha blanca y no dos
        bl = sum(1 for y in range(max(0, y1 - 40), min(H, y1 + 60)) for x in range(max(0, x1 - 40), min(W, x1 + 60)) if min(b.getpixel((x, y))) > 235); print('  blancos junto al final:', bl); ck(40 < bl < 1300, 'el puntero')      # con la pantalla nitida (SOMA_1254) hay mas puntos del todo blancos: 988 a 1920 x 1080
    if completa:
        m('sendkey alt-ret 80', 3); c = foto('g3_ventana'); ck(max(max(c.getpixel((x, 10))) for x in range(0, W, 3)) > 60, 'Alt+Intro vuelve a la ventana')
    m('mouse_button 2', 0.3); m('mouse_button 0', 1.5); foto('g3_fuera')
    ck(espera('[CMD] uptime', 90), 'acaba'); time.sleep(2); s = leer(); q.terminate(); q.wait(10)
    ck('Hasta luego' in s.split('[CMD] abrir somapc texto')[-1], 'con el derecho se sale'); ck('PANIC' not in s, 'sin fallos del nucleo')
    print('prueba_somapc_completa_1210:' if completa else 'prueba_somapc_vga_1206:', 'OK' if not fallos else 'FALLOS')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
