#!/usr/bin/env python3
"""SOMA_762_MOTOR_ARCHIVOS: copiar una carpeta en Archivos, en QEMU con un pendrive de SOMA de verdad (Mi unidad, exFAT).
Dos ventanas: Mi unidad y Mi unidad/Destino (que ya tiene Fuente/a.txt). Se copia la carpeta Fuente (un archivo de 24 MiB, una
subcarpeta y a.txt) con Ctrl+C y se pega con Ctrl+V en Destino: sale la pregunta de a.txt, Intro = conservar los dos, y la copia
acaba sola. Con el equipo apagado se mira el pendrive desde fuera. Deja las capturas en la carpeta que se le pase (o en una
temporal) para mirarlas.
    make ARCH=x86_64 && python3 tests/prueba_archivos_762.py [carpeta_capturas]"""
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

GRANDE = bytes((k * 7) & 255 for k in range(256)) * (24 * 1024 * 1024 // 256)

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
        u.mkdirs('/Fuente/Sub'); u.mkdirs('/Destino/Fuente')
        u.escribir('/Fuente/a.txt', b'nueva\n'); u.escribir('/Fuente/Sub/b.txt', b'b\n'); u.escribir('/Fuente/grande.bin', GRANDE)
        u.escribir('/Destino/Fuente/a.txt', b'vieja\n')
    ordenes = ['@9000', 'echo LISTO', 'archivos /usuario', '@25000', 'archivos /usuario/Destino', 'echo DOS', '@20000', 'uptime']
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
    try:
        ck(espera('LISTO'), 'arranca'); time.sleep(8)
        for _ in range(5): m('sendkey down', 0.6)                     # Audio, Descargas, Destino, Documentos, Fuente
        foto('1_fuente'); m('sendkey ctrl-c', 1.0)
        ck(espera('DOS'), 'la segunda ventana'); time.sleep(6)
        m('sendkey ctrl-v', 0.2); time.sleep(1.5); p = foto('2_pregunta')
        m('sendkey ret', 0.2); time.sleep(8); foto('3_hecho')
        espera('[CMD] uptime', 200); time.sleep(2)          # ojo: 'FIN' tambien esta en [CMD-FIN]
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    try:
        from PIL import Image
        im = Image.open(p).convert('RGB'); W, H = im.size; px = im.load()
        naranja = sum(1 for y in range(0, H, 2) for x in range(0, W, 2) if abs(px[x, y][0] - 0xB4) < 10 and abs(px[x, y][1] - 0x53) < 10 and px[x, y][2] < 30)
        ck(naranja > 200, 'sale la pregunta (el boton Reemplazar: %d puntos)' % naranja)
    except ImportError:
        print('  (sin PIL: no miro las capturas)')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        def lee(r):
            try: return u.leer(r)
            except sd.ErrorDisco: return None
        ck(lee('/Destino/Fuente/grande.bin') == GRANDE, 'el archivo grande, entero e igual')
        ck(lee('/Destino/Fuente/a.txt') == b'vieja\n' and lee('/Destino/Fuente/a (copia).txt') == b'nueva\n', 'conservar los dos: a.txt y a (copia).txt')
        ck(lee('/Destino/Fuente/Sub/b.txt') == b'b\n', 'la subcarpeta')
        ck(lee('/Fuente/grande.bin') == GRANDE and lee('/Fuente/a.txt') == b'nueva\n', 'el original sigue (copiar, no mover)')
        ck(not [n for n, _d, _t in u.listar('/Destino/Fuente') if n.endswith('.soma-tmp')], 'sin temporales')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_archivos_762:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
