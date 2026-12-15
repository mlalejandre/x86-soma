#!/usr/bin/env python3
"""SOMA_824_CLAVES: guardar y rellenar contrasenas, de punta a punta, con un sitio de la red (un servidor en el anfitrion). En QEMU,
'navegador claves <url>': la pagina envia un formulario con usuario y contrasena, sale la burbuja, se guarda, se vuelve a la
pagina y se mira que la rellena; enviar la misma no la vuelve a ofrecer; la pagina de contrasenas no ensena la contrasena.

    make ARCH=x86_64 && python3 tests/prueba_claves_824.py
"""
import http.server, os, re, socketserver, subprocess, sys, tempfile, threading

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
PUERTO = 18824
PAGINA = (b"<!DOCTYPE html><title>Entrar</title><form method=post action=/entrar><input name=u><input name=p type=password>"
          b"<button>Entrar</button></form><script>setInterval(function(){var f=document.forms[0];"
          b"if(f.p.value&&document.title.indexOf('lleno')<0)document.title='lleno:'+f.u.value+':'+f.p.value},100)</script>")
ENVIOS = []


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _pagina(self):
        self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8'); self.send_header('Content-Length', str(len(PAGINA))); self.end_headers()
        self.wfile.write(PAGINA)

    def do_GET(self):
        self._pagina()

    def do_POST(self):
        n = int(self.headers.get('Content-Length', '0')); ENVIOS.append(self.rfile.read(n)); self._pagina()


def main():
    if not os.path.exists(ISO):
        print('falta', ISO, '(make ARCH=x86_64)')
        return 2
    socketserver.TCPServer.allow_reuse_address = True
    srv = socketserver.ThreadingTCPServer(('0.0.0.0', PUERTO), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory() as d:
        serie = os.path.join(d, 'serie.txt')
        a = ['qemu-system-x86_64', '-machine', 'pc', '-m', '2G', '-smp', '2', '-cdrom', ISO,
             '-netdev', 'user,id=n0', '-device', 'virtio-net-pci,netdev=n0',
             '-fw_cfg', f'name=opt/soma/cmds,string=@8000;navegador claves http://10.0.2.2:{PUERTO}/',
             '-serial', f'file:{serie}', '-display', 'none', '-no-reboot']
        p = subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        t = ''
        try:
            for _ in range(240):
                try:
                    p.wait(timeout=1)
                except subprocess.TimeoutExpired:
                    pass
                t = open(serie, errors='replace').read() if os.path.exists(serie) else ''
                if 'navegador claves:' in t:
                    break
        finally:
            p.kill()
    srv.shutdown()
    linea = re.search(r'navegador claves: (.*)', t)
    print('QEMU:', linea.group(1) if linea else '(sin resultado)')
    for l in re.findall(r'\[824\][^\n]*', t):
        print(' ', l)
    fallos = 0 if linea and linea.group(1).startswith('BIEN') else 1
    if not ENVIOS or b'u=ana&p=x1' not in ENVIOS[0]:
        print('FALLO: el primer formulario no llego como se esperaba:', ENVIOS[:1]); fallos += 1
    print('prueba_claves_824:', 'BIEN' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
