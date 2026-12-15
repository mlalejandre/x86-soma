#!/usr/bin/env python3
"""SOMA_825_DESCARGAS: el boton y el panel de descargas, de punta a punta. Un servidor en el anfitrion sirve un .zip de 600 KB; en
QEMU, 'navegador descargas <url>' lo abre: sale el boton con el panel, la descarga acaba con su tamano y el panel se cierra solo.

    make ARCH=x86_64 && python3 tests/prueba_descargas_825.py
"""
import http.server, os, re, socketserver, subprocess, sys, tempfile, threading

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
PUERTO = 18825
DATOS = bytes((i * 7 + i // 300) & 255 for i in range(600 * 1024))


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        d = DATOS; rg = self.headers.get('Range'); a, b = 0, len(d) - 1
        if rg and rg.startswith('bytes='):
            x, _, y = rg[6:].partition('-'); a = int(x); b = int(y) if y else len(d) - 1; b = min(b, len(d) - 1)
            self.send_response(206); self.send_header('Content-Range', f'bytes {a}-{b}/{len(d)}')
        else:
            self.send_response(200)
        self.send_header('Content-Type', 'application/zip'); self.send_header('Content-Length', str(b - a + 1)); self.end_headers()
        self.wfile.write(d[a:b + 1])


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
             '-fw_cfg', f'name=opt/soma/cmds,string=@8000;navegador descargas http://10.0.2.2:{PUERTO}/prueba825.zip',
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
                if 'navegador descargas:' in t:
                    break
        finally:
            p.kill()
    srv.shutdown()
    linea = re.search(r'navegador descargas: (.*)', t)
    print('QEMU:', linea.group(1) if linea else '(sin resultado)')
    for l in re.findall(r'\[825\][^\n]*', t):
        print(' ', l)
    ok = bool(linea and linea.group(1).startswith('BIEN'))
    print('prueba_descargas_825:', 'BIEN' if ok else 'MAL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
