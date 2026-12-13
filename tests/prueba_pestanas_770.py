#!/usr/bin/env python3
"""SOMA_770_PESTANAS: en QEMU con un pendrive de SOMA de verdad. En Archivos, en /usuario/Docs: "Abrir en una pestana nueva"
en el menu de Proyecto abre la segunda pestana; un clic en la primera vuelve a Docs; carta.txt, arrastrada a la pestana de
Proyecto, se mueve alli (se mira en el pendrive); Ctrl+T abre una tercera, Ctrl+Tab cambia y Ctrl+W la cierra.
Deja las capturas en la carpeta que se le pase.
    make ARCH=x86_64 && python3 tests/prueba_pestanas_770.py [carpeta_capturas]"""
import os, re, socket, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def usb_exfat(path, etiqueta, mib=64):
    n = mib * 2048
    with open(path, 'wb') as f:
        f.truncate((n + 2048) * 512)
        m = bytearray(512); struct.pack_into('<B3sB3sII', m, 446, 0, b'\0\0\0', 0x07, b'\0\0\0', 2048, n); m[510:512] = b'\x55\xAA'
        f.write(bytes(m))
    with open(path, 'r+b') as f:
        sd.exfat_formatear(sd.Disco(f, n + 2048), 2048, n, etiqueta)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); img = os.path.join(d, 'pen.img'); usb = os.path.join(d, 'usb.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Docs/Proyecto'); u.escribir('/Docs/carta.txt', b'hola\n'); u.escribir('/Docs/.secreto.txt', b'x')
    usb_exfat(usb, 'KINGSTON')
    ordenes = ['@9000', 'echo LISTO', 'archivos /usuario/Docs', '@80000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,port=1,drive=u',
                          '-drive', f'if=none,id=c,file={usb},format=raw', '-device', 'usb-storage,bus=x.0,port=2,drive=c',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def foto(n): m(f'screendump {fotos}/{n}.ppm', 1.0)
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = min(100, x); dy = min(100, y); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    def clic(x, y, boton=1, e=1.0): ir(x, y); m('mouse_button %d' % boton, 0.15); m('mouse_button 0', e)
    # el menu de Archivos (fm_draw_menu): filas de 26 px desde y + 6 y separadores de 9; alto 12 + 26 filas + 9 separadores; se abre
    # bajo el clic y, si no cabe, encima, sin salirse de la ventana (cliente desde la ventana + 31). El boton derecho de QEMU es el 2.
    def menu_y(clic_y, filas, seps, ventana_y, alto_ventana=480):
        h = 12 + filas * 26 + seps * 9; cy, cb = ventana_y + 31, ventana_y + alto_ventana
        y = clic_y + 1
        if y + h > cb - 4: y = clic_y - h
        return max(y, cy + 4)
    def fila(y_menu, antes_filas, antes_seps): return y_menu + 6 + antes_filas * 26 + antes_seps * 9 + 13
    pos = [0, 0]
    def mueve(x, y, paso=100, e=0.03):
        dx, dy = x - pos[0], y - pos[1]
        while dx or dy:
            sx = max(-paso, min(paso, dx)); sy = max(-paso, min(paso, dy)); m('mouse_move %d %d' % (sx, sy), e); dx -= sx; dy -= sy
        pos[0], pos[1] = x, y
    def ir2(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        pos[0] = pos[1] = 0
        mueve(x, y)
    # la ventana en (1281, 40), 618 x 480; la tira de pestanas de y = 119 a 153 (centro 136); pestanas de 220 desde x = 1289;
    # con la tira, las filas empiezan 34 px mas abajo (la primera, en 198)
    s = ''
    try:
        ck(espera('LISTO'), 'arranca'); time.sleep(8)
        foto('1_docs')
        clic(1500, 162, 2, 1.0); foto('2_menu')
        clic(1660, fila(menu_y(162, 13, 4, 40), 1, 0), 1, 1.5); foto('3_dos_pestanas')
        clic(1360, 136, 1, 1.5); foto('4_vuelve_a_docs')
        ir2(1500, 228); time.sleep(0.4); m('mouse_button 1', 0.3)       # carta.txt, a la pestana de Proyecto
        mueve(1504, 224, 4, 0.2); mueve(1560, 180, 20, 0.08); mueve(1600, 136, 20, 0.08)
        time.sleep(0.6); foto('5_arrastra'); m('mouse_button 0', 2.0); foto('6_soltada')
        m('sendkey ctrl-t', 1.2); foto('7_tres')
        m('sendkey ctrl-tab', 1.2); foto('8_ctrl_tab')
        m('sendkey ctrl-w', 1.2); foto('9_cerrada')
        espera('[CMD] uptime', 200); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        docs = sorted(e[0] for e in u.listar('/Docs')); pro = sorted(e[0] for e in u.listar('/Docs/Proyecto'))
    print('  Docs:', docs, ' Proyecto:', pro)
    ck('carta.txt' in pro and 'carta.txt' not in docs, 'carta.txt, soltada en la pestana, esta en Proyecto')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_pestanas_770:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
