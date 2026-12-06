#!/usr/bin/env python3
"""Banco de pruebas del navegador de SOMA: sirve www/ y apunta en informes.log lo que las paginas mandan a /informe?..."""
import http.server, socketserver, urllib.parse, time, os, sys
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'www')
LOG = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'informes.log')   # SOMA_523_NAVEGADOR
class H(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k): super().__init__(*a, directory=RAIZ, **k)
    def log_message(self, f, *a):
        with open(LOG + '.acceso', 'a') as o: o.write('%.3f %s\n' % (time.time(), f % a))
    def _informe(self, cuerpo=''):
        q = urllib.parse.urlsplit(self.path).query
        with open(LOG, 'a') as o: o.write('%.3f %s %s\n' % (time.time(), urllib.parse.unquote_plus(q), urllib.parse.unquote_plus(cuerpo)))
        self.send_response(200); self.send_header('Content-Type', 'text/plain'); self.send_header('Content-Length', '2'); self.end_headers(); self.wfile.write(b'ok')
    def do_GET(self):
        if self.path.startswith('/informe'): return self._informe()
        if self.path.startswith('/lento'):
            time.sleep(2); self.send_response(200); self.send_header('Content-Type','text/plain'); self.send_header('Content-Length','5'); self.end_headers(); self.wfile.write(b'lento'); return
        return super().do_GET()
    def do_POST(self):
        n = int(self.headers.get('Content-Length') or 0); b = self.rfile.read(n).decode('utf-8', 'replace')
        if self.path.startswith('/informe'): return self._informe(b)
        self.send_response(404); self.end_headers()
class S(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True; allow_reuse_address = True
S(('0.0.0.0', int(sys.argv[1]) if len(sys.argv) > 1 else 8000), H).serve_forever()
