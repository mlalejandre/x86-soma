#!/usr/bin/env python3
"""SOMA_1035_CONVERSA: el panel "Preguntar a SOMA" en QEMU contra un modelo de mentira que escribe a trozos (SSE), a ritmo de modelo. Comprueba que la respuesta se
ve mientras llega, que se puede parar, que la segunda pregunta lleva la conversacion con el mismo principio, y que en autonomo se actua en cuanto la accion esta entera.

    make ARCH=x86_64 && python3 tests/prueba_conversa_1035.py          (necesita Pillow y QEMU; unos 60 s)
"""
import http.server, json, os, subprocess, sys, tempfile, threading, time
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent
try: from PIL import Image
except ImportError: print("prueba_conversa_1035: sin Pillow: SE OMITE"); sys.exit(0)
PAG = {"/a": "<!doctype html><meta charset=utf-8><title>Abejas</title><h1>Abejas</h1><p>Las abejas fabrican miel.</p><p><a href=/b>Ver precios</a></p>",
       "/b": "<!doctype html><meta charset=utf-8><title>Precios</title><h1>Precios</h1><p>precio visto: 2 euros</p>"}
RESP = "## Las abejas\n\nLa pagina cuenta **tres cosas**:\n\n- Fabrican miel en la colmena.\n- Se reparten el trabajo.\n- En invierno se juntan.\n\nY nada mas por ahora. " * 16
vistas = []; visto = []                                                                # cada peticion: mensajes, trozos mandados, si se corto y cuando
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self): vistas.append(self.path); d = PAG.get(self.path, "").encode(); self.send_response(200); self.send_header("Content-Type", "text/html"); self.send_header("Content-Length", str(len(d))); self.end_headers(); self.wfile.write(d)
    def do_POST(self):
        m = json.loads(self.rfile.read(int(self.headers["Content-Length"])))["messages"]; v = {"m": m, "n": 0, "cortada": False, "t": time.time()}; visto.append(v)
        self.send_response(200); self.send_header("Content-Type", "text/event-stream"); self.send_header("Connection", "close"); self.end_headers()
        u = m[-1]["content"]
        if "ACCION: una sola" not in m[0]["content"]: t = RESP if "largo" in u else "Fabrican miel."
        elif "precio visto" in u: t = "PIENSO: ya esta.\nACCION: FIN Cuesta 2 euros."
        else: t = "PIENSO: voy a ver los precios.\nACCION: CLIC 1\n\n" + "y sigo hablando sin que haga falta " * 60
        try:
            for x in [("reasoning_content", "a ver ")] * 5 + [("content", p + " ") for p in t.split(" ")]:
                self.wfile.write(("data: " + json.dumps({"choices": [{"index": 0, "delta": {x[0]: x[1]}}]}) + "\n\n").encode()); self.wfile.flush(); v["n"] += 1; time.sleep(0.03)
            self.wfile.write(b'data: {"choices":[{"index":0,"delta":{},"finish_reason":"stop"}]}\n\ndata: [DONE]\n\n')
        except OSError: v["cortada"] = True
        v["fin"] = time.time()
srv = http.server.ThreadingHTTPServer(("0.0.0.0", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start(); B = "http://10.0.2.2:%d" % srv.server_port
mal = 0
def ck(c, q):
    global mal
    if not c: mal += 1; print("MAL:", q)
def espera(f, s=25):
    t = time.time()
    while time.time() - t < s and not f(): time.sleep(0.1)
    return f()
with tempfile.TemporaryDirectory() as d:
    ent = dict(os.environ, SOMA_VIVA=d); v = [sys.executable, str(RAIZ / "tools/soma_viva.py")]
    def hace(g): subprocess.run(v + ["hace", g], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
    subprocess.run(v + ["arranca", "--cpu", "max", "--nucleos", "4", "--memoria", "2G", "--cmds", "llm-config proveedor openai;llm-config servidor %s/v1;llm-config modelo falso;llm-config clave sk-falsa;navegador %s/a" % (B, B)], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=240)
    ck(espera(lambda: vistas, 60), "no abre la pagina"); hace("espera 5000; raton 900 700; tecla ctrl-shift-a; espera 1500; escribe que hacen; espera 300; tecla ret")
    ck(espera(lambda: visto and "fin" in visto[0]), "no ha preguntado"); time.sleep(1.5)
    hace("escribe cuenta largo; tecla ret; espera 2500; foto x0; espera 1000; foto x1; espera 1000; foto x2; clic 1866 1008")
    fotos = {Image.open(Path(d) / ("x%d.png" % i)).convert("RGB").crop((1530, 340, 1880, 980)).tobytes() for i in range(3)}
    ck(len(fotos) == 3, "la respuesta no se ve mientras llega")
    ck(espera(lambda: len(visto) > 1 and visto[1].get("cortada")), "parar no corta la respuesta")
    if len(visto) > 1:
        ck([x["role"] for x in visto[1]["m"]] == ["system", "user", "assistant", "user"], "la segunda pregunta no lleva la conversacion"); ck(visto[1]["m"][1] == visto[0]["m"][1], "el principio de la peticion ha cambiado")
    hace("espera 800; clic 1824 304; espera 400; clic 1700 1008; escribe mira cuanto cuesta; tecla ret")
    ck(espera(lambda: len(visto) > 3 and "fin" in visto[3], 40), "el encargo no acaba (%d peticiones)" % len(visto))
    if len(visto) > 3: ck(visto[2]["cortada"] and visto[2]["n"] < 200, "con la accion entera, ha esperado a que el modelo acabara (%d trozos)" % visto[2]["n"]); ck("precio visto" in visto[3]["m"][-1]["content"], "no ha pulsado el enlace")
    subprocess.run(v + ["para"], env=ent, capture_output=True, timeout=60)
print("prueba_conversa_1035:", "MAL" if mal else "BIEN"); sys.exit(1 if mal else 0)
