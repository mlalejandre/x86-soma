#!/usr/bin/env python3
"""SOMA_646_ORQUESTA: puente LLM para probar SOMA como una persona: cada peticion /v1/chat/completions se guarda en DIR/req_N.json y se espera DIR/resp_N.txt.
Un humano (o Claude) escribe la respuesta. Soporta stream (SSE) y no stream.
Uso: python3 llm_puente.py [puerto=18087] [dir=/tmp/llm]"""
import json, os, sys, time, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 18087
DIR = sys.argv[2] if len(sys.argv) > 2 else '/tmp/llm'
os.makedirs(DIR, exist_ok=True)
lock = threading.Lock()
cnt = [len([f for f in os.listdir(DIR) if f.startswith('req_')])]


class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        sys.stderr.write('[puente] ' + (a[0] % a[1:]) + '\n')

    def _json(self, obj, code=200):
        b = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        if self.path.startswith('/health'):
            return self._json({'status': 'ok'})
        if self.path.startswith('/v1/models'):
            return self._json({'data': [{'id': 'claude-puente', 'context_length': 200000, 'max_model_len': 200000}]})
        self._json({'error': 'no'}, 404)

    def do_POST(self):
        n = int(self.headers.get('Content-Length', '0'))
        body = self.rfile.read(n)
        try:
            req = json.loads(body)
        except Exception:
            req = {'raw': body.decode('utf-8', 'replace')}
        with lock:
            cnt[0] += 1
            k = cnt[0]
        import base64
        nimg = 0
        for m in req.get('messages', []) if isinstance(req, dict) else []:
            c = m.get('content')
            if isinstance(c, list):
                for part in c:
                    url = (part.get('image_url') or {}).get('url', '') if isinstance(part, dict) else ''
                    if url.startswith('data:') and ',' in url:
                        nimg += 1
                        open(f'{DIR}/img_{k}_{nimg}.jpg', 'wb').write(base64.b64decode(url.split(',', 1)[1]))
                        part['image_url']['url'] = f'(imagen guardada en img_{k}_{nimg}.jpg)'
        with open(f'{DIR}/req_{k}.json', 'w') as f:
            json.dump(req, f, ensure_ascii=False, indent=1)
        sys.stderr.write(f'[puente] PETICION {k} ({len(body)} bytes)\n')
        resp = f'{DIR}/resp_{k}.txt'
        if os.path.exists(f'{DIR}/AUTO'):
            todo = json.dumps(req.get('messages', []), ensure_ascii=False)
            auto = '{"thought":"auto","action":"final","cmd":"","verdict":"[AUTO-FINAL]"}' if 'FORMATO OBLIGATORIO DE RESPUESTA JSON' in todo else '[AUTO] respuesta del modelo'
            with open(resp, 'w') as f: f.write(auto)
        t0 = time.time()
        while not os.path.exists(resp):
            time.sleep(0.3)
            if time.time() - t0 > 3600:
                break
        texto = open(resp).read() if os.path.exists(resp) else 'Sin respuesta.'
        if req.get('stream'):
            self.send_response(200)
            self.send_header('Content-Type', 'text/event-stream')
            self.send_header('Connection', 'close')
            self.end_headers()
            for i in range(0, len(texto), 40):
                ch = {'choices': [{'index': 0, 'delta': {'content': texto[i:i + 40]}, 'finish_reason': None}]}
                self.wfile.write(b'data: ' + json.dumps(ch, ensure_ascii=False).encode() + b'\n\n')
                self.wfile.flush()
            self.wfile.write(b'data: {"choices":[{"index":0,"delta":{},"finish_reason":"stop"}]}\n\ndata: [DONE]\n\n')
            self.wfile.flush()
            self.close_connection = True
            return
        self._json({'id': 'x', 'object': 'chat.completion', 'model': 'claude-puente',
                    'choices': [{'index': 0, 'message': {'role': 'assistant', 'content': texto}, 'finish_reason': 'stop'}],
                    'usage': {'prompt_tokens': 1, 'completion_tokens': 1, 'total_tokens': 2}})


ThreadingHTTPServer(('0.0.0.0', PORT), H).serve_forever()
