#!/usr/bin/env python3
"""SOMA_632_PRES_NUCLEO: Presentaciones (el nucleo) en QEMU, solo con la orden "presenta".
Crea una presentacion con el tema SOMA: portada, titulo y texto con vinetas y niveles, dos columnas, imagen y texto (una foto
del almacen, decodificada en ring 3), una cita y una diapositiva en blanco con una estrella y una flecha. Exporta cada diapositiva
a PNG y todo a PDF, guarda, vuelve a abrir y guarda otra vez (el archivo sale identico). Comprueba los colores del tema, que hay
texto donde toca, la foto, las formas, el PDF (paginas y tamano) y el archivo.
    make ARCH=x86_64 && python3 tests/prueba_pres_632.py      (deja build/tests/pres_632_*.png)"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    from PIL import Image
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        F, hdd, raw = (os.path.join(d, n) for n in ('foto.png', 'hdd.img', 'serie.txt'))
        Image.new('RGB', (800, 600), (40, 200, 90)).save(F)          # una foto verde
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/presentaciones'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', F, '/presentaciones/foto.png'], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta nueva Mi charla', 'presenta tema soma',
                'presenta titulo 1 El futuro de SOMA', 'presenta subtitulo 1 Un sistema operativo hecho a mano',
                'presenta diapo anade titulo-texto', 'presenta titulo 2 Lo que viene',
                'presenta texto 2 Presentaciones como PowerPoint // + Temas y disenos // + Exportar a PDF // Montaje de video // Todo en ring 3 cuando lee datos de fuera',
                'presenta diapo anade dos-columnas', 'presenta titulo 3 Antes y ahora', 'presenta texto 3 Antes // Lento', 'presenta elem 3 3 texto Ahora // Rapido',
                'presenta diapo anade imagen-texto', 'presenta titulo 4 Una foto', 'presenta elem 4 2 ruta /presentaciones/foto.png', 'presenta texto 4 Verde // de prueba',
                'presenta diapo anade cita', 'presenta texto 5 La sencillez es la maxima sofisticacion', 'presenta subtitulo 5 Leonardo da Vinci',
                'presenta diapo anade blanco', 'presenta elem 6 anade forma estrella', 'presenta elem 6 1 pos 760 340 400 400', 'presenta elem 6 1 relleno fbbf24',
                'presenta elem 6 anade forma flecha', 'presenta elem 6 2 pos 200 800 600 120', 'presenta elem 6 2 relleno t5',
                'presenta diapo trans 2 empuja 600', 'presenta notas 2 Recordar // hablar despacio',
                'presenta lista', 'echo PNGS']
        for i in range(1, 7): ords.append('presenta png %d /presentaciones/d%d.png 960' % (i, i))
        ords += ['presenta pdf /presentaciones/charla.pdf', 'presenta guarda /presentaciones/charla.pres', 'presenta nueva Otra', 'presenta abre /presentaciones/charla.pres',
                 'presenta guarda /presentaciones/charla2.pres', 'presenta lista', 'echo FIN_PRUEBA']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(600):
            time.sleep(1)
            if 'FIN_PRUEBA' in leer().split('echo FIN_PRUEBA')[-1] or leer().count('FIN_PRUEBA') >= 2: break
        time.sleep(3); q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        open(os.path.join(RAIZ, 'build', 'tests', 'pres_632_serie.txt'), 'w').write(s)
        lst = s.split('[CMD] presenta lista')[1] if '[CMD] presenta lista' in s else ''
        print(lst[:900])
        pr.append(('la lista: 6 diapositivas con sus titulos', '6 diapositivas, tema SOMA' in lst and 'El futuro de SOMA' in lst and 'Una foto' in lst))
        im = {}
        for i in range(1, 7):
            o = os.path.join(d, 'd%d.png' % i)
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/presentaciones/d%d.png' % i, o], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if os.path.exists(o): im[i] = Image.open(o).convert('RGB'); im[i].save(os.path.join(RAIZ, 'build', 'tests', 'pres_632_d%d.png' % i))
        pr.append(('las 6 diapositivas a PNG de 960x540', len(im) == 6 and all(x.size == (960, 540) for x in im.values())))
        def cuenta(img, caja, f):
            x0, y0, x1, y1 = caja; n = 0
            px = img.load()
            for y in range(y0, y1, 2):
                for x in range(x0, x1, 2):
                    if f(px[x, y]): n += 1
            return n
        blanco = lambda c: c[0] > 200 and c[1] > 200 and c[2] > 200
        rosa = lambda c: abs(c[0] - 0xF4) < 30 and abs(c[1] - 0x72) < 40 and abs(c[2] - 0xB6) < 40
        if len(im) == 6:
            c = im[1].getpixel((20, 20)); pr.append(('fondo del tema SOMA (%s)' % (c,), abs(c[0] - 0x0F) < 12 and abs(c[2] - 0x24) < 14))
            pr.append(('portada: titulo blanco en el centro', cuenta(im[1], (100, 150, 860, 280), blanco) > 300))
            pr.append(('titulo y texto: vinetas rosas a la izquierda', cuenta(im[2], (50, 120, 110, 400), rosa) > 15))
            pr.append(('y la raya de acento bajo el titulo', cuenta(im[2], (55, 100, 130, 116), rosa) > 10))
            pr.append(('dos columnas: texto en las dos', cuenta(im[3], (60, 130, 470, 300), blanco) + cuenta(im[3], (60, 130, 470, 300), lambda c: c[0] > 180) > 50 and cuenta(im[3], (500, 130, 900, 300), lambda c: c[0] > 180) > 50))
            verde = lambda c: abs(c[0] - 40) < 20 and abs(c[1] - 200) < 25 and abs(c[2] - 90) < 25
            pr.append(('imagen y texto: la foto (ring 3) en su hueco', cuenta(im[4], (70, 140, 450, 480), verde) > 3000))
            amarillo = lambda c: c[0] > 230 and abs(c[1] - 0xBF) < 30 and c[2] < 80
            pr.append(('la estrella amarilla en el centro', cuenta(im[6], (420, 200, 540, 330), amarillo) > 300 and not amarillo(im[6].getpixel((385, 175)))))
            pr.append(('la flecha (con el color 5 del tema)', cuenta(im[6], (110, 405, 390, 455), lambda c: c[2] > 150 and c[0] < 150) > 300))
            pr.append(('cita: texto en el centro', cuenta(im[5], (150, 160, 810, 330), blanco) > 200))
        pdf = os.path.join(d, 'c.pdf')
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/presentaciones/charla.pdf', pdf], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ok = os.path.exists(pdf)
        if ok:
            b = open(pdf, 'rb').read()
            pags = len(re.findall(rb'/Type\s*/Page[^s]', b))
            mb = re.search(rb'/MediaBox\s*\[\s*0\s+0\s+([0-9.]+)\s+([0-9.]+)', b)
            pr.append(('PDF: 6 paginas de 960x540 pt (%d, %s)' % (pags, mb and mb.groups()), b[:5] == b'%PDF-' and pags == 6 and mb and float(mb.group(1)) == 960 and float(mb.group(2)) == 540))
        else: pr.append(('PDF', False))
        f1, f2 = os.path.join(d, 'a.pres'), os.path.join(d, 'b.pres')
        for src, dst in (('/presentaciones/charla.pres', f1), ('/presentaciones/charla2.pres', f2)):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', src, dst], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        t1 = open(f1, 'rb').read() if os.path.exists(f1) else b''
        open(os.path.join(RAIZ, 'build', 'tests', 'pres_632_charla.pres'), 'wb').write(t1)
        print(t1.decode('utf-8', 'replace')[:700])
        pr.append(('el archivo: guardar, abrir y guardar sale identico', t1.startswith(b'SOMA-PRES 1') and os.path.exists(f2) and open(f2, 'rb').read() == t1))
        pr.append(('las notas y la transicion se guardan', b'notas Recordar\\nhablar despacio' in t1 and b'diapo titulo-texto empuja 600' in t1))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[pres 632] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
