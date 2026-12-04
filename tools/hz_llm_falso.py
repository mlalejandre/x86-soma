#!/usr/bin/env python3
"""SOMA_478_HZ_SOMA: modelo falso (compatible con /v1/chat/completions, con y sin stream) para probar el estado de SOMA en QEMU.
Responde despacio: python3 tools/hz_llm_falso.py [puerto=18087] [segundos=6]. En SOMA: llm-config servidor 10.0.2.2:18087 y llm-config modelo falso."""
import json, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
ESPERA = float(sys.argv[2]) if len(sys.argv) > 2 else 6.0
class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): sys.stderr.write('[llm] ' + (a[0] % a[1:]) + '\n')
    def _json(self, obj, code=200):
        b = json.dumps(obj).encode(); self.send_response(code)
        self.send_header('Content-Type', 'application/json'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if self.path.startswith('/health'): return self._json({'status': 'ok'})
        if self.path.startswith('/v1/models'): return self._json({'data': [{'id': 'falso'}]})
        self._json({'error': 'no'}, 404)
    def do_POST(self):
        n = int(self.headers.get('Content-Length', '0')); body = self.rfile.read(n)
        try: req = json.loads(body)
        except Exception: req = {}
        texto = 'Hecho. Esta es una respuesta de prueba del modelo falso.'
        if req.get('stream'):
            self.send_response(200); self.send_header('Content-Type', 'text/event-stream'); self.send_header('Connection', 'close'); self.end_headers()
            time.sleep(ESPERA)
            for w in texto.split(' '):
                ch = {'choices': [{'index': 0, 'delta': {'content': w + ' '}, 'finish_reason': None}]}
                self.wfile.write(b'data: ' + json.dumps(ch).encode() + b'\n\n'); self.wfile.flush(); time.sleep(0.25)
            self.wfile.write(b'data: {"choices":[{"index":0,"delta":{},"finish_reason":"stop"}]}\n\ndata: [DONE]\n\n'); self.wfile.flush()
            self.close_connection = True
            return
        time.sleep(ESPERA)
        self._json({'id': 'x', 'object': 'chat.completion', 'model': 'falso',
                    'choices': [{'index': 0, 'message': {'role': 'assistant', 'content': texto}, 'finish_reason': 'stop'}],
                    'usage': {'prompt_tokens': 1, 'completion_tokens': 1, 'total_tokens': 2}})
ThreadingHTTPServer(('0.0.0.0', int(sys.argv[1]) if len(sys.argv) > 1 else 18087), H).serve_forever()
