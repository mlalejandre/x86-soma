#!/usr/bin/env python3
"""SOMA_639_PRES_PRO: tablas, graficos, el patron y las animaciones en QEMU.
1. Con ordenes: una tabla con estilo, los cinco graficos, un pie, los numeros, un logo y animaciones. Se dibujan (los colores donde
   tocan), se guardan y se exportan a PowerPoint: python-pptx encuentra la tabla, los graficos con su tipo y sus datos, el pie, el
   numero (campo de PowerPoint) y las animaciones; LibreOffice lo convierte a PDF con todas sus paginas.
2. Ese PowerPoint se vuelve a abrir en SOMA (leido en ring 3): vuelven la tabla, los graficos, el patron y las animaciones.
3. "presenta ia a partir de" unas notas con una tabla Markdown y un ```grafico: salen como tabla y grafico.
4. En la ventana, con el teclado: se elige la tabla, Intro abre la rejilla de datos, se escribe en una celda y la tabla cambia.
    make ARCH=x86_64 && python3 tests/prueba_pres_639.py      (deja build/tests/pres_639_*)"""
import os, re, shutil, socket, subprocess, sys, tempfile, time, zipfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
SAL = os.path.join(RAIZ, 'build', 'tests')
NOTAS = """# Resultados 2026
Lo que ha pasado este ano

## Por region
| Region | Ventas | Cambio |
|---|---:|---|
| Norte | 1.250 | +12 % |
| Sur | 980 | +8 % |

## Evolucion
```grafico lineas
| | Ventas |
| Ene | 12 |
| Feb | 18 |
| Mar | 15 |
```
"""

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    from PIL import Image
    os.makedirs(SAL, exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, logo, notas = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'logo.png', 'datos.md'))
        Image.new('RGB', (120, 60), (255, 0, 255)).save(logo); open(notas, 'w').write(NOTAS)
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/presentaciones'], check=True, stdout=subprocess.DEVNULL)
        for f in (logo, notas): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/presentaciones/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta nueva Informe', 'presenta tema corporativo', 'presenta titulo 1 Informe trimestral', 'presenta pie Empresa Ejemplo', 'presenta numeros si', 'presenta logo /presentaciones/logo.png',
                'presenta diapo anade solo-titulo', 'presenta titulo 2 Regiones', 'presenta elem 2 anade tabla',
                'presenta elem 2 2 datos Region::Ventas::Cambio // Norte::1.250::+12 % // Sur::980::+8 % // Este::1.430::+15 %', 'presenta elem 2 2 estilo cabecera bandas col1',
                'presenta elem 2 2 alinea centro', 'presenta elem 2 2 anim fundido 1']
        for k, g in enumerate(['columnas', 'barras', 'lineas', 'tarta', 'anillo']):
            n = 3 + k
            ords += [f'presenta diapo anade solo-titulo', f'presenta titulo {n} Grafico de {g}', f'presenta elem {n} anade grafico {g}', f'presenta elem {n} 2 anim sube 1']
            if g in ('tarta', 'anillo'): ords.append(f'presenta elem {n} 2 datos ::Cuota // Norte::40 // Sur::35 // Este::25')
            if g == 'columnas': ords.append(f'presenta elem {n} 2 valores si')
        ords += ['presenta lista', 'presenta png 2 /presentaciones/t.png 960', 'presenta png 3 /presentaciones/g.png 960', 'presenta png 6 /presentaciones/r.png 960',
                 'presenta guarda /presentaciones/informe.pres', 'presenta pptx /presentaciones/informe.pptx',
                 'presenta abre /presentaciones/informe.pptx', 'presenta guarda /presentaciones/vuelta.pres', 'echo FIN_PPTX',
                 'presenta ia a partir de /presentaciones/datos.md', 'presenta guarda /presentaciones/ia.pres', 'echo FIN_IA',
                 'presenta abre /presentaciones/informe.pres', 'presenta ventana', 'echo LISTO_VENTANA']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.4):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        def captura(n, e=1.5):
            pp = os.path.join(d, n + '.ppm'); monitor('screendump ' + pp, e)
            try: im = Image.open(pp).convert('RGB'); im.save(os.path.join(SAL, 'pres_639_%s.png' % n)); return im
            except Exception: return None
        for _ in range(500):
            time.sleep(1)
            if leer().count('LISTO_VENTANA') >= 2: break
        time.sleep(5)
        # la ventana: a la diapositiva 2, Tab Tab (el titulo y la tabla), Intro (los datos), escribir en la celda
        monitor('sendkey down', 1); monitor('sendkey tab', 0.8); monitor('sendkey tab', 0.8)
        v0 = captura('tabla_elegida')
        monitor('sendkey ret', 1.5); v1 = captura('rejilla')
        for ch in 'zona':
            monitor('sendkey ' + ch, 0.3)
        monitor('sendkey tab', 0.8); v2 = captura('rejilla_escrita'); monitor('sendkey esc', 1); monitor('sendkey ctrl-s', 3)
        v3 = captura('tabla_cambiada')
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); open(os.path.join(SAL, 'pres_639_serie.txt'), 'w').write(s)
        def saca(src, dst):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', src, dst], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); return os.path.exists(dst)
        malos = [l for l in s.splitlines() if l.startswith('presenta: ') and ('uso' in l or 'no ' in l[:30] or 'existe' in l)]
        print('  ordenes que fallan:', malos[:5])
        pr.append(('todas las ordenes van', not malos))
        # 1. dibujo
        def png(n):
            f = os.path.join(d, n); return Image.open(f).convert('RGB') if saca('/presentaciones/' + n, f) else None
        t, g, r = png('t.png'), png('g.png'), png('r.png')
        for n, im in (('t', t), ('g', g), ('r', r)):
            if im: im.save(os.path.join(SAL, 'pres_639_%s.png' % n))
        cerca = lambda a, b: all(abs(a[i] - b[i]) < 40 for i in range(3))
        cuenta = lambda im, c, caja: sum(1 for y in range(caja[1], caja[3], 2) for x in range(caja[0], caja[2], 2) if cerca(im.getpixel((x, y)), c))
        pr.append(('la tabla: cabecera azul del tema (0B3B8C)', t is not None and cuenta(t, (0x0B, 0x3B, 0x8C), (0, 100, 960, 300)) > 800))
        pr.append(('el logo y el pie, abajo', t is not None and cuenta(t, (255, 0, 255), (0, 480, 200, 540)) > 30))
        pr.append(('las columnas: dos series (0B3B8C y 00A3E0)', g is not None and cuenta(g, (0x0B, 0x3B, 0x8C), (0, 100, 960, 480)) > 300 and cuenta(g, (0x00, 0xA3, 0xE0), (0, 100, 960, 480)) > 300))
        pr.append(('la tarta: tres colores', r is not None and sum(1 for c in ((0x0B, 0x3B, 0x8C), (0x00, 0xA3, 0xE0), (0xF2, 0xA9, 0x00)) if cuenta(r, c, (0, 100, 960, 480)) > 300) == 3))
        # el archivo de SOMA
        pres = os.path.join(d, 'informe.pres'); txt = open(pres, encoding='utf-8').read() if saca('/presentaciones/informe.pres', pres) else ''
        pr.append(('se guarda: tabla, 5 graficos, pie, numero y logo', 'elem tabla' in txt and txt.count('elem grafico') == 5 and 'pie Empresa Ejemplo' in txt and 'pienum 1' in txt and 'logo /presentaciones/logo.png' in txt))
        # el PowerPoint
        pp = os.path.join(d, 'informe.pptx')
        if saca('/presentaciones/informe.pptx', pp):
            shutil.copy(pp, os.path.join(SAL, 'pres_639_informe.pptx'))
            from pptx import Presentation
            P = Presentation(pp); formas = [sh for sl in P.slides for sh in sl.shapes]
            tablas = [sh for sh in formas if sh.has_table]; graf = [sh.chart for sh in formas if sh.has_chart]
            tipos = [str(c.chart_type).split('.')[-1].split(' ')[0] for c in graf]
            print('  ', len(P.slides), 'diapositivas; tablas', len(tablas), '; graficos', tipos)
            pr.append(('python-pptx: la tabla con sus celdas', len(tablas) == 1 and tablas[0].table.cell(2, 0).text == 'Sur' and tablas[0].table.cell(0, 2).text == 'Cambio'))
            pr.append(('python-pptx: los 5 graficos con su tipo', tipos == ['COLUMN_CLUSTERED', 'BAR_CLUSTERED', 'LINE_MARKERS', 'PIE', 'DOUGHNUT']))
            pr.append(('python-pptx: los datos del grafico', graf and list(graf[0].plots[0].series[0].values) == [12.0, 18.0, 15.0, 22.0] and list(graf[0].plots[0].categories) == ['Ene', 'Feb', 'Mar', 'Abr']))
            z = zipfile.ZipFile(pp); s2 = z.read('ppt/slides/slide2.xml').decode()
            pr.append(('el pie, el numero (campo) y el logo en las diapositivas', 'SOMA-pie' in s2 and 'type="slidenum"' in s2 and 'SOMA-logo' in s2 and 'Empresa Ejemplo' in s2))
            pr.append(('las animaciones (p:timing)', '<p:timing>' in s2 and 'presetClass="entr"' in s2 and 'clickEffect' in s2))
            subprocess.run(['soffice', '--headless', '--convert-to', 'pdf', '--outdir', d, pp], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=240)
            pdf = os.path.join(d, 'informe.pdf'); info = subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout if os.path.exists(pdf) else ''
            pr.append(('LibreOffice lo convierte (7 paginas)', bool(re.search(r'Pages:\s+7', info))))
            if os.path.exists(pdf): subprocess.run(['pdftoppm', '-r', '40', '-png', pdf, os.path.join(SAL, 'pres_639_lo')], stdout=subprocess.DEVNULL)
        else: pr.append(('se exporta a PowerPoint', False))
        # 2. de vuelta
        m = re.search(r'\[PRESENTA\] PowerPoint abierto: /presentaciones/informe.pptx \((\d+) diapositivas, (\d+) imagenes, (\d+) avisos\)', s)
        print('  ', m.group(0) if m else '(no se abrio)')
        pr.append(('se vuelve a abrir: 7 diapositivas, el logo, 0 avisos', bool(m) and m.groups() == ('7', '1', '0')))
        vu = os.path.join(d, 'vuelta.pres'); tv = open(vu, encoding='utf-8').read() if saca('/presentaciones/vuelta.pres', vu) else ''
        pr.append(('y vuelven la tabla, los graficos, el patron y las animaciones', 'elem tabla' in tv and tv.count('elem grafico') == 5 and 'pie Empresa Ejemplo' in tv and 'pienum 1' in tv and 'logo /presentaciones/informe_imagenes/' in tv and ' sube 1 ' in tv and ' fundido 1 ' in tv))
        # 3. IA
        ia = os.path.join(d, 'ia.pres'); ti = open(ia, encoding='utf-8').read() if saca('/presentaciones/ia.pres', ia) else ''
        pr.append(('las notas con una tabla y un grafico Markdown', 'elem tabla' in ti and 'elem grafico' in ti and ' lineas ' in ti and 'Norte\\t1.250' in ti))
        # 4. la ventana
        pr.append(('la rejilla de datos se abre con Intro', v0 is not None and v1 is not None and sum(1 for y in range(200, 800, 8) for x in range(400, 1500, 8) if v0.getpixel((x, y)) != v1.getpixel((x, y))) > 2000))
        tf = os.path.join(d, 'informe2.pres'); t2 = open(tf, encoding='utf-8').read() if saca('/presentaciones/informe.pres', tf) else ''
        pr.append(('lo escrito en la celda queda en la tabla (y se guarda)', 'texto zona\\tVentas' in t2 or 'texto Regionzona' in t2 or 'zona' in t2))
    mal = 0
    for t3, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t3); mal += not ok
    print('[pres 639] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
