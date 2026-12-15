#!/usr/bin/env python3
"""SOMA_823_SUBIR: subir un archivo desde una pagina de la red, de punta a punta. Un servidor en el anfitrion sirve un formulario
multipart; en QEMU, 'navegador subir <url>' hace clic en el campo, elige /tmp/sub823.txt en el selector y envia el formulario.
Comprueba que al servidor llega el archivo (nombre, tipo y contenido) y el otro campo. Tambien comprueba que el proceso del
navegador solo pudo leer ese archivo porque lo eligio la persona (la pagina es de la red).

    make ARCH=x86_64 && python3 tests/prueba_subir_823.py
"""
import http.server, os, re, socketserver, subprocess, sys, tempfile, threading

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
PUERTO = 18823
PAGINA = (b"<!DOCTYPE html><title>Sub823</title><body style='margin:0'><form method=post enctype=multipart/form-data action=/subir>"
          b"<input id=f name=archivo type=file style='display:block;margin:0;width:400px;height:30px' "
          b"onchange=\"document.title=this.files[0].name+':'+this.files[0].size\"><input name=nota value=hola></form></body>")
RECIBIDO = []


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8'); self.send_header('Content-Length', str(len(PAGINA))); self.end_headers()
        self.wfile.write(PAGINA)

    def do_POST(self):
        n = int(self.headers.get('Content-Length', '0'))
        RECIBIDO.append((self.headers.get('Content-Type', ''), self.rfile.read(n)))
        r = b"<!DOCTYPE html><title>Recibido</title><p>ok</p>"
        self.send_response(200); self.send_header('Content-Type', 'text/html'); self.send_header('Content-Length', str(len(r))); self.end_headers()
        self.wfile.write(r)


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
             '-fw_cfg', f'name=opt/soma/cmds,string=@8000;navegador subir http://10.0.2.2:{PUERTO}/',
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
                if 'navegador subir:' in t:
                    break
        finally:
            p.kill()
    srv.shutdown()
    fallos = 0
    linea = re.search(r'navegador subir: (.*)', t)
    print('QEMU:', linea.group(1) if linea else '(sin resultado)')
    for l in re.findall(r'\[823\][^\n]*', t):
        print(' ', l)
    if not linea or not linea.group(1).startswith('BIEN'):
        fallos += 1
    if not RECIBIDO:
        print('FALLO: al servidor no llego ningun formulario'); fallos += 1
    else:
        ct, cuerpo = RECIBIDO[-1]
        ok = ct.startswith('multipart/form-data') and b'filename="sub823.txt"' in cuerpo and b'Content-Type: text/plain' in cuerpo \
            and b'\r\n\r\nhola subida 823\r\n' in cuerpo and b'name="nota"\r\n\r\nhola\r\n' in cuerpo
        print('formulario recibido:', 'bien' if ok else 'MAL')
        if not ok:
            print(ct); print(cuerpo[:600]); fallos += 1
    print('prueba_subir_823:', 'BIEN' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
