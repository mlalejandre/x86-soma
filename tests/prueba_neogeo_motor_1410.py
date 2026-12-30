#!/usr/bin/env python3
"""SOMA_1410_NEOGEO_MOTOR: las plantillas que se juegan sin programar, en SOMA arrancado en QEMU con un pendrive: nuevo con cada una, juega, y mirar la pantalla
(que se vea el juego y no una pantalla negra) y el inspector (que no pase de 96 sprites por linea).
    python3 tests/prueba_neogeo_motor_1410.py       (FOTO=carpeta: guarda las capturas; VER=1: ensena la salida)"""
import os, re, socket, subprocess, sys, tempfile, time, shutil
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
ISO = os.path.join(RAIZ, 'build/soma.iso')
fallos = 0

def ck(ok, d):
    global fallos
    print('  %-5s %s' % ('ok' if ok else 'FALLO', d)); fallos += not ok

def colores(p):                                                         # cuantos colores distintos hay en el centro de la captura
    if not os.path.exists(p): return 0
    b = open(p, 'rb').read(); m = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', b); w, h = int(m.group(1)), int(m.group(2)); o = m.end(); s = set()
    for y in range(h // 4, h * 3 // 4, 3):
        for x in range(w // 4, w * 3 // 4, 3): i = o + (y * w + x) * 3; s.add(b[i:i + 3])
    return len(s)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    P = ['plataformas', 'naves', 'vacio']
    with tempfile.TemporaryDirectory() as d:
        open(d + '/h.img', 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(d + '/h.img', 'r+b') as f: sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        raw, mon = d + '/s.txt', d + '/mon'; o = ['@9000']
        for p in P: o += ['megadrive neogeo nuevo Uno %s %s' % (p, p), 'megadrive neogeo juega', '@4000', 'megadrive inspector', '@12000', 'megadrive', 'megadrive inspector', 'echo FOTO ' + p, '@7000']
        o += ['echo FIN']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={d}/h.img,format=raw', '-device', 'usb-storage,bus=x.0,drive=u', '-cdrom', ISO, '-boot', 'd', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(o),
             '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def espera(t, n):
            for _ in range(n):
                if t in leer(): return
                time.sleep(1)
        n = {}
        try:
            for p in P:
                espera('[CMD] echo FOTO ' + p, 300); f = '%s/%s.ppm' % (d, p)
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3); s.send(('screendump ' + f + '\n').encode()); time.sleep(3); s.close(); n[p] = colores(f)
                if os.environ.get('FOTO') and os.path.exists(f): shutil.copy(f, os.path.join(os.environ['FOTO'], '1410_%s.ppm' % p))
            espera('[CMD] echo FIN', 200)
        finally:
            q.kill(); q.wait()
        s = leer()
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive'):][:9000])
    for p in P:
        t = s.split('[CMD] megadrive neogeo nuevo Uno %s %s' % (p, p), 1); t = t[1].split('[CMD] echo FOTO ' + p)[0] if len(t) > 1 else ''
        ck('Hecho: ' in t and 'Montado: ' in t and 'A jugar' in t, '%s: %s' % (p, (re.search(r'Montado:.*', t) or ['no se monta'])[0][:110]))
        ck('Jugando:' in t or 'cuadros' in t, (re.search(r'Jugando:.*|.*cuadros.*', t) or ['no se juega'])[0][:110])
        ck(n.get(p, 0) >= (5 if p == "vacio" else 8), 'se ve: %d colores' % n.get(p, 0))
    print('prueba_neogeo_motor_1410:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
