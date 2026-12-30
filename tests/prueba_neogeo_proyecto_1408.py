#!/usr/bin/env python3
"""SOMA_1408_NEOGEO_PROYECTO: crear un juego de Neo Geo desde la Terminal, en SOMA arrancado en QEMU: nuevo, juega (con la BIOS de SOMA), exporta,
informe y un error, con la unidad del usuario (y ahi un proyecto de 128 MiB de dibujos y 16 de sonido) y sin ella (en /tmp). FOTO=carpeta guarda las capturas.
    make ARCH=x86_64 && python3 tests/prueba_neogeo_proyecto_1408.py      (VER=1 ensena la consola serie)"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
ISO = os.path.join(RAIZ, 'build', 'soma.iso')
fallos = 0

def ck(ok, d):
    global fallos
    fallos += not ok
    print(('  ok   ' if ok else '  FALLO'), d, flush=True)

def verdes(p):                                                           # la hierba de la plantilla (#5CB852), en la captura
    if not os.path.exists(p): return 0
    b = open(p, 'rb').read(); b = b[b.index(b'\n255\n') + 5:]; n = 0
    for i in range(0, len(b) - 2, 3): n += abs(b[i] - 0x5C) < 14 and abs(b[i + 1] - 0xB8) < 14 and abs(b[i + 2] - 0x52) < 14
    return n

def pendrive(d):                                                         # uno de SOMA, con el proyecto Grande dentro: los dibujos, al maximo de la consola
    img, pl = os.path.join(d, 'h.img'), os.path.join(d, 'pl')
    subprocess.run([sys.executable, os.path.join(RAIZ, 'tools', 'neo_plantilla_hace.py'), '--saca', 'ensamblador', pl, 'Grande'], check=True, stdout=subprocess.DEVNULL)
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        p = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))['parts'][3]; u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), p.lba, p.n)
        for c, _, fs in os.walk(pl):
            r = '/neogeo/Grande' + c[len(pl):]; u.mkdirs(r)
            for n in fs:
                b = open(os.path.join(c, n), 'rb').read().replace(b'%NOMBRE%', b'Grande')
                if n == 'graficos.asm': b += b'\n        seccion c\n        incbin  "datos/dibujos.bin"\n        seccion v1\n        incbin  "datos/voces.bin"\n'
                u.escribir(r + '/' + n, b)
        u.mkdirs('/neogeo/Grande/datos'); u.escribir('/neogeo/Grande/datos/dibujos.bin', os.urandom((128 << 20) - 4096)); u.escribir('/neogeo/Grande/datos/voces.bin', os.urandom(16 << 20))

def una(disco):
    base = '/usuario/neogeo' if disco else '/tmp/neogeo'
    with tempfile.TemporaryDirectory() as d:
        raw, mon, ppm = os.path.join(d, 's.txt'), os.path.join(d, 'm'), os.path.join(d, 'f.ppm')
        o = ['@9000', 'megadrive neogeo juega', 'megadrive neogeo nuevo Mi Juego ensamblador', 'megadrive neogeo juega', '@30000', 'megadrive', 'megadrive inspector', '@4000', 'megadrive inspector',
             'echo FOTO', '@6000', 'megadrive para', '@1500', 'megadrive neogeo exporta', 'megadrive neogeo informe', 'megadrive neogeo proyectos',
             'echo nada > ' + base + '/Mi-Juego/codigo/principal.asm', 'megadrive neogeo monta Mi Juego'] + (['megadrive neogeo juega Grande', '@120000', 'megadrive neogeo proyecto', 'megadrive', 'megadrive neogeo informe'] if disco else []) + ['echo FIN']
        q = ['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(o).replace(',', ',,'),
             '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot']
        if disco:
            pendrive(d); q += ['-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={d}/h.img,format=raw', '-device', 'usb-storage,bus=x.0,drive=u']
        q = subprocess.Popen(q, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def espera(t, n):
            for _ in range(n):
                if t in leer(): return
                time.sleep(1)
        try:
            espera('[CMD] echo FOTO', 300)
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3); s.send(('screendump ' + ppm + '\n').encode()); time.sleep(3); s.close()
            espera('[CMD] echo FIN', 400)
        finally:
            q.kill(); q.wait()
        s = leer(); v = verdes(ppm)
        if os.environ.get('FOTO') and os.path.exists(ppm): shutil.copy(ppm, os.path.join(os.environ['FOTO'], '1408_%s.ppm' % ('disco' if disco else 'tmp')))
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive'):][:9000])
    t = lambda c: (s.split('[CMD] ' + c + '\n', 1) + [''])[1].split('[CMD]')[0]
    ck('Hecho: ' + base + '/Mi-Juego' in s, 'nuevo: %s' % base)
    ck('Montado: ' + base + '/Mi-Juego/salida/juego.neo' in s and 'A jugar' in s, 'juega: %s' % (re.search(r'Montado:.*', s) or [''])[0][:110])
    ck('Jugando:' in s, (re.search(r'Jugando:.*', s) or ['no se juega'])[0][:110])
    ck(v > 1500, 'se ve el suelo de la plantilla: %d puntos verdes' % v)
    ck('y los chips en salida/chips' in s, 'exporta')
    ck(re.search(r'principal\.asm, l.nea 1', s) is not None, 'el error, con su archivo y su linea: %s' % (re.search(r'codigo/\S+\.asm, l.*', s) or [''])[0][:110])
    if disco:
        g = s[s.rfind('[CMD] megadrive neogeo juega Grande'):]
        ck('Montado: /usuario/neogeo/Grande' in g and 'Jugando: Grande' in g, 'el grande: %s' % (re.search(r'Montado:.*|No .*', g) or [''])[0][:130])

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    for disco in (1, 0): una(disco)
    print('prueba_neogeo_proyecto_1408:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
