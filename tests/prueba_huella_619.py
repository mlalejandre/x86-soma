#!/usr/bin/env python3
"""SOMA_619_HUELLA: en QEMU, sin lector la orden huella lo dice; con un lector de mentira con el identificador del T480s
(06cb:009a, tests/huella_falsa.py) lo reconoce, dice que le falta y no le manda ninguna orden propia; la pantalla de bloqueo no
ofrece el dedo (no hay controlador) y la contrasena sigue funcionando igual.
    make ARCH=x86_64 && python3 tests/prueba_huella_619.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from huella_falsa import Huella
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''
TECLAS = {c: c for c in 'abcdefghijklmnopqrstuvwxyz0123456789'}
def corre(extra, ordenes, guion=None):
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x'] + extra +
                         ['-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot',
                          '-monitor', f'unix:{mon},server,nowait'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.15):
        k = socket.socket(socket.AF_UNIX); k.connect(mon); time.sleep(0.05); k.send((o + '\n').encode()); time.sleep(e); k.close()
    def escribe(t):
        for c in t: m('sendkey ' + TECLAS[c])
        m('sendkey ret', 1.5)
    def espera(t):
        for _ in range(400):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    try:
        if guion: guion(escribe, espera)
        for _ in range(600):
            time.sleep(0.5)
            t = leer()
            if '[CMD] uptime' in t and '[CMD-FIN]' in t.split('[CMD] uptime')[-1]: break
    finally:
        q.terminate()
    return leer()
def main():
    s = corre([], ['@8000', 'huella', 'uptime'])
    h = bloque(s, 'huella'); print(h.strip())
    ck('No hay lector de huellas' in h, 'sin lector, lo dice')
    f = Huella(); puerto = f.escucha()
    def guion(escribe, espera):              # contrasena nueva, bloquear, una mala y la buena: con el lector, todo igual que sin el
        espera('[CMD] bloqueo contrasena'); time.sleep(3); escribe('clave1234'); escribe('clave1234')
        espera('[CMD] echo BLOQUEA'); time.sleep(3); escribe('mala9999')
        espera('contrasena incorrecta'); time.sleep(1); escribe('clave1234')
    s = corre(['-chardev', f'socket,id=hu,host=127.0.0.1,port={puerto}', '-device', 'usb-redir,chardev=hu,bus=x.0'],
              ['@9000', 'huella', 'bloqueo contrasena', '@20000', 'bloqueo', 'echo BLOQUEA', '@25000', 'bloqueo estado', 'huella', 'uptime'], guion)
    h = bloque(s, 'huella'); print(h.strip())
    ck('Synaptics (Validity) Prometheus (06cb:009a): detectado' in h and 'firmware propietario' in h, 'lo reconoce y dice lo que falta')
    ck('T480s' in h, 'dice en que equipos va')
    ck('tras encender hay que escribir la contrase' in h, 'la pantalla de bloqueo no lo ofrece tras arrancar')
    ck('[BLOQUEO] contrasena incorrecta' in s and 'puesta' in bloque(s, 'bloqueo estado'), 'la contrasena se pone, una mala se rechaza')
    h2 = bloque(s, 'huella', 2); print(h2.strip().splitlines()[-1] if h2.strip() else '')
    ck('se puede usar el dedo' in h2, 'tras la contrasena buena, la politica ya dejaria el dedo (si hubiera controlador)')
    ck('desbloqueado con la huella' not in s, 'sin controlador, nunca se desbloquea con la huella')
    ck(not f.pedidos, 'no se le manda ninguna orden propia (%r)' % f.pedidos[:3])
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_huella_619:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
