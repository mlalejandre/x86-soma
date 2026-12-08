#!/usr/bin/env python3
"""SOMA_634_PRES_PRESENTAR: presentar a pantalla completa en QEMU.
Cuatro diapositivas: portada; una con transicion "empuja" de 1,5 s y dos formas que entran en los pasos 1 (verde) y 2 (azul); una
oculta; y una con fundido. Se presenta con la orden y se maneja con el teclado: Espacio avanza (transicion, paso 1, paso 2, y salta
la oculta), O la vista del orador, B la pantalla en negro, flecha izquierda vuelve (con todo ya puesto) y Esc sale. Se comprueba
el registro y las capturas: pantalla completa sin el escritorio, la transicion a medias (dos diapositivas a la vez), los pasos,
la vista del orador, el negro y la vuelta.
    make ARCH=x86_64 && python3 tests/prueba_pres_634.py      (deja build/tests/pres_634_*.png)"""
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
        open(hdd, 'wb').truncate(128 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta nueva Charla', 'presenta tema claro', 'presenta titulo 1 Bienvenidos', 'presenta subtitulo 1 Prueba de presentar',
                'presenta diapo anade solo-titulo', 'presenta titulo 2 Dos pasos', 'presenta diapo trans 2 empuja 1500',
                'presenta elem 2 anade forma elipse', 'presenta elem 2 2 pos 200 400 500 500', 'presenta elem 2 2 relleno 22c55e', 'presenta elem 2 2 anim fundido 1',
                'presenta elem 2 anade forma rectangulo', 'presenta elem 2 3 pos 1200 400 500 500', 'presenta elem 2 3 relleno 2563eb', 'presenta elem 2 3 anim sube 2',
                'presenta diapo anade solo-titulo', 'presenta titulo 3 Oculta', 'presenta diapo oculta 3',
                'presenta diapo anade portada', 'presenta titulo 4 Gracias', 'presenta notas 4 Despedirse // y preguntar', 'presenta diapo trans 4 fundido 400',
                'presenta presentar']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.4):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        def captura(n, e=1.5):
            pp = os.path.join(d, n + '.ppm'); monitor('screendump ' + pp, e)
            try: im = Image.open(pp).convert('RGB'); im.save(os.path.join(RAIZ, 'build', 'tests', 'pres_634_%s.png' % n)); return im
            except Exception: return None
        for _ in range(240):
            time.sleep(1)
            if '[PRESENTA] presentando' in leer(): break
        time.sleep(4)
        c = {}
        c['portada'] = captura('portada')
        monitor('sendkey spc', 0.05); c['transicion'] = captura('transicion', 0.6)
        time.sleep(3); c['paso0'] = captura('paso0')
        monitor('sendkey spc', 2); c['paso1'] = captura('paso1')
        monitor('sendkey spc', 2); c['paso2'] = captura('paso2')
        monitor('sendkey spc', 3); c['ultima'] = captura('ultima')
        monitor('sendkey o', 3); c['orador'] = captura('orador', 2)
        monitor('sendkey o', 2); monitor('sendkey b', 1.5); c['negro'] = captura('negro')
        monitor('sendkey b', 1.5); monitor('sendkey left', 2.5); c['vuelta'] = captura('vuelta')
        monitor('sendkey esc', 3)
        s = leer()
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        open(os.path.join(RAIZ, 'build', 'tests', 'pres_634_serie.txt'), 'w').write(s)
        log = [l for l in s.splitlines() if l.startswith('[PRESENTA]')]
        print('\n'.join(log))
        pr.append(('empieza en la 1', '[PRESENTA] presentando desde la 1' in s))
        pr.append(('pasa a la 2 con "empuja"', '[PRESENTA] diapositiva 2 (empuja)' in s))
        pr.append(('los pasos 1 y 2', '[PRESENTA] paso 1 de la diapositiva 2' in s and '[PRESENTA] paso 2 de la diapositiva 2' in s))
        pr.append(('salta la oculta (de la 2 a la 4, con fundido)', '[PRESENTA] diapositiva 4 (fundido)' in s and 'diapositiva 3' not in s))
        pr.append(('vuelve a la 2 y sale con Esc', s.count('[PRESENTA] diapositiva 2') >= 2 and '[PRESENTA] fin de la presentacion' in s))
        def px(im, x, y): return im.getpixel((x, y)) if im else (0, 0, 0)
        verde = lambda p: p[1] > 150 and p[0] < 100 and p[2] < 140
        azul = lambda p: p[2] > 180 and p[0] < 80 and p[1] < 140
        if all(c.values()):
            # pantalla completa: arriba del todo no esta la barra del escritorio, sino la diapositiva (tema Claro: blanco)
            pr.append(('pantalla completa (sin el escritorio): %s' % (px(c['portada'], 960, 5),), min(px(c['portada'], 960, 5)) > 220 and min(px(c['portada'], 1900, 1075)) > 200))
            pr.append(('paso 0: las formas aun no se ven', not verde(px(c['paso0'], 430, 700)) and not azul(px(c['paso0'], 1430, 700))))
            pr.append(('paso 1: la verde', verde(px(c['paso1'], 430, 700)) and not azul(px(c['paso1'], 1430, 700))))
            pr.append(('paso 2: y la azul', verde(px(c['paso2'], 430, 700)) and azul(px(c['paso2'], 1430, 700))))
            t = c['transicion']
            # empuja: a media transicion se ven las dos diapositivas a la vez; basta con que la captura no sea igual a ninguna de las dos
            dif = lambda a, b: sum(1 for x in range(0, 1920, 40) for y in range(0, 1080, 40) if a.getpixel((x, y)) != b.getpixel((x, y)))
            pr.append(('la transicion a medias (%d y %d puntos distintos de la 1 y la 2)' % (dif(t, c['portada']), dif(t, c['paso0'])), dif(t, c['portada']) > 20 and dif(t, c['paso0']) > 20))
            pr.append(('la vista del orador (fondo oscuro, borde naranja)', px(c['orador'], 5, 540)[0] < 30 and sum(1 for x in range(0, 1300) if (lambda p: p[0] > 220 and 120 < p[1] < 170 and p[2] < 90)(c['orador'].getpixel((x, 79)))) > 300))
            pr.append(('B: la pantalla en negro', max(px(c['negro'], 960, 540)) < 10 and max(px(c['negro'], 100, 100)) < 10))
            pr.append(('al volver, la 2 con todo puesto', verde(px(c['vuelta'], 430, 700)) and azul(px(c['vuelta'], 1430, 700))))
    mal = 0
    for t2, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t2); mal += not ok
    print('[pres 634] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
