#!/usr/bin/env python3
"""SOMA_871_NUCLEO_PROPIO: el navegador aislado con su propio nucleo, en QEMU con 4 nucleos.
Arranca SOMA con -smp 4 y un servidor HTTP con las paginas del banco web (tools/banco_web/www: hay que prepararlo antes con
sh tools/banco_web/prepara.sh; sin el, SE OMITE). Carga con 'webr3' la prueba de JavaScript (bench.html, tres veces: la primera con
memoria nueva) y dos paginas con estilos e imagenes (bootstrap.html, largo.html), y mira 'cpus' con el navegador en marcha.
Comprueba:
  - que el navegador arranca en un nucleo propio ("[USER] navegador: nucleo propio N") y 'cpus' lo cuenta;
  - que todas las cargas salen bien (WEBR3: OK) y la prueba de JavaScript informa las tres veces;
  - que ningun proceso cae por una excepcion de la CPU y el sistema sigue respondiendo.
Dice los tiempos de la prueba de JavaScript (en QEMU no se mide velocidad: sin aceleracion y con pocos nucleos de verdad).
    make ARCH=x86_64 && python3 tests/prueba_nucleo_propio_871.py [imagen.iso]"""
import http.server, os, re, socketserver, subprocess, sys, threading, time, urllib.parse
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
WWW = os.path.join(RAIZ, 'tools', 'banco_web', 'www')


def main():
    if not os.path.exists(ISO):
        print('prueba_nucleo_propio_871: falta', ISO); return 2
    if not os.path.exists(os.path.join(WWW, 'lib', 'bootstrap.css')):
        print('prueba_nucleo_propio_871: sin el banco web (sh tools/banco_web/prepara.sh): SE OMITE'); return 0
    informes = []

    class H(http.server.SimpleHTTPRequestHandler):
        def __init__(s, *a, **k): super().__init__(*a, directory=WWW, **k)
        def log_message(s, *a): pass
        def do_GET(s):
            if s.path.startswith('/informe'):
                informes.append(urllib.parse.unquote(s.path)); s.send_response(204); s.end_headers(); return
            return super().do_GET()

    class S(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True
    srv = S(('0.0.0.0', 0), H); puerto = srv.server_address[1]
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    u = 'http://10.0.2.2:%d/' % puerto
    ordenes = ['@9000'] + ['webr3 ' + u + 'bench.html'] * 3 + ['webr3 ' + u + 'bootstrap.html', 'webr3 ' + u + 'largo.html',
               'echo N871_A', 'cpus', 'uptime', 'echo N871_FIN']
    d = os.path.join(RAIZ, 'build', 'tests'); os.makedirs(d, exist_ok=True)
    log = os.path.join(d, 'prueba_nucleo_propio_871.log')
    if os.path.exists(log): os.remove(log)
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '2G', '-smp', '4', '-cdrom', ISO, '-boot', 'd',
                          '-netdev', 'user,id=n0', '-device', 'e1000,netdev=n0', '-smbios', 'type=1,serial=soma-auto',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + log,
                          '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t = ''
    try:
        fin = time.time() + 600
        while time.time() < fin and q.poll() is None:
            time.sleep(2)
            t = open(log, errors='replace').read() if os.path.exists(log) else ''
            if 'N871_FIN' in t:
                time.sleep(1); t = open(log, errors='replace').read(); break
    finally:
        q.kill(); q.wait(); srv.shutdown()
    fallos = []

    def ck(ok, txt):
        print(('  ok    ' if ok else '  FALLO ') + txt)
        if not ok: fallos.append(txt)
    m = re.search(r'\[USER\] navegador: nucleo propio (\d+)', t)
    ck(bool(m), 'el navegador corre en un nucleo propio' + (' (el %s)' % m.group(1) if m else ''))
    ck(t.count('WEBR3: OK') == 5, 'las 5 cargas salen bien (%d de 5)' % t.count('WEBR3: OK'))
    bench = [i for i in informes if 'prueba=bench' in i]
    ck(len(bench) == 3 and all('ok=1' in b for b in bench), 'la prueba de JavaScript informa las 3 veces (%d)' % len(bench))
    for b in bench:
        print('        ' + b.split('&', 1)[-1][:150])
    a = t[t.find('N871_A'):]
    ck('procesos con nucleo propio (navegador, video, IA, voz, js, python): 1' in a, "'cpus' cuenta el nucleo propio")
    ck('excepcion de CPU' not in t and 'PANIC' not in t, 'ningun proceso cae por una excepcion')
    ck(bool(re.search(r'\[CMD\] uptime', a)) and 'N871_FIN' in t, 'el sistema sigue respondiendo')
    print('prueba_nucleo_propio_871:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
