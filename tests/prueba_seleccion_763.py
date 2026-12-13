#!/usr/bin/env python3
"""SOMA_763_SELECCION_MULTIPLE: varios elementos a la vez en Archivos, en QEMU con un pendrive de SOMA de verdad (Mi unidad).
En Mi unidad/Fuente: Ctrl+A y Ctrl+C; en Mi unidad/Destino, Ctrl+V pega los cuatro (tres archivos y una carpeta). Luego, en
Destino, flecha abajo y dos veces Mayus+flecha abajo marcan tres; Supr y Intro los mandan a la Papelera. Con el equipo apagado se
mira el pendrive desde fuera. Deja las capturas en la carpeta que se le pase (o en una temporal).
    make ARCH=x86_64 && python3 tests/prueba_seleccion_763.py [carpeta_capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); img = os.path.join(d, 'pen.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Fuente/Sub'); u.mkdirs('/Destino')
        for n in 'abc': u.escribir(f'/Fuente/{n}.txt', (n * 10).encode())
        u.escribir('/Fuente/Sub/d.txt', b'd')
    ordenes = ['@9000', 'echo LISTO', 'archivos /usuario/Fuente', '@20000', 'archivos /usuario/Destino', 'echo DOS', '@30000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def foto(n):
        m(f'screendump {fotos}/{n}.ppm', 1.0)
        return os.path.join(fotos, n + '.ppm')
    def azules(p):                                        # filas de la lista con el fondo de seleccion (KC_SELBG)
        from PIL import Image
        im = Image.open(p).convert('RGB'); W, H = im.size; px = im.load()
        return sum(1 for y in range(0, H) if sum(1 for x in range(W // 2, W, 7) if abs(px[x, y][0] - 0x1A) < 8 and abs(px[x, y][1] - 0x35) < 8 and abs(px[x, y][2] - 0x58) < 8) > 20)
    try:
        ck(espera('LISTO'), 'arranca'); time.sleep(8)
        m('sendkey ctrl-a', 0.8); p1 = foto('1_todo')
        m('sendkey ctrl-c', 1.0)
        ck(espera('[CMD] echo DOS'), 'la segunda ventana'); time.sleep(6)
        m('sendkey ctrl-v', 0.5); time.sleep(5); foto('2_pegado')
        m('sendkey down', 0.6); m('sendkey shift-down', 0.6); m('sendkey shift-down', 0.8); p3 = foto('3_tres')
        m('sendkey delete', 0.8); foto('4_eliminar')
        m('sendkey ret', 2.0); foto('5_papelera')
        espera('[CMD] uptime', 200); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    try:
        a1, a3 = azules(p1), azules(p3)
        ck(a1 >= 4 * 20, 'Ctrl+A marca las cuatro filas (%d lineas azules)' % a1)
        ck(a1 and abs(a3 * 4 - a1 * 3) <= 12, 'Mayus+flecha: tres de las cuatro filas (%d lineas azules de %d)' % (a3, a1))
    except ImportError:
        print('  (sin PIL: no miro las capturas)')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        dest = sorted(n for n, _d, _t in u.listar('/Destino'))
        pap = sorted(n for n, _d, _t in u.listar('/Papelera')) if u.existe('/Papelera') else []
        fuente = sorted(n for n, _d, _t in u.listar('/Fuente'))
    print('  Destino:', dest, ' Papelera:', pap)
    ck(fuente == ['Sub', 'a.txt', 'b.txt', 'c.txt'], 'el original sigue entero (copiar, no mover)')
    ck(len(dest) == 1 and len([n for n in pap if not n.startswith('.')]) == 3, 'tres a la Papelera y uno se queda en Destino')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_seleccion_763:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
