#!/usr/bin/env python3
"""SOMA_924_INSTANCIAS: en QEMU, abrir mas ventanas de una aplicacion desde los dos docks. Con dos Terminales abiertas: al pasar
el raton por su icono del dock de arriba sale la vista previa con sus dos tarjetas y, al final, «Nueva»; un clic en ella abre la
tercera. Con una Terminal delante, un clic en el lanzador de Terminal del dock de abajo abre la cuarta (antes solo la traia).
Se cuentan con 'escritorio ventanas' (la ficha «Terminal x4").
    make ARCH=x86_64 && python3 tests/prueba_instancias_924.py [carpeta_capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); hdd = os.path.join(d, 'h.img')
    open(hdd, 'wb').truncate(64 << 20)
    ordenes = ['@9000', 'terminal', 'terminal', '@3000', 'echo LISTO', '@40000', 'escritorio ventanas', 'echo CUENTA_HECHA']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-drive', f'file={hdd},format=raw,if=virtio', '-vga', 'std', '-fw_cfg', 'name=opt/soma/sin_asistente,string=1',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.4):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = min(100, x); dy = min(100, y); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    def clic(x, y, e=2.0): ir(x, y); time.sleep(0.5); m('mouse_button 1', 0.15); m('mouse_button 0', e)
    try:
        ck(espera('LISTO'), 'arranca con dos Terminales')
        time.sleep(3)
        # 1920x1080: el dock de arriba centrado (un icono: x 960); la vista previa debajo, con «Nueva» al final, a la derecha
        ir(960, 20); m('mouse_move 1 0', 1.5)
        m(f'screendump {fotos}/1_previa.ppm', 1)
        for _ in range(10): m('mouse_move 24 12', 0.05)          # bajando desde el icono hasta «Nueva» (960,20 -> 1200,140), sin salir
        time.sleep(0.5); m('mouse_button 1', 0.15); m('mouse_button 0', 2.0)
        m(f'screendump {fotos}/2_nueva.ppm', 1)
        clic(1824, 1046, 2.5)                                   # el lanzador de Terminal del dock de abajo (la Terminal ya delante)
        m(f'screendump {fotos}/3_dock.ppm', 1)
        ck(espera('CUENTA_HECHA\n', 120), "'escritorio ventanas'")
        t = leer()
        mm = re.findall(r'ficha Terminal x(\d+)', t)
        ck(mm and mm[-1] == '4', f"cuatro Terminales: dos al arrancar, una con «Nueva» y otra desde el dock de abajo ({mm[-1] if mm else 'ninguna'})")
    finally:
        q.kill()
    print(('FALLO' if fallos else 'ok   ') + f' prueba_instancias_924 (capturas en {fotos})')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
