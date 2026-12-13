#!/usr/bin/env python3
"""SOMA_764_ARRASTRAR: arrastrar y soltar en Archivos, en QEMU con un pendrive de SOMA de verdad (Mi unidad) y el raton.
En Mi unidad/Fuente se arrastra a.txt sobre la carpeta Sub (se mueve dentro: es el mismo disco) y luego b.txt sobre «Destino» en
la barra lateral. Con el equipo apagado se mira el pendrive desde fuera. Deja las capturas en la carpeta que se le pase.
    make ARCH=x86_64 && python3 tests/prueba_arrastrar_764.py [carpeta_capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); img = os.path.join(d, 'pen.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Fuente/Sub'); u.mkdirs('/Destino')
        for n in 'abc': u.escribir(f'/Fuente/{n}.txt', (n * 10).encode())
    ordenes = ['@9000', 'echo LISTO', 'archivos /usuario/Fuente', '@45000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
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
    def foto(n):
        m(f'screendump {fotos}/{n}.ppm', 1.0)
        return os.path.join(fotos, n + '.ppm')
    pos = [0, 0]
    def mueve(x, y, paso=100, e=0.03):
        dx, dy = x - pos[0], y - pos[1]
        while dx or dy:
            sx = max(-paso, min(paso, dx)); sy = max(-paso, min(paso, dy)); m('mouse_move %d %d' % (sx, sy), e); dx -= sx; dy -= sy
        pos[0], pos[1] = x, y
    def ir(x, y):                                          # al punto (x, y) de la pantalla, empezando por la esquina
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        pos[0] = pos[1] = 0
        mueve(x, y)
    def arrastra(x0, y0, x1, y1, nombre):
        ir(x0, y0); time.sleep(0.4); m('mouse_button 1', 0.3)
        mueve(x0 + 4, y0 - 4, 4, 0.2); mueve((x0 + x1) // 2, (y0 + y1) // 2, 20, 0.08); mueve(x1, y1, 20, 0.08)
        time.sleep(0.6); foto(nombre)
        m('mouse_button 0', 1.5)
    s = ''
    try:
        ck(espera('LISTO'), 'arranca'); time.sleep(8)
        foto('1_fuente')
        # Archivos sale arriba a la derecha (1281, 40): filas de 30 px desde y = 162 (Sub, a.txt, b.txt, c.txt)
        arrastra(1500, 192, 1500, 162, '2_sobre_sub')
        time.sleep(2); foto('3_movido')
        # ahora: Sub, b.txt, c.txt. b.txt a «Destino» de la barra lateral
        arrastra(1500, 192, 1345, 268, '4_sobre_destino')
        time.sleep(2); foto('5_movido')
        espera('[CMD] uptime', 200); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        def lee(r):
            try: return u.leer(r)
            except sd.ErrorDisco: return None
        fuente = sorted(n for n, _d, _t in u.listar('/Fuente'))
        sub = sorted(n for n, _d, _t in u.listar('/Fuente/Sub'))
        dest = sorted(n for n, _d, _t in u.listar('/Destino'))
        a, b, c = lee('/Fuente/Sub/a.txt'), lee('/Destino/b.txt'), lee('/Fuente/c.txt')
    print('  Fuente:', fuente, ' Fuente/Sub:', sub, ' Destino:', dest)
    ck(a == b'a' * 10 and 'a.txt' not in fuente, 'a.txt arrastrado sobre Sub: movido dentro')
    ck(b == b'b' * 10 and 'b.txt' not in fuente, 'b.txt arrastrado sobre Destino (barra lateral): movido')
    ck(c == b'c' * 10, 'c.txt no se toca')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_arrastrar_764:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
