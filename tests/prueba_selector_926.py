#!/usr/bin/env python3
"""SOMA_926_SELECTOR: el cuadro comun de abrir y guardar, en QEMU con un pendrive de SOMA de verdad (Mi unidad con carpetas y
archivos de varios tipos). En el Bloc de notas: Ctrl+O abre el cuadro en Documentos con las carpetas primero y solo los textos;
con un documento nuevo, Ctrl+S abre «Guardar como», se escribe «prueba» e Intro: se guarda /usuario/Documentos/prueba.txt (se
mira desde la terminal: «hola»). Deja las capturas.
    make ARCH=x86_64 && python3 tests/prueba_selector_926.py [carpeta_capturas]"""
import os, re, socket, subprocess, sys, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
import tempfile
fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
os.makedirs(fotos, exist_ok=True)
teclas = ['cmd:notas', 'ret', '@4', 'ctrl-o', '@2', 'foto:1_abrir', 'esc', '@1', 'cmd:hola', 'ctrl-s', '@2', 'foto:2_guardar', 'ctrl-a', 'cmd:prueba', 'ret', '@2', 'foto:3_guardado', 'ctrl-s', '@1']
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
d = tempfile.mkdtemp()
raw = d + '/s.txt'; mon = d + '/m.sock'; img = d + '/pen.img'
for f in (raw, mon):
    try: os.unlink(f)
    except FileNotFoundError: pass
open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
with open(img, 'r+b') as f:
    sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
    i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
    u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
    for c in ('/Documentos/Cartas', '/Documentos/Facturas 2024', '/Descargas', '/Imagenes', '/Musica', '/Escritorio'): u.mkdirs(c)
    u.escribir('/Documentos/notas.txt', b'hola\n' * 40)
    u.escribir('/Documentos/lista de la compra.txt', b'pan\nleche\n')
    u.escribir('/Documentos/informe.md', b'# Informe\n' * 300)
    u.escribir('/Documentos/presupuesto.docx', b'PK' + b'x' * 5000)
    u.escribir('/Documentos/foto playa.png', b'\x89PNG' + b'y' * 90000)
    u.escribir('/Documentos/Cartas/carta1.txt', b'Querida...\n')
    u.escribir('/Descargas/manual.pdf', b'%PDF' + b'z' * 300000)
ordenes = ['@9000', 'echo LISTO', '@75000', 'cat /usuario/Documentos/prueba.txt', 'echo CUENTA926']
q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                      '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,port=1,drive=u',
                      '-fw_cfg', 'name=opt/soma/sin_asistente,string=1',
                      '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                      '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
def m(o, e=0.4):
    s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
for _ in range(400):
    if os.path.exists(raw) and 'LISTO' in open(raw, errors='replace').read(): break
    time.sleep(0.5)
time.sleep(4)
k = 0
for t in teclas:
    if t.startswith('@'): time.sleep(float(t[1:])); continue
    if t.startswith('foto:'):
        m(f'screendump {fotos}/{t[5:]}.ppm', 1.0); continue
    if t.startswith('mouse:'):
        x, y = map(int, t[6:].split(','))
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = min(100, x); dy = min(100, y); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
        continue
    if t == 'clic': m('mouse_button 1', 0.15); m('mouse_button 0', 1.0); continue
    if t.startswith('cmd:'):
        for ch in t[4:]:
            m('sendkey ' + {' ': 'spc', '-': 'minus', '/': 'slash', '.': 'dot'}.get(ch, ch), 0.08)
        continue
    m('sendkey ' + t, 0.5)
fallos = 0
def ck(ok, dsc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), dsc)
for _ in range(240):
    if 'CUENTA926' in open(raw, errors='replace').read().split('echo CUENTA926')[-1] or open(raw, errors='replace').read().count('CUENTA926') >= 2: break
    time.sleep(0.5)
t = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, errors='replace').read())
i = t.find('cat /usuario/Documentos/prueba.txt')
ck(i >= 0 and 'hola' in t[i:i + 200], "guardado con el cuadro: /usuario/Documentos/prueba.txt dice «hola»")
try:
    from PIL import Image
    for n in ('1_abrir', '2_guardar', '3_guardado'):
        p = os.path.join(fotos, n + '.ppm')
        ck(os.path.exists(p), 'captura ' + n)
except ImportError:
    pass
q.kill()
print(('FALLO' if fallos else 'ok   ') + ' prueba_selector_926 (capturas en ' + fotos + ')')
sys.exit(1 if fallos else 0)
