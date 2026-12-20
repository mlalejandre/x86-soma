#!/usr/bin/env python3
"""SOMA_909_BARRA_GRUPOS: en QEMU, tres Terminales y una Calculadora: la barra las junta en dos fichas («Terminal» x3 y
«Calculadora»); con el raton quieto sobre la de las Terminales sale la vista previa con tres tarjetas (al menos una con
miniatura); un clic en la ficha del grupo ya delante pasa a la siguiente Terminal; y 'escritorio agrupar off' vuelve a una ficha por
ventana. Deja las capturas en la carpeta que se le pase.
    make ARCH=x86_64 && python3 tests/prueba_barra_909.py [carpeta_capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'soma.iso')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); disk = os.path.join(d, 'hdd.img')
    open(disk, 'wb').truncate(64 << 20)
    ordenes = ['@9000', 'terminal', 'terminal', 'terminal', 'calculadora', '@4000', 'escritorio ventanas', 'echo PRIMERA',
               '@30000', 'escritorio ventanas', 'echo SEGUNDA', '@15000', 'escritorio ventanas', 'echo TERCERA',
               '@15000', 'escritorio ventanas', 'echo CUARTA', '@12000', 'escritorio agrupar off', 'escritorio ventanas', 'echo QUINTA']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-no-reboot', '-cdrom', ISO,
                          '-fw_cfg', 'name=opt/soma/sin_asistente,string=1', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes),
                          '-drive', f'file={disk},format=raw,if=virtio', '-vga', 'std', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-serial', f'file:{raw}'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=500):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def foto(n): m(f'screendump {fotos}/{n}.ppm', 1.0)
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = min(100, x); dy = min(100, y); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    try:
        ok = espera('PRIMERA')
        ck(ok, 'el escritorio arranca y abre las ventanas')
        t = leer()
        b1 = t[t.rfind('Barra:', 0, t.find('PRIMERA')):t.find('PRIMERA')]
        print(b1)
        g = re.search(r'ficha Terminal x3 \((\d+),(\d+) (\d+)x(\d+)\)', b1)
        ck(g is not None, 'las tres Terminales van en una ficha («Terminal x3»)')
        ck(re.search(r'ficha Calculadora \(', b1) is not None and 'Barra: 2 fichas' in b1, 'y la Calculadora en la suya: dos fichas')
        ck(b1.count('ficha Terminal') == 1, 'ninguna Terminal suelta')
        foto('1_barra')
        if g:
            x, y, w, h = map(int, g.groups())
            ir(x + w // 2, y + h // 2)                       # el raton quieto sobre la ficha
            time.sleep(3)
            foto('2_vista_previa')
        ok = espera('SEGUNDA')
        t = leer(); i = t.find('SEGUNDA'); b2 = t[t.rfind('Barra:', 0, i):i]
        print(b2)
        v = re.search(r'vista previa: abierta sobre Terminal, (\d+) tarjetas \((\d+) con miniatura\)', b2)
        ck(v is not None and v.group(1) == '3', 'con el raton quieto sobre la ficha sale la vista previa con tres tarjetas')
        ck(v is not None and int(v.group(2)) >= 1, 'y al menos una con su miniatura')
        def clic_ficha():
            ir(x + w // 2, y + h // 2); time.sleep(0.3); m('mouse_button 1', 0.15); m('mouse_button 0', 1.5)
            ir(x + w // 2, y + 400); time.sleep(1)                # el raton fuera: la vista previa no queda abierta
        if g: clic_ficha()                                  # 1: la Calculadora estaba delante: la Terminal mas reciente
        ok = espera('TERCERA')
        t = leer(); b3 = t[t.find('SEGUNDA'):t.find('TERCERA')]
        a1 = re.search(r'#(\d+)  Terminal[^\n]*activa', b3)
        ck(a1 is not None, 'un clic en el grupo pone delante una Terminal')
        ck('vista previa: cerrada' in b3, 'al salir el raton, la vista previa se cierra')
        foto('3_tras_clic')
        if g: clic_ficha()                                  # 2: el grupo ya delante: la siguiente
        ok = espera('CUARTA')
        t = leer(); b4 = t[t.find('TERCERA'):t.find('CUARTA')]
        a2 = re.search(r'#(\d+)  Terminal[^\n]*activa', b4)
        ck(a1 is not None and a2 is not None and a1.group(1) != a2.group(1), 'otro clic con el grupo delante pasa a la siguiente Terminal (%s -> %s)' % (a1 and a1.group(1), a2 and a2.group(1)))
        ok = espera('QUINTA')
        t = leer(); i = t.find('QUINTA'); b5 = t[t.rfind('Barra:', 0, i):i]
        ck('Barra: 4 fichas' in b5 and b5.count('ficha Terminal') == 3, "con 'escritorio agrupar off', una ficha por ventana")
        ck(not any(p in t for p in ('KERNEL PANIC', 'Triple fault', 'WATCHDOG', '[ESCRITORIO] tras el fallo')), 'sin fallos del sistema')
    finally:
        q.kill()
    print('%s  barra con grupos (909): %d fallos; capturas en %s' % ('ok ' if not fallos else 'MAL', fallos, fotos))
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
