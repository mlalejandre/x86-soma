#!/usr/bin/env python3
"""SOMA_611_CORTAFUEGOS: en QEMU (red de usuario, con puertos del anfitrion reenviados al 80 y al 81 de SOMA).
  - Por defecto el servidor web de SOMA contesta a la red local (QEMU llega desde 10.0.2.2: es la red local).
  - «web nadie»: no contesta; «web local»: vuelve. «cierra» corta todo lo que entra; «abre» lo deja como estaba.
  - Un puerto cerrado (81): con sigilo no se contesta (ni RST: la conexion se queda colgada); sin sigilo, RST al momento.
  - La orden ensena las conexiones y lo bloqueado; Red local > Conexiones lo ensena en pantalla (captura).
    make ARCH=x86_64 && python3 tests/prueba_cortafuegos_611.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def libre():
    s = socket.socket(); s.bind(('127.0.0.1', 0)); p = s.getsockname()[1]; s.close(); return p
def web(p, t=4.0):
    """bytes que contesta el servidor (b'' si nada en t s)"""
    try:
        s = socket.create_connection(('127.0.0.1', p), timeout=t)
        s.sendall(b'GET /proc/version HTTP/1.0\r\nHost: soma\r\n\r\n'); s.settimeout(t)
        d = b''
        try:
            while True:
                k = s.recv(4096)
                if not k: break
                d += k
        except socket.timeout: pass
        s.close(); return d
    except OSError: return b''
def cerrado(p, t=6.0):
    """segundos hasta que el puerto cerrado corta la conexion (t si no la corta)"""
    t0 = time.time()
    try:
        s = socket.create_connection(('127.0.0.1', p), timeout=t); s.settimeout(t)
        try: s.recv(10)
        except socket.timeout: return t
        except OSError: pass
        s.close()
    except OSError: pass
    return time.time() - t0

def main():
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    pw, pc = libre(), libre()
    pasos = ['P1', 'P2', 'P3', 'P4', 'P5', 'P6']
    ordenes = ['@9000', 'echo P1', '@9000', 'cortafuegos web nadie', 'echo P2', '@9000', 'cortafuegos web local', 'cortafuegos cierra', 'echo P3', '@9000',
               'cortafuegos abre', 'echo P4', '@14000', 'cortafuegos sigilo no', 'echo P5', '@9000', 'cortafuegos', 'red mapa', '@3000', 'echo P6', '@6000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-nic', f'user,model=e1000,hostfwd=tcp:127.0.0.1:{pw}-:80,hostfwd=tcp:127.0.0.1:{pc}-:81',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def espera(t):
        for _ in range(400):
            if '\n' + t + '\n' in leer(): return True
            time.sleep(0.5)
        return False
    def m(o, e=0.6):
        k = socket.socket(socket.AF_UNIX); k.connect(mon); time.sleep(0.1); k.send((o + '\n').encode()); time.sleep(e); k.close()
    r = {}
    try:
        espera('P1'); time.sleep(1); r['def'] = web(pw); r['c_sig'] = cerrado(pc)
        espera('P2'); time.sleep(1); r['nadie'] = web(pw)
        espera('P3'); time.sleep(1); r['cerrado'] = web(pw)
        espera('P4'); time.sleep(1); r['abre'] = web(pw)
        espera('P5'); time.sleep(1); r['c_nosig'] = cerrado(pc)
        espera('P6'); time.sleep(1); m('sendkey c', 2.0); m(f'screendump {d}/r.ppm', 1.5)
        for _ in range(120):
            s = leer()
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
            time.sleep(0.5)
        s = leer()
    finally:
        q.terminate()
    print({k: (len(v) if isinstance(v, bytes) else round(v, 1)) for k, v in r.items()})
    ck(b'200' in r['def'][:20] or b'HTTP/1' in r['def'][:10], 'por defecto, la red local llega al servidor web')
    ck(r['c_sig'] >= 5.0, 'puerto cerrado con sigilo: sin respuesta (%.1f s)' % r['c_sig'])
    ck(r['nadie'] == b'', 'web nadie: no contesta')
    ck(r['cerrado'] == b'', 'cierra: no entra nada')
    ck(b'HTTP/1' in r['abre'][:10], 'abre: vuelve a contestar')
    ck(r['c_nosig'] < 3.0, 'sin sigilo, el puerto cerrado corta al momento (%.1f s)' % r['c_nosig'])
    est = s.split('[CMD] cortafuegos\n')[-1].split('[CMD-FIN]')[0]
    print(est.strip()[:600])
    m1 = re.search(r'web \(puerto 80\): solo la red local\s+\(bloqueados (\d+)\)', est)
    ck(m1 is not None and int(m1.group(1)) >= 2, 'la orden dice la regla y lo bloqueado')
    ck('escuchando  local 80' in est, 'y ensena el servidor escuchando')
    from PIL import Image
    if os.path.exists(f'{d}/r.ppm'):
        im = Image.open(f'{d}/r.ppm').convert('RGB'); im.save('/tmp/cortafuegos_611.png')
        W, H = im.size; px = im.load()
        verde = sum(1 for y in range(0, H, 2) for x in range(0, W, 2) if abs(px[x, y][0] - 0x34) < 8 and abs(px[x, y][1] - 0xD3) < 8 and abs(px[x, y][2] - 0x99) < 8)
        ck(verde > 400, 'Red local > Conexiones ensena el cortafuegos (%d)' % verde)
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_cortafuegos_611:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
