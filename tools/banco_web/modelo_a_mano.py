#!/usr/bin/env python3
"""SOMA_1025_MODOS: un servidor de modelo (como el de OpenAI, en el 8087) al que contesta una persona u otro programa, para ver en QEMU los modos asistido y
autonomo del navegador sin modelo. Cada turno del navegador sale en DIR/q_N y espera la respuesta en DIR/r_N; lo demas que pregunte SOMA recibe "hola".
  python3 tools/banco_web/modelo_a_mano.py /tmp/mod &
  python3 tools/soma_viva.py arranca --cpu max --memoria 3G --cmds "@4000;llm-config servidor 10.0.2.2:8087;navegador http://10.0.2.2:8791/;@5000;navegador haz compra pan" --tras 3
  printf 'ACCION: CLIC 1' > /tmp/mod/r_1"""
import http.server, json, os, socketserver, sys, threading, time
D = sys.argv[1] if len(sys.argv) > 1 else "/tmp/mod"; os.makedirs(D, exist_ok=True); N = [0]; L = threading.Lock()


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def _j(self, o):
        b = json.dumps(o).encode(); self.send_response(200); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self): self._j({"status": "ok", "object": "list", "data": [{"id": "a-mano", "object": "model"}]})
    def do_POST(self):
        q = json.loads(self.rfile.read(int(self.headers["Content-Length"]))); t = "hola"
        if "ACCION: una sola accion" in json.dumps(q):
            with L: N[0] += 1; n = N[0]
            with open("%s/q_%d" % (D, n), "w") as f: f.write(q["messages"][-1]["content"])
            while not os.path.exists("%s/r_%d" % (D, n)): time.sleep(0.2)
            time.sleep(0.1); t = open("%s/r_%d" % (D, n)).read()
        if not q.get("stream"): return self._j({"choices": [{"index": 0, "finish_reason": "stop", "message": {"role": "assistant", "content": t}}]})
        self.send_response(200); self.send_header("Content-Type", "text/event-stream"); self.send_header("Connection", "close"); self.end_headers(); self.close_connection = True
        for d in ({"choices": [{"index": 0, "delta": {"role": "assistant", "content": t}}]}, {"choices": [{"index": 0, "delta": {}, "finish_reason": "stop"}]}): self.wfile.write(b"data: " + json.dumps(d).encode() + b"\n\n")
        self.wfile.write(b"data: [DONE]\n\n")


class S(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True


if __name__ == "__main__": S(("0.0.0.0", 8087), H).serve_forever()
