#!/usr/bin/env python3
"""SOMA_1411_NEOGEO_ESTUDIO: la ventana del estudio en SOMA arrancado en QEMU, con un pendrive: crear un proyecto, abrirlo en el estudio, F9 (jugar),
Intro y andar con el teclado, y mirar la pantalla: el juego dentro de la ventana y los fps.
    python3 tests/prueba_neogeo_estudio_1411.py       (FOTO=carpeta: guarda las capturas; VER=1: ensena la salida)"""
import os, re, socket, subprocess, sys, tempfile, time, shutil
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
ISO = os.path.join(RAIZ, 'build/soma.iso')
fallos = 0

def ck(ok, d):
    global fallos
    print('  %-5s %s' % ('ok' if ok else 'FALLO', d)); fallos += not ok

def cuenta(p, col, tol=10):                                             # puntos de ese color en la captura
    if not os.path.exists(p): return 0
    b = open(p, 'rb').read(); m = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', b); o = m.end(); n = 0
    for i in range(o, len(b) - 2, 3 * 5): n += abs(b[i] - col[0]) < tol and abs(b[i + 1] - col[1]) < tol and abs(b[i + 2] - col[2]) < tol
    return n * 5

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    with tempfile.TemporaryDirectory() as d:
        open(d + '/h.img', 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(d + '/h.img', 'r+b') as f: sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        raw, mon = d + '/s.txt', d + '/mon'
        o = ['@9000', 'megadrive neogeo nuevo Salto plataformas', 'megadrive neogeo estudio Salto', '@4000', 'echo LISTO', '@60000', 'megadrive', 'megadrive inspector', 'echo FIN']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={d}/h.img,format=raw', '-device', 'usb-storage,bus=x.0,drive=u', '-cdrom', ISO, '-boot', 'd',
             '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(o), '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def espera(t, n):
            for _ in range(n):
                if t in leer(): return
                time.sleep(1)
        def orden(*c):
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2)
            for x in c: s.send((x + '\n').encode()); time.sleep(0.4)
            s.close()
        def foto(n):
            p = '%s/%s.ppm' % (d, n); orden('screendump ' + p); time.sleep(2.5)
            if os.environ.get('FOTO') and os.path.exists(p): shutil.copy(p, os.path.join(os.environ['FOTO'], '1411_%s.ppm' % n))
            return p
        try:
            espera('[CMD] echo LISTO', 300); time.sleep(2)
            for _ in range(8):                                          # SOMA_1435_NEOGEO_TECLAS: hasta que la ventana este pintada
                a = foto('abierto'); azul0 = cuenta(a, (0xF5, 0xB8, 0x3D))
                if azul0 > 1500 and cuenta(a, (0x5C, 0xB8, 0x52)) > 2000: break
            orden('sendkey f9'); time.sleep(9); foto('titulo'); orden('sendkey ret 300'); time.sleep(7); b = foto('jugando'); orden('sendkey right 2500'); time.sleep(4); c = foto('anda'); igual = open(b, 'rb').read() == open(c, 'rb').read()
            orden('sendkey esc'); time.sleep(2); foto('parado'); espera('[CMD] echo FIN', 200)
        finally:
            q.kill(); q.wait()
        s = leer(); verde = cuenta(b, (0x5C, 0xB8, 0x52)); verde0 = cuenta(a, (0x5C, 0xB8, 0x52))
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive'):][:6000])
    ck('Hecho: /usuario/neogeo/Salto' in s, 'nuevo'); ck('Abierto en el estudio' in s, 'la orden estudio')
    ck(azul0 > 1500, 'la ventana, con su boton Jugar: %d puntos dorados' % azul0); ck(verde0 > 2000, 'y el nivel en el editor: %d puntos de hierba' % verde0); ck(verde > verde0 + 1000, 'el juego, dentro de la ventana: %d puntos de hierba' % verde); ck(not igual, 'y anda')
    ck('Jugando: Salto' in s or 'Salto' in s.split('[CMD] megadrive\n')[-1], (re.search(r'Jugando:.*', s) or ['no se juega'])[0][:120])
    print('prueba_neogeo_estudio_1411:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
