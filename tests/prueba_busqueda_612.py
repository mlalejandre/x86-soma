#!/usr/bin/env python3
"""SOMA_612_BUSQUEDA: la busqueda global, en QEMU con un pendrive de SOMA de verdad (Mi unidad con texto, Markdown, un DOCX, un
XLSX, una imagen y la Papelera). El indice se hace solo en segundo plano; `buscar` encuentra por el contenido (tambien dentro del
DOCX y del XLSX, leidos en el servicio aislado), sin distinguir tildes ni mayusculas, por el nombre del archivo, con varias
palabras a la vez (todas), y no mira la Papelera. En el orbe, lo que se escribe trae los archivos (captura).
    make ARCH=x86_64 && python3 tests/prueba_busqueda_612.py"""
import io, os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools')); sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def main():
    import docx, openpyxl
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pendrive.img'); raw = d + '/s.txt'; mon = d + '/m.sock'
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    doc = docx.Document(); doc.add_paragraph('Informe sobre el murciélago de herradura en la cueva.'); bd = io.BytesIO(); doc.save(bd)
    wb = openpyxl.Workbook(); wb.active['A1'] = 'Fruta'; wb.active['A2'] = 'Berenjena asada'; bx = io.BytesIO(); wb.save(bx)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Documentos/Casa'); u.mkdirs('/Proyectos'); u.mkdirs('/Papelera')
        u.escribir('/Documentos/Casa/presupuesto.txt', 'El presupuesto de la reforma de la cocina: azulejos y encimera.\n'.encode())
        u.escribir('/Proyectos/notas.md', '# Ideas\nPlantar una zarzamora junto a la valla. La Canción del verano.\n'.encode())
        u.escribir('/Documentos/informe.docx', bd.getvalue())
        u.escribir('/Documentos/compra.xlsx', bx.getvalue())
        u.escribir('/Documentos/foto_zarzamora.jpg', b'\xff\xd8' + b'x' * 3000)
        u.escribir('/Papelera/viejo.txt', b'una zarzamora en la papelera y otra cosa: dromedario\n')
        u.cierra()
    ordenes = ['@40000', 'buscar estado', 'buscar zarzamora', 'buscar cancion', 'buscar MURCIELAGO', 'buscar berenjena',
               'buscar reforma cocina', 'buscar reforma valla', 'buscar dromedario', 'buscar presupuesto', 'echo ORBE', '@12000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.4):
        k = socket.socket(socket.AF_UNIX); k.connect(mon); time.sleep(0.1); k.send((o + '\n').encode()); time.sleep(e); k.close()
    try:
        for _ in range(600):
            if '\nORBE\n' in leer(): break
            time.sleep(0.5)
        time.sleep(1)
        m('sendkey meta_l', 1.5)
        for c in 'zarzamora': m('sendkey ' + c, 0.15)
        time.sleep(2); m(f'screendump {d}/orbe.ppm', 1.5); m('sendkey esc', 0.5)
        for _ in range(120):
            s = leer()
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
            time.sleep(0.5)
        s = leer()
    finally:
        q.terminate()
    est = bloque(s, 'buscar estado'); print(est.strip())
    r = {k: bloque(s, 'buscar ' + k) for k in ('zarzamora', 'cancion', 'MURCIELAGO', 'berenjena', 'reforma cocina', 'reforma valla', 'dromedario', 'presupuesto')}
    print(r['zarzamora'].strip()[:400])
    m1 = re.search(r'indice: (\d+) documentos', est)
    ck(m1 is not None and int(m1.group(1)) >= 5, 'el indice se hizo solo (%s)' % (m1.group(1) if m1 else '?'))
    ck('/usuario/Proyectos/notas.md' in r['zarzamora'] and 'foto_zarzamora.jpg' in r['zarzamora'], 'por el contenido y por el nombre')
    ck('Plantar una zarzamora' in r['zarzamora'], 'con el trozo donde sale')
    ck('Papelera' not in r['zarzamora'] and 'nada' in r['dromedario'], 'la Papelera no se mira')
    ck('notas.md' in r['cancion'], 'sin tildes ni mayusculas ("cancion" encuentra "Canción")')
    ck('informe.docx' in r['MURCIELAGO'], 'dentro de un DOCX (leido aislado)')
    ck('compra.xlsx' in r['berenjena'], 'dentro de un XLSX (leido aislado)')
    ck('presupuesto.txt' in r['reforma cocina'] and 'nada' in r['reforma valla'], 'varias palabras: todas')
    ck('presupuesto.txt' in r['presupuesto'], 'el nombre del archivo cuenta')
    if os.path.exists(f'{d}/orbe.ppm'):
        from PIL import Image
        Image.open(f'{d}/orbe.ppm').save('/tmp/busqueda_612.png')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_busqueda_612:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
