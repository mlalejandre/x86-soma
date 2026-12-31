#!/usr/bin/env python3
"""SOMA_1434_NEOGEO_DESMONTADO: en SOMA arrancado en QEMU, con cada cosa en su proceso aparte: un juego hecho en el estudio, desmontado por el
Deconstructor y abierto otra vez en el estudio. Se monta igual que el original, se juega, se va paso a paso por su ensamblador, y la segunda vez lo que no ha
cambiado sale del cartucho anterior.
    python3 tests/prueba_neogeo_desmontado_1434.py       (VER=1: ensena la salida; FOTO=carpeta: guarda una captura)"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
ISO = os.path.join(RAIZ, 'build/soma.iso')
fallos = 0

def ck(ok, d):
    global fallos
    print('  %-5s %s' % ('ok' if ok else 'FALLO', d)); fallos += not ok

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    D = 'megadrive neogeo depura'; C = '/usuario/deconstruidos/juego/'
    o = ['@9000', 'megadrive neogeo nuevo Salto plataformas', 'megadrive neogeo monta Salto', '@6000', 'megadrive deconstruye /usuario/neogeo/Salto/salida/juego.neo', '@%d' % (int(os.environ.get('ESPERA', '240')) * 1000), 'echo DECO', 'megadrive deconstructor',
         'megadrive neogeo estudio juego', '@4000', D + ' juega', '@15000', 'echo INFORME', 'cat ' + C + 'salida/informe.txt', 'echo PARA', D + ' paso', '@2500', 'echo P0', D]
    P = [D + ' paso instruccion', D + ' paso', D + ' paso sale']
    for i, p in enumerate(P): o += [p, '@2000', 'echo P%d' % (i + 1), D]
    o += [D + ' sigue', '@2000', 'echo LIBRE', D, D + ' juega', '@12000', 'echo INFORME2', 'cat ' + C + 'salida/informe.txt', 'echo FIN']
    with tempfile.TemporaryDirectory() as d:
        open(d + '/h.img', 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(d + '/h.img', 'r+b') as f: sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        raw, mon = d + '/s.txt', d + '/mon'
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={d}/h.img,format=raw', '-device', 'usb-storage,bus=x.0,drive=u', '-cdrom', ISO, '-boot', 'd',
             '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(o), '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def espera(t, n):
            for _ in range(n):
                if t in leer(): return
                time.sleep(1)
        def orden(*c):
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2)
            for x in c: s.send((x + '\n').encode()); time.sleep(0.4)
            s.close()
        try:
            espera('[CMD] echo LIBRE', 900); f = d + '/p.ppm'; orden('screendump ' + f); time.sleep(2)
            if os.environ.get('FOTO') and os.path.exists(f): shutil.copy(f, os.path.join(os.environ['FOTO'], '1434_desmontado.ppm'))
            espera('[CMD] echo FIN', 200); time.sleep(1)
        finally:
            q.kill(); q.wait()
        s = leer()
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive neogeo nuevo'):][:20000])
    def tras(m):                                                        # lo que dice la orden de despues de ese echo
        i = s.find('[CMD] echo %s\n' % m); j = s.find('[CMD] ' + D, i); k = s.find('[CMD]', j + 6) if j >= 0 else -1; return s[j:k] if i >= 0 and j >= 0 else ''
    def lee(m):
        t = tras(m); g = lambda e: (re.search(e, t) or [None, ''])[1]
        return dict(t=t, n=int(g(r'Parado \((\d+)\)') or 0), sitio=g(r'sitio: (\S+)'), fun=g(r'  en (\S+)'), cua=int(g(r'cuadro (\d+)') or -1), ins=int(g(r'instrucción (\d+) del cuadro') or -1), sp=int(g(r'A7=([0-9A-F]+)') or '0', 16))
    i = s.find('[CMD] megadrive deconstructor'); ck('ida y vuelta comprobada' in s[i:i + 600], 'desmontado: %s' % s[i + 29:i + 260].strip()[:160]); ck('es un juego desmontado' in s, 'se abre en el estudio')
    i, j = s.find('[CMD] echo INFORME\n'), s.find('[CMD] echo INFORME2\n'); a, b = s[i:i + 2500], s[j:j + 2500]
    ck(i > 0 and 'Es igual, byte a byte, que el original' in a and 'instrucciones del 68000' in a, 'se monta, y sale el mismo'); ck(j > 0 and 'se han aprovechado' in b and 'Es igual' not in b, 'la segunda vez aprovecha lo de antes')
    p = [lee('P%d' % i) for i in range(4)]; ck(p[0]['sitio'].startswith('codigo/p_0') and p[0]['fun'].startswith('L_'), 'parado en su ensamblador: %s en %s' % (p[0]['sitio'], p[0]['fun']))
    ck(p[1]['ins'] == p[0]['ins'] + 1 and p[1]['cua'] == p[0]['cua'], 'una instruccion: %d y %d, %s' % (p[0]['ins'], p[1]['ins'], p[1]['sitio'])); ck(p[2]['n'] > p[1]['n'] and p[2]['ins'] > p[1]['ins'] and p[2]['sitio'].startswith('codigo/'), 'una linea: %s, instruccion %d' % (p[2]['sitio'], p[2]['ins']))
    ck(p[3]['n'] > p[2]['n'] and p[3]['sp'] > p[2]['sp'], 'salir de la rutina: %s en %s' % (p[3]['sitio'], p[3]['fun'])); ck('En marcha' in tras('LIBRE'), 'y sigue')
    print('prueba_neogeo_desmontado_1434:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
