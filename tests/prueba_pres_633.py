#!/usr/bin/env python3
"""SOMA_633_PRES_VENTANA: la ventana de Presentaciones en QEMU, con el teclado.
La orden crea dos diapositivas (portada "Hola" y titulo-texto "Lista") y abre la ventana. Con el teclado: abajo (diapositiva 2),
Tab Tab (el cuerpo), se escribe en el sitio "uno", Intro, Tab (un nivel), "dos", Intro, "tres", Mayus+Tab (vuelve al nivel 0), Esc
Esc, Ctrl+S; Intro abre los disenos, flecha derecha e Intro (dos columnas), Ctrl+D duplica la diapositiva, Ctrl+Z la quita y
Ctrl+Mayus+Z la vuelve a poner (Ctrl+Y es el historial del portapapeles del sistema), Ctrl+S. Se comprueba el archivo guardado de cada vez y las capturas (la ventana, las miniaturas, el
texto escrito con sus vinetas, el dialogo de disenos).
    make ARCH=x86_64 && python3 tests/prueba_pres_633.py      (deja build/tests/pres_633_*.png)"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    from PIL import Image
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock'))
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta nueva Prueba', 'presenta tema soma', 'presenta titulo 1 Hola', 'presenta subtitulo 1 Desde la ventana',
                'presenta diapo anade titulo-texto', 'presenta titulo 2 Lista', 'presenta ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.5):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.15); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        def captura(n):
            pp = os.path.join(d, n + '.ppm'); monitor('screendump ' + pp, 2.5)
            try: im = Image.open(pp).convert('RGB'); im.save(os.path.join(RAIZ, 'build', 'tests', 'pres_633_%s.png' % n)); return im
            except Exception: return None
        def teclas(t):
            for ch in t: monitor('sendkey ' + ('spc' if ch == ' ' else ch), 0.35)
        def guardado(nombre):
            o = os.path.join(d, nombre)
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/presentaciones/Prueba.pres', o], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            return open(o, 'rb').read().decode('utf-8', 'replace') if os.path.exists(o) else ''
        for _ in range(240):
            time.sleep(1)
            if 'presenta: ventana abierta' in leer(): break
        time.sleep(6)
        c1 = captura('ventana')
        monitor('sendkey down', 1); monitor('sendkey tab', 0.8); monitor('sendkey tab', 0.8)
        teclas('uno'); monitor('sendkey ret'); monitor('sendkey tab'); teclas('dos'); monitor('sendkey ret'); teclas('tres'); monitor('sendkey shift-tab', 1)
        c2 = captura('escribiendo')
        monitor('sendkey esc'); monitor('sendkey esc'); monitor('sendkey ctrl-s', 3)
        q.send_signal(0)
        monitor('sendkey ret', 1.5); monitor('sendkey right', 1); c3 = captura('disenos'); monitor('sendkey ret', 1.5)
        monitor('sendkey ctrl-d', 1.5); monitor('sendkey ctrl-z', 1.5); monitor('sendkey ctrl-shift-z', 1.5); monitor('sendkey ctrl-s', 3)
        c4 = captura('final')
        s = leer()
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        open(os.path.join(RAIZ, 'build', 'tests', 'pres_633_serie.txt'), 'w').write(s)
        # el archivo, al final (los dos Ctrl+S escriben el mismo; el ultimo manda)
        t = guardado('final.pres')
        print(t[:1500])
        diapos = re.findall(r'^diapo (\S+)', t, re.M)
        pr.append(('se escribe en el sitio con niveles: "uno\\n\\tdos\\ntres"', 'texto uno\\n\\tdos\\ntres' in t))
        pr.append(('Intro + flecha + Intro: una de dos columnas; Ctrl+D la duplica; Ctrl+Z/Ctrl+Mayus+Z (%s)' % diapos, diapos == ['portada', 'titulo-texto', 'dos-columnas', 'dos-columnas']))
        pr.append(('Ctrl+S guarda (lo dice el registro)', s.count('[PRESENTA] guardada /presentaciones/Prueba.pres') >= 2))
        acc = lambda c: abs(c[0] - 0xFB) < 30 and abs(c[1] - 0x92) < 40 and abs(c[2] - 0x3C) < 50
        def cuenta(im, caja, f):
            x0, y0, x1, y1 = caja; px = im.load(); return sum(1 for y in range(y0, y1, 2) for x in range(x0, x1, 2) if f(px[x, y]))
        if c1 and c2 and c3 and c4:
            pr.append(('la ventana: color de Presentaciones', cuenta(c1, (0, 0, 1920, 1080), acc) > 200))
            # el texto escrito sale en el lienzo: mas blanco que antes en la zona del cuerpo de la diapositiva 2
            blanco = lambda c: c[0] > 200 and c[1] > 200 and c[2] > 200
            pr.append(('lo escrito se ve en el lienzo (%d px blancos)' % cuenta(c2, (300, 250, 1600, 800), blanco), cuenta(c2, (300, 250, 1600, 800), blanco) > 150))
            pr.append(('las vinetas rosas del tema SOMA', cuenta(c2, (300, 250, 1600, 800), lambda c: abs(c[0] - 0xF4) < 30 and abs(c[1] - 0x72) < 40 and abs(c[2] - 0xB6) < 40) > 8))
            pr.append(('el dialogo de disenos se abre con Intro', cuenta(c3, (300, 100, 1600, 700), lambda c: c == (255, 255, 255)) > 200 or cuenta(c3, (300, 100, 1600, 700), acc) > 200))
    mal = 0
    for t2, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t2); mal += not ok
    print('[pres 633] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
