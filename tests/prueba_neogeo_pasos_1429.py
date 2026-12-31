#!/usr/bin/env python3
"""SOMA_1429_NEOGEO_ORDENES: el depurador del estudio con el emulador en su proceso aparte (ring 3), en SOMA arrancado en QEMU: pararse en una linea, ir paso
a paso (linea, entrar, salir, instruccion), seguir y vigilar una variable, todo con megadrive neogeo depura.
    python3 tests/prueba_neogeo_pasos_1429.py       (VER=1: ensena la salida; FOTO=carpeta: guarda una captura)"""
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
    L = open(os.path.join(RAIZ, 'src/apps/neo_motor/motor/juego.ns'), encoding='utf-8').read().split('\n').index('        _pasa_cuadro(a)') + 1
    D = 'megadrive neogeo depura'; P = [D + ' paso entra', D + ' paso sale', D + ' paso'] + [D + ' paso instruccion'] * 3 + [D + ' sigue']
    o = ['@9000', 'megadrive neogeo nuevo Salto plataformas', 'megadrive neogeo estudio Salto', '@4000', D + ' juega', '@12000', 'echo TITULO', '@9000', D + ' lee cuadros', D + ' para motor/juego.ns:%d' % L, '@3000', 'echo UNO', D]
    for i, p in enumerate(P): o += [p, '@1500', 'echo P%d' % i, D]
    o += [D + ' para motor/juego.ns:%d' % L, D + ' sigue', '@3000', 'echo LIBRE', D, D + ' vigila cuadros', '@2500', 'echo VIGILA', D, D + ' sigue', '@1500', 'echo VIGILA2', D, D + ' vigila', D + ' sigue', '@3000', 'echo FINAL', D, 'megadrive', 'echo FIN']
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
            espera('[CMD] echo TITULO', 300); orden('sendkey ret 300'); espera('[CMD] echo P2', 200); f = d + '/p.ppm'; orden('screendump ' + f); time.sleep(2)
            if os.environ.get('FOTO') and os.path.exists(f): shutil.copy(f, os.path.join(os.environ['FOTO'], '1429_pasos.ppm'))
            espera('[CMD] echo FIN', 200); time.sleep(1)
        finally:
            q.kill(); q.wait()
        s = leer()
    if os.environ.get('VER'): print(s[s.find('[CMD] megadrive neogeo estudio'):][:20000])
    def tras(m):                                                        # lo que dice la orden de despues de ese echo
        i = s.find('[CMD] echo %s\n' % m); j = s.find('[CMD] ' + D, i); k = s.find('[CMD]', j + 6) if j >= 0 else -1; return s[j:k] if i >= 0 and j >= 0 else ''
    def lee(m):
        t = tras(m); g = lambda e: (re.search(e, t) or [None, ''])[1]
        return dict(t=t, n=int(g(r'Parado \((\d+)\)') or 0), sitio=g(r'sitio: (\S+)'), fun=g(r'  en (\S+)'), cua=int(g(r'cuadro (\d+)') or -1), ins=int(g(r'instrucción (\d+) del cuadro') or -1), sp=int(g(r'A7=([0-9A-F]+)') or '0', 16))
    v = re.search(r'cuadros = (\d+)', s); ck(v and int(v[1]) > 0, 'lee una variable con el juego en marcha: %s' % (v and v[0]))
    a = lee('UNO'); ck(a['sitio'] == 'motor/juego.ns:%d' % L and a['fun'] == '_un_cuadro', 'parado en su linea: %s en %s' % (a['sitio'], a['fun']))
    b, c, e = lee('P0'), lee('P1'), lee('P2'); ck(b['n'] > a['n'] and b['fun'] == '_pasa_cuadro' and b['cua'] == a['cua'] and b['ins'] > a['ins'] and b['sp'] < a['sp'], 'entrar en la funcion: %s en %s, cuadro %d, instruccion %d -> %d' % (b['sitio'], b['fun'], b['cua'], a['ins'], b['ins']))
    ck(c['n'] > b['n'] and c['fun'] == '_un_cuadro' and c['cua'] == a['cua'] and c['sp'] == a['sp'], 'salir de ella: %s en %s' % (c['sitio'], c['fun']))
    ck(e['n'] > c['n'] and e['fun'] == '_un_cuadro' and e['sitio'] != c['sitio'] and e['sp'] == a['sp'] and e['ins'] > c['ins'], 'una linea sin entrar: %s, instruccion %d -> %d' % (e['sitio'], c['ins'], e['ins']))
    p = [lee('P%d' % i) for i in (3, 4, 5)]; ck(all(y['ins'] == x['ins'] + 1 and y['cua'] == x['cua'] for x, y in zip([e] + p, p)), 'instruccion a instruccion: %s' % [x['ins'] for x in [e] + p])
    f = lee('P6'); ck(f['sitio'] == a['sitio'] and f['n'] > p[-1]['n'], 'seguir, hasta la parada: %s, cuadro %d' % (f['sitio'], f['cua']))
    ck('En marcha' in tras('LIBRE'), 'sin la parada, sigue: %s' % tras('LIBRE')[-60:].strip())
    g, h = tras('VIGILA'), tras('VIGILA2'); x = re.search(r'cuadros: (\d+) -> (\d+)', g); y = re.search(r'cuadros: (\d+) -> (\d+)', h)
    ck(x and int(x[2]) == int(x[1]) + 1, 'para al cambiar la variable: %s' % (x and x[0])); ck(x and y and int(y[1]) == int(x[2]), 'y otra vez en el cuadro siguiente: %s' % (y and y[0]))
    ck('En marcha' in tras('FINAL'), 'y se deja de vigilar')
    print('prueba_neogeo_pasos_1429:', 'MAL' if fallos else 'todo bien')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
