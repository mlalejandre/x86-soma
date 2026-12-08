#!/usr/bin/env python3
"""SOMA_635_PRES_PPTX: PowerPoint en QEMU.
Un .pptx hecho por python-pptx (disenos de Office, 4:3: portada, titulo y cuerpo con niveles y notas, y una diapositiva con una
elipse con texto, una caja de texto, una foto y un grupo) se abre con "presenta abre" (se lee en ring 3), se dibuja, se exporta
a PowerPoint y se guarda. Un .pptx roto da un error y el sistema sigue. Fuera de QEMU: la foto sale guardada igual que estaba,
el dibujo tiene la foto roja y la elipse verde, python-pptx abre el PowerPoint de SOMA con sus textos y notas, y LibreOffice lo
convierte a PDF con sus 3 paginas.
    make ARCH=x86_64 && python3 tests/prueba_pres_635.py      (deja build/tests/pres_635_*)"""
import os, re, shutil, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]

def hace_pptx(ruta, foto):
    from pptx import Presentation
    from pptx.util import Pt, Inches
    from pptx.dml.color import RGBColor
    from pptx.enum.shapes import MSO_SHAPE
    p = Presentation()
    s = p.slides.add_slide(p.slide_layouts[0]); s.shapes.title.text = 'Informe anual'; s.placeholders[1].text = 'Departamento de pruebas'
    s = p.slides.add_slide(p.slide_layouts[1]); s.shapes.title.text = 'Puntos'
    tf = s.placeholders[1].text_frame; tf.text = 'Primero'
    q = tf.add_paragraph(); q.text = 'Detalle'; q.level = 1
    q = tf.add_paragraph(); q.text = 'Segundo'
    s.notes_slide.notes_text_frame.text = 'Nota del orador'
    s = p.slides.add_slide(p.slide_layouts[6])
    sh = s.shapes.add_shape(MSO_SHAPE.OVAL, Inches(1), Inches(1), Inches(2), Inches(2)); sh.fill.solid(); sh.fill.fore_color.rgb = RGBColor(0x11, 0x99, 0x33); sh.text = 'Circulo'
    tb = s.shapes.add_textbox(Inches(4), Inches(1), Inches(4), Inches(1)); tb.text_frame.text = 'Caja de texto'
    r = tb.text_frame.paragraphs[0].runs[0]; r.font.size = Pt(30); r.font.bold = True; r.font.color.rgb = RGBColor(0xAA, 0, 0)
    s.shapes.add_picture(foto, Inches(1), Inches(4), Inches(3), Inches(2))
    g = s.shapes.add_group_shape(); a = g.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(5), Inches(4), Inches(1), Inches(1)); a.fill.solid(); a.fill.fore_color.rgb = RGBColor(0, 0, 0xCC)
    p.save(ruta)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    from PIL import Image
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        foto, pptx, malo, hdd, raw = (os.path.join(d, n) for n in ('rojo.png', 'ajeno.pptx', 'malo.pptx', 'hdd.img', 'serie.txt'))
        Image.new('RGB', (320, 200), (200, 40, 40)).save(foto)
        hace_pptx(pptx, foto)
        b = bytearray(open(pptx, 'rb').read()); 
        for i in range(200, len(b), 97): b[i] ^= 0x5A
        open(malo, 'wb').write(bytes(b))
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/presentaciones'], check=True, stdout=subprocess.DEVNULL)
        for f in (pptx, malo): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/presentaciones/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'presenta abre /presentaciones/malo.pptx', 'echo TRAS_MALO', 'presenta abre /presentaciones/ajeno.pptx', 'presenta lista',
                'presenta png 3 /presentaciones/d3.png 960', 'presenta png 2 /presentaciones/d2.png 960',
                'presenta pptx /presentaciones/salida.pptx', 'presenta guarda /presentaciones/ajeno.pres', 'echo FIN_PRUEBA']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(400):
            time.sleep(1)
            if leer().count('FIN_PRUEBA') >= 2: break
        time.sleep(2); q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); open(os.path.join(RAIZ, 'build', 'tests', 'pres_635_serie.txt'), 'w').write(s)
        malo_sal = s.split('[CMD] presenta abre /presentaciones/malo.pptx')[-1].split('TRAS_MALO')[0] if 'TRAS_MALO' in s else ''
        print('  malo:', malo_sal.strip()[:200])
        pr.append(('un .pptx roto da un error (y el sistema sigue)', 'presenta: ' in malo_sal and 'TRAS_MALO' in s and '[PRESENTA] PowerPoint abierto: /presentaciones/malo' not in s))
        m = re.search(r'\[PRESENTA\] PowerPoint abierto: /presentaciones/ajeno.pptx \((\d+) diapositivas, (\d+) imagenes, (\d+) avisos\)', s)
        print('  ', m.group(0) if m else s[-800:])
        pr.append(('abre el PowerPoint: 3 diapositivas, 1 imagen, 0 avisos', bool(m) and m.groups() == ('3', '1', '0')))
        lst = s.split('[CMD] presenta lista')[-1][:600]; print(lst)
        pr.append(('la lista: 4:3, la portada y "Puntos"', '4:3' in lst and 'Informe anual' in lst and 'Puntos' in lst))
        def saca(src, dst):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', src, dst], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); return os.path.exists(dst)
        img = os.path.join(d, 'img.png')
        pr.append(('la foto, guardada al lado e igual', saca('/presentaciones/ajeno_imagenes/imagen1.png', img) and open(img, 'rb').read() == open(foto, 'rb').read()))
        d3 = os.path.join(d, 'd3.png')
        if saca('/presentaciones/d3.png', d3):
            im = Image.open(d3).convert('RGB'); im.save(os.path.join(RAIZ, 'build', 'tests', 'pres_635_d3.png'))
            rojo = im.getpixel((int(2.5 * 960 / 10), int(5 * 720 / 7.5))); verde = im.getpixel((int(2 * 960 / 10), int(2 * 720 / 7.5)))
            pr.append(('dibujada: la foto roja %s y la elipse verde %s' % (rojo, verde), rojo[0] > 150 and rojo[1] < 80 and verde[1] > 120 and verde[0] < 60))
        else: pr.append(('dibujada', False))
        d2 = os.path.join(d, 'd2.png')
        if saca('/presentaciones/d2.png', d2): Image.open(d2).save(os.path.join(RAIZ, 'build', 'tests', 'pres_635_d2.png'))
        sal = os.path.join(d, 'salida.pptx')
        if saca('/presentaciones/salida.pptx', sal):
            shutil.copy(sal, os.path.join(RAIZ, 'build', 'tests', 'pres_635_salida.pptx'))
            from pptx import Presentation
            P = Presentation(sal); textos = [sh.text_frame.text for sl in P.slides for sh in sl.shapes if sh.has_text_frame]
            notas = [sl.notes_slide.notes_text_frame.text for sl in P.slides if sl.has_notes_slide]
            print('  ', textos, notas)
            pr.append(('python-pptx abre el PowerPoint de SOMA (3 diapositivas, textos, notas)', len(P.slides) == 3 and 'Informe anual' in textos and 'Primero\nDetalle\nSegundo' in textos and 'Nota del orador' in notas))
            pics = sum(1 for sl in P.slides for sh in sl.shapes if sh.shape_type == 13)
            pr.append(('con la foto dentro', pics == 1))
            subprocess.run(['soffice', '--headless', '--convert-to', 'pdf', '--outdir', d, sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=180)
            pdf = os.path.join(d, 'salida.pdf')
            pag = subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout if os.path.exists(pdf) else ''
            pr.append(('LibreOffice lo convierte a PDF (3 paginas)', bool(re.search(r'Pages:\s+3', pag))))
            if os.path.exists(pdf):
                subprocess.run(['pdftoppm', '-r', '40', '-png', '-f', '3', '-l', '3', pdf, os.path.join(RAIZ, 'build', 'tests', 'pres_635_libreoffice')], stdout=subprocess.DEVNULL)
        else: pr.append(('exporta a PowerPoint', False))
    mal = 0
    for t2, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t2); mal += not ok
    print('[pres 635] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
