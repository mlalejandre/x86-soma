#!/usr/bin/env python3
"""SOMA_636_PRES_IA: crear presentaciones con una frase, en QEMU (sin red: sin modelo de IA).
1. "presenta ia a partir de /presentaciones/notas.md, estilo oceano y en powerpoint": unas notas en Markdown se vuelven
   diapositivas (portada, una por apartado, cierre) con el tema Oceano, se guardan y se exportan a PowerPoint; python-pptx
   lo abre con sus titulos.
2. Al agente: "soma hazme una presentacion sobre los volcanes de 5 diapositivas y en pdf": sin modelo ni Wikipedia, el agente
   la manda a Presentaciones, que hace un esqueleto ordenado (y lo dice) y lo exporta a PDF; la nueva no pisa la anterior.
3. Una nota con cosas raras (HTML, una linea enorme, UTF-8 roto) no rompe nada.
Se ven la ventana con la presentacion hecha y la portada.
    make ARCH=x86_64 && python3 tests/prueba_pres_636.py      (deja build/tests/pres_636_*)"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
NOTAS = """# La energia solar
Notas para la clase de ciencias

## Que es
- La luz del sol convertida en electricidad o calor
- Una fuente renovable y limpia

## Como funciona
- Los paneles fotovoltaicos convierten la luz en corriente continua
  - Celulas de silicio
- Un inversor la pasa a alterna para la casa

## Ventajas
- Sin emisiones al producirla
- Poco mantenimiento
- Cada vez mas barata

## Retos
- Solo produce de dia
- Hacen falta baterias para guardarla
"""

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    from PIL import Image
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, notas, rara = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'notas.md', 'rara.md'))
        open(notas, 'w').write(NOTAS)
        open(rara, 'wb').write(b'# <script>alert(1)</script>\n\n## ' + b'x' * 5000 + b'\n- \xff\xfe roto \xc3\n- <b>negrita</b> **bien**\n' + b'- otra\n' * 400)
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/presentaciones'], check=True, stdout=subprocess.DEVNULL)
        for f in (notas, rara): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/presentaciones/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta ia a partir de /presentaciones/rara.md', 'echo TRAS_RARA',
                'presenta ia a partir de /presentaciones/notas.md, estilo oceano y en powerpoint', 'presenta lista', 'echo FIN_NOTAS',
                'presenta png 1 /presentaciones/portada.png 960', 'presenta png 3 /presentaciones/d3.png 960',
                'presenta ia a partir de /presentaciones/notas.md', 'soma hazme una presentacion sobre los volcanes de 5 diapositivas y en pdf', 'echo FIN_AGENTE', 'presenta lista', 'presenta ventana', 'echo FIN_PRUEBA']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.4):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        for _ in range(600):
            time.sleep(1)
            if leer().count('FIN_PRUEBA') >= 2: break
        time.sleep(5)
        pp = os.path.join(d, 'v.ppm'); monitor('screendump ' + pp, 2)
        try: Image.open(pp).convert('RGB').save(os.path.join(RAIZ, 'build', 'tests', 'pres_636_ventana.png'))
        except Exception: pass
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); open(os.path.join(RAIZ, 'build', 'tests', 'pres_636_serie.txt'), 'w').write(s)
        auto = re.findall(r'\[PRESENTA\] automatica: ([^\n]*)', s)
        for a in auto: print('  ', a)
        pr.append(('una nota rara no rompe nada', 'TRAS_RARA' in s and len(auto) >= 1))
        m = [a for a in auto if 'del archivo' in a and 'Oc' in a]
        pr.append(('las notas: Oceano, a partir del archivo, guardada y en PowerPoint', bool(m) and 'Guardada en' in m[-1] and 'PowerPoint: ' in m[-1]))
        lst = s.split('[CMD] presenta lista')[1][:900] if '[CMD] presenta lista' in s else ''
        print(lst[:600])
        pr.append(('la lista: portada "La energia solar", sus apartados y el cierre', all(t in lst for t in ('La energia solar', 'Que es', 'Como funciona', 'Ventajas', 'Retos', 'Gracias'))))
        ag = s.split('[CMD] soma hazme')[-1]
        pr.append(('el agente la manda a Presentaciones', '[PRESENTA] Preparo el guion' in ag and 'olcanes' in ag))
        e = [a for a in auto if 'esqueleto' in a]
        pr.append(('sin modelo: un esqueleto, y lo dice', bool(e)))
        pr.append(('el esqueleto en PDF', bool(e) and 'PDF: ' in e[-1]))
        rutas = re.findall(r'Guardada en (.+?\.pres)\.', ' '.join(auto))
        print('  rutas:', rutas)
        pr.append(('ninguna pisa a otra (la segunda: "La energia solar 2")', len(rutas) == len(set(rutas)) and len(rutas) >= 4 and any(r.endswith('La energia solar 2.pres') for r in rutas)))
        v = [a for a in auto if 'olcanes' in a]
        pr.append(('la de los volcanes: 5 diapositivas, tema "Los volcanes", PDF de 5 paginas', bool(v) and '\u00abLos volcanes\u00bb: 5 diapositivas' in v[-1] and re.search(r'PDF: .*\(5 paginas\)', s) is not None))
        def saca(src, dst):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', src, dst], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); return os.path.exists(dst)
        pp2 = re.search(r'PowerPoint: (.+?\.pptx)\.', ' '.join(auto))
        sal = os.path.join(d, 's.pptx')
        if pp2 and saca(pp2.group(1), sal):
            from pptx import Presentation
            P = Presentation(sal); tit = [sl.shapes.title.text if sl.shapes.title else '' for sl in P.slides]
            textos = ' '.join(sh.text_frame.text for sl in P.slides for sh in sl.shapes if sh.has_text_frame)
            print('  ', len(P.slides), tit)
            pr.append(('python-pptx abre el PowerPoint (6 diapositivas, los puntos dentro)', len(P.slides) == 6 and 'Celulas de silicio' in textos and 'Poco mantenimiento' in textos))
        else: pr.append(('python-pptx abre el PowerPoint', False))
        for n in ('portada', 'd3'):
            f = os.path.join(d, n + '.png')
            if saca('/presentaciones/%s.png' % n, f): Image.open(f).save(os.path.join(RAIZ, 'build', 'tests', 'pres_636_%s.png' % n))
        f = os.path.join(d, 'portada.png')
        if os.path.exists(f):
            im = Image.open(f).convert('RGB'); px = list(im.resize((16, 9)).get_flattened_data()) if hasattr(im, 'get_flattened_data') else list(im.resize((16, 9)).getdata()); azul = sum(1 for r, g, b in px if b > r + 20)
            pr.append(('la portada con el tema Oceano (azulada: %d de 144)' % azul, azul > 60))
        else: pr.append(('la portada dibujada', False))
    mal = 0
    for t2, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t2); mal += not ok
    print('[pres 636] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
