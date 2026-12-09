#!/usr/bin/env python3
# SOMA_536_SEPPIA / SOMA_537_SEPPIA_1M: Seppia (Qwen4-35B-A3B, 1M de contexto) como modelo por defecto.
#  A) El lanzador REAL (tools/soma_lanzador.py, proceso aparte) con un "seppia" falso (como el de verdad: seppia serve MODELO ... --ctx
#     --port; atiende /v1/models, con max_model_len, y el chat) y un llama-server falso: lista Seppia el primero, lo arranca con la orden
#     del lanzador del Mac (y en su GPU), lo deja en el puerto del LLM por el reenvio (respuestas grandes enteras), lo para al lanzar otro
#     modelo (la GPU), reutiliza el que arranco el Mac con la misma configuracion, se niega si hay otra o si falta VRAM, y /v1/parar.
#  B) tools/llm_server.py (lo que usa ejecutar.py) con el SSH cambiado por bash en este equipo: menu con Seppia el primero y por defecto,
#     arranque, espera, reutilizacion y parada al salir.
import json
import os
import signal
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FALLOS = 0
N = 0


def ck(cond, msg):
    global FALLOS, N
    N += 1
    if not cond:
        FALLOS += 1
        print("  FALLA:", msg)


def libre():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


SEPPIA = r'''#!PY
import json, os, sys, time, signal
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
a = sys.argv; port = int(a[a.index("--port") + 1]); ctx = int(a[a.index("--ctx") + 1]); t0 = time.time()
assert a[1] == "serve" and a[a.index("--host") + 1] == "127.0.0.1"
open(os.path.join(os.path.dirname(a[0]), "args.txt"), "w").write(" ".join(a[1:]) + "\nGPU=" + os.environ.get("CUDA_VISIBLE_DEVICES", "") + " " + os.environ.get("CUDA_DEVICE_ORDER", ""))
print("seppia falso arrancando", flush=True)
class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *x): pass
    def _j(self, c, o):
        b = json.dumps(o).encode(); self.send_response(c); self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if time.time() - t0 < 1.5: self._j(503, {"error": "cargando"})
        elif self.path == "/v1/models": self._j(200, {"object": "list", "data": [{"id": "Qwen4-35B-A3B", "object": "model", "max_model_len": ctx}]})
        else: self._j(404, {"error": "no"})
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0")); q = json.loads(self.rfile.read(n) or b"{}")
        if q.get("model") != "Qwen4-35B-A3B":   # como vLLM: solo con su nombre
            self._j(404, {"error": {"message": "The model does not exist"}}); return
        if q.get("temperature") != 1.0 or q.get("top_p") != 0.95:   # SOMA_537_SEPPIA_1M: el muestreo recomendado
            self._j(400, {"error": {"message": "muestreo distinto del recomendado"}}); return
        m = q.get("messages", [{}])[-1].get("content", "")
        txt = m if isinstance(m, str) else " ".join(x.get("text", "") for x in m if isinstance(x, dict))
        self._j(200, {"choices": [{"message": {"role": "assistant", "content": "eco:" + txt}}], "model": q.get("model")})
signal.signal(signal.SIGTERM, lambda *x: sys.exit(0))
ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
'''

LLAMA = r'''#!PY
import sys, signal
from http.server import BaseHTTPRequestHandler, HTTPServer
a = sys.argv; port = int(a[a.index("--port") + 1]); alias = a[a.index("--alias") + 1]
class H(BaseHTTPRequestHandler):
    def log_message(self, *x): pass
    def do_GET(self):
        b = (b'{"status":"ok"}' if self.path == "/health" else ('{"data":[{"id":"%s"}]}' % alias).encode())
        self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
signal.signal(signal.SIGTERM, lambda *x: sys.exit(0))
HTTPServer(("127.0.0.1", port), H).serve_forever()
'''


def get(url, t=5):
    try:
        with urllib.request.urlopen(url, timeout=t) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()
    except Exception:
        return None, b""


def pide(base, key, metodo, ruta, cuerpo=None):
    rq = urllib.request.Request(base + ruta, method=metodo, data=json.dumps(cuerpo or {}).encode() if metodo == "POST" else None,
                                headers={"Authorization": "Bearer " + key, "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(rq, timeout=20) as r:
            return r.status, json.load(r)
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read() or b"{}")


def chat(port, texto):
    b = json.dumps({"model": "Qwen4-35B-A3B", "messages": [{"role": "user", "content": texto}], "temperature": 1.0, "top_p": 0.95}).encode()
    rq = urllib.request.Request(f"http://127.0.0.1:{port}/v1/chat/completions", data=b, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(rq, timeout=20) as r:
        return json.load(r)["choices"][0]["message"]["content"]


def escucha(port, seg=40):
    t0 = time.time()
    while time.time() - t0 < seg:
        try:
            socket.create_connection(("127.0.0.1", port), 0.5).close()
            return True
        except OSError:
            time.sleep(0.2)
    return False


def espera_estado(base, key, quiere, seg=40):
    t0 = time.time(); j = {}
    while time.time() - t0 < seg:
        _, j = pide(base, key, "GET", "/v1/estado")
        if j.get("estado") == quiere:
            return j
        time.sleep(0.3)
    return j


def preparar(d):
    os.makedirs(d + "/models/nail-35b"); os.makedirs(d + "/seppia/v0.5.0/bin"); os.makedirs(d + "/q4/UD-IQ4_XS/UD-IQ4_XS"); os.makedirs(d + "/q4/DFlash2")
    os.makedirs(d + "/bin")
    open(d + "/models/nail-35b/Nail-Q4.gguf", "wb").write(b"x")
    open(d + "/q4/UD-IQ4_XS/UD-IQ4_XS/Qwen4-35B-A3B-UD-IQ4_XS-00001-of-00002.gguf", "wb").write(b"x")
    open(d + "/q4/UD-IQ4_XS/mmproj-BF16.gguf", "wb").write(b"x")
    for nombre, txt in (("seppia/v0.5.0/bin/seppia", SEPPIA), ("llama-server", LLAMA)):
        open(d + "/" + nombre, "w").write(txt.replace("#!PY", "#!" + sys.executable, 1))
        os.chmod(d + "/" + nombre, 0o755)
    # nvidia-smi falso: la VRAM libre que diga VRAM_LIBRE (o 24000)
    open(d + "/bin/nvidia-smi", "w").write("#!/bin/sh\necho ${VRAM_LIBRE:-24000}\n"); os.chmod(d + "/bin/nvidia-smi", 0o755)


def env_seppia(d, p_s):
    return dict(SEPPIA_BIN=d + "/seppia/v0.5.0/bin/seppia", SEPPIA_ROOT=d + "/q4", SEPPIA_PORT=str(p_s), SEPPIA_GPU="GPU-prueba",
                SEPPIA_LOG=d + "/seppia/logs/desktop-1m-seal3.log", SOMA_RELAY_PID_FILE=d + "/relay.pid", STRATA_PERFILES=d + "/nada",
                PATH=d + "/bin" + os.pathsep + os.environ.get("PATH", ""))


def seppia_fuera(d, p_s, ctx=1048576):
    """un Seppia arrancado desde fuera (el lanzador del Mac), con la configuracion de SOMA o con otro contexto"""
    a = [d + "/seppia/v0.5.0/bin/seppia", "serve", d + "/q4/UD-IQ4_XS/UD-IQ4_XS/Qwen4-35B-A3B-UD-IQ4_XS-00001-of-00002.gguf",
         "--drafter", "dflash2", "--drafter-path", d + "/q4/DFlash2", "--quant", "kv=seal3,draft=int8,vision=bf16",
         "--vision", d + "/q4/UD-IQ4_XS/mmproj-BF16.gguf", "--embed-host", "--ctx", str(ctx), "--temperature", "1.0", "--top-p", "0.95",
         "--host", "127.0.0.1", "--port", str(p_s)]
    return subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


def parte_a():
    with tempfile.TemporaryDirectory() as d:
        preparar(d)
        p_l, p_llm, p_s = libre(), libre(), libre()
        env = dict(os.environ, SOMA_IA_TLS="0", SOMA_LANZADOR_PORT=str(p_l), SERVER_PORT=str(p_llm), SERVER_PORT_4090=str(p_llm), SOMA_EMB_PORT=str(libre()),
                   MODELS_DIR=d + "/models", LLAMA_SERVER_BIN=d + "/llama-server", SOMA_LANZADOR_CLAVE=d + "/clave", SOMA_LANZADOR_HOST="127.0.0.1",
                   SOMA_PID_FILE=d + "/llm.pid", SOMA_LOG_FILE=d + "/llm.log", **env_seppia(d, p_s))
        srv = subprocess.Popen([sys.executable, os.path.join(R, "tools", "soma_lanzador.py")], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        externo = None
        try:
            ck(escucha(p_l), "el lanzador escucha")
            key = open(d + "/clave").read().strip()
            base = f"http://127.0.0.1:{p_l}"
            c, j = pide(base, key, "GET", "/v1/modelos")
            ms = j.get("data", [])
            ck(c == 200 and len(ms) == 2 and ms[0]["id"] == "qwen4-35b-a3b" and ms[0].get("defecto") and ms[0]["motor"] == "seppia" and ms[0]["vision"]
               and ms[0].get("contexto") == 1048576, f"Seppia sale el primero, por defecto y con 1M de contexto: {ms}")
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "qwen4-35b-a3b"})
            ck(c == 200 and j.get("ok"), f"lanzar Seppia: {c} {j}")
            j = espera_estado(base, key, "listo")
            ck(j.get("estado") == "listo" and "qwen4" in j.get("modelo", "").lower(), f"Seppia listo por el puerto del LLM: {j}")
            c, b = get(f"http://127.0.0.1:{p_llm}/v1/models")
            ck(c == 200 and b"Qwen4-35B-A3B" in b, f"/v1/models por el reenvio: {c} {b[:80]}")
            ck(chat(p_llm, "hola") == "eco:hola", "chat por el reenvio")
            grande = "x" * (3 << 20)
            ck(chat(p_llm, grande) == "eco:" + grande, "una respuesta de 3 MiB llega entera por el reenvio")
            ck("seppia falso arrancando" in open(d + "/seppia/logs/desktop-1m-seal3.log").read(), "el registro va a ~/seppia/logs/desktop-1m-seal3.log")
            args = open(d + "/seppia/v0.5.0/bin/args.txt").read()
            ck("--ctx 1048576" in args and "--quant kv=seal3,draft=int8,vision=bf16" in args and "--drafter dflash2" in args and "--embed-host" in args
               and f"--port {p_s}" in args and "--drafter-path " + d + "/q4/DFlash2" in args and "GPU=GPU-prueba PCI_BUS_ID" in args,
               f"la orden del lanzador del Mac (1M, Seal3, DFlash2, su GPU): {args}")
            _, b = get(f"http://127.0.0.1:{p_llm}/v1/models")
            ck(b"1048576" in b, "el modelo anuncia 1048576 tokens de contexto (SOMA lo adopta)")
            # otro modelo: Seppia se para (la GPU) y el reenvio tambien
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "nail-q4"})
            ck(c == 200, f"lanzar el otro modelo: {c} {j}")
            j = espera_estado(base, key, "listo")
            ck(j.get("estado") == "listo" and j.get("modelo") == "nail-q4", f"el otro modelo listo: {j}")
            ck(get(f"http://127.0.0.1:{p_s}/v1/models", 2)[0] is None, "Seppia parado al lanzar otro modelo")
            ck(not os.path.exists(d + "/relay.pid"), "sin reenvio")
            pide(base, key, "POST", "/v1/parar")
            ck(espera_estado(base, key, "parado", 10).get("estado") == "parado", "parado")
            # Seppia arrancado desde fuera (el script del Mac): el lanzador lo reutiliza
            externo = seppia_fuera(d, p_s)
            time.sleep(2.0)
            j = espera_estado(base, key, "listo", 15)
            ck(j.get("estado") == "listo" and "qwen4" in j.get("modelo", "").lower(), f"Seppia de fuera se ve en el puerto del LLM: {j}")
            n0 = len(open(d + "/seppia/logs/desktop-1m-seal3.log").read())
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "qwen4-35b-a3b"})
            ck(c == 200 and externo.poll() is None and len(open(d + "/seppia/logs/desktop-1m-seal3.log").read()) == n0,
               f"lanzar con Seppia ya en marcha lo reutiliza: {c} {j}")
            ck(chat(p_llm, "otra") == "eco:otra", "chat con el Seppia de fuera")
            pide(base, key, "POST", "/v1/parar")
            t0 = time.time()
            while externo.poll() is None and time.time() - t0 < 10:
                time.sleep(0.2)
            ck(externo.poll() is not None, "/v1/parar para Seppia (libera la GPU)")
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "nada"})
            ck(c == 500, "un modelo que no existe da error")
            # otro Seppia (otra configuracion) en marcha: no se toca y se dice
            otro = seppia_fuera(d, p_s, ctx=262144)
            time.sleep(2.0)
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "qwen4-35b-a3b"})
            ck(c == 500 and "otra configuracion" in j.get("error", "") and otro.poll() is None, f"con otra configuracion de Seppia: {c} {j}")
            os.killpg(otro.pid, signal.SIGKILL); otro.wait()
            # sin VRAM libre: no se arranca
            pide(base, key, "POST", "/v1/parar")
            srv.send_signal(signal.SIGTERM); srv.wait(timeout=5)
            srv = subprocess.Popen([sys.executable, os.path.join(R, "tools", "soma_lanzador.py")], env=dict(env, VRAM_LIBRE="8000"),
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            ck(escucha(p_l), "el lanzador vuelve a escuchar")
            c, j = pide(base, key, "POST", "/v1/lanzar", {"modelo": "qwen4-35b-a3b"})
            ck(c == 500 and "VRAM" in j.get("error", ""), f"sin VRAM suficiente no se arranca: {c} {j}")
        finally:
            srv.send_signal(signal.SIGTERM)
            try:
                srv.wait(timeout=5)
            except subprocess.TimeoutExpired:
                srv.kill()
            if externo and externo.poll() is None:
                os.killpg(externo.pid, signal.SIGKILL)
            subprocess.run(["pkill", "-f", d], check=False)
            subprocess.run(["pkill", "-f", "soma-seppia-relay|relay.pid"], check=False)
        # sin script de Seppia: no sale y no se toca su puerto
        with tempfile.TemporaryDirectory() as d2:
            os.makedirs(d2 + "/m"); open(d2 + "/m/a.gguf", "wb").write(b"x")
            env2 = dict(env, SEPPIA_BIN=d2 + "/no/existe", MODELS_DIR=d2 + "/m", SOMA_LANZADOR_PORT=str(libre()), SOMA_LANZADOR_CLAVE=d2 + "/c")
            out = subprocess.run([sys.executable, "-c", "import soma_lanzador as L; print([m['id'] for m in L.list_models()])"],
                                 env=dict(env2, PYTHONPATH=os.path.join(R, "tools")), capture_output=True, text=True).stdout
            ck("qwen4" not in out and "'a'" in out, f"sin Seppia en el servidor no sale en la lista: {out}")


def parte_b():
    with tempfile.TemporaryDirectory() as d:
        preparar(d)
        p_llm, p_s = libre(), libre()
        os.environ.update(SERVER_IP="127.0.0.1", SERVER_PORT=str(p_llm), SERVER_PORT_4090=str(p_llm), MODELS_DIR=d + "/models",
                          LLAMA_SERVER_BIN=d + "/llama-server", SOMA_PID_FILE=d + "/llm.pid", SOMA_LOG_FILE=d + "/llm.log",
                          SEPPIA_HEALTH_TIMEOUT_S="40", **env_seppia(d, p_s))
        sys.path.insert(0, os.path.join(R, "tools"))
        import llm_server as L
        L.run_ssh = lambda cmd, timeout=15: subprocess.run(["bash", "-c", cmd], capture_output=True, text=True, timeout=timeout)
        try:
            ms = L.list_models()
            ck(len(ms) == 2 and ms[0].motor == "seppia" and L.alias_for(ms[0].path) == "qwen4-35b-a3b", f"menu: {[(m.motor, m.path) for m in ms]}")
            L.sys.stdin = open(os.devnull)                    # sin terminal: el de por defecto
            ck(L.choose_model(ms) is ms[0], "Seppia es el de por defecto del menu")
            ck(L.launch_seppia("qwen4-35b-a3b") and L._started_by_us, "lanzar Seppia por 'SSH'")
            ck(L.wait_ready(40), "espera a que este listo")
            args = open(d + "/seppia/v0.5.0/bin/args.txt").read()
            ck("--ctx 1048576" in args and "GPU=GPU-prueba PCI_BUS_ID" in args, f"QEMU: la orden de 1M: {args}")
            ck("qwen4" in L.loaded_model().lower(), f"modelo cargado: {L.loaded_model()}")
            ck(chat(p_llm, "mac") == "eco:mac", "chat por el reenvio (QEMU)")
            L.stop_server()
            time.sleep(1)
            ck(get(f"http://127.0.0.1:{p_s}/v1/models", 2)[0] is None and get(f"http://127.0.0.1:{p_llm}/health", 2)[0] is None,
               "al salir se para Seppia y el reenvio (lo lance yo)")
            # ya en marcha (el script del Mac): se reutiliza y no se para al salir
            ext = seppia_fuera(d, p_s)
            time.sleep(2.0)
            L._started_by_us = False
            ck(L.launch_seppia("qwen4-35b-a3b") and not L._started_by_us, "Seppia de fuera: se reutiliza")
            ck(L.wait_ready(20) and chat(p_llm, "x") == "eco:x", "y SOMA lo usa")
            L.stop_server()
            ck(ext.poll() is None, "al salir no se para un Seppia que no lance yo")
            os.killpg(ext.pid, signal.SIGTERM)
            # otro modelo: Seppia se para
            ext = seppia_fuera(d, p_s)
            time.sleep(2.0)
            ck(L.launch(ms[1].path, "nail-q4") and L.wait_ready(20), "lanzar otro modelo")
            t0 = time.time()
            while ext.poll() is None and time.time() - t0 < 10:
                time.sleep(0.2)
            ck(ext.poll() is not None, "lanzar otro modelo para Seppia (la GPU)")
            L.stop_server()
            # otra configuracion en marcha: no se toca; y sin VRAM, no se arranca
            otro = seppia_fuera(d, p_s, ctx=131072)
            time.sleep(2.0)
            ck(not L.launch_seppia("qwen4-35b-a3b") and otro.poll() is None, "QEMU: con otra configuracion de Seppia no se toca")
            os.killpg(otro.pid, signal.SIGKILL); otro.wait()
            os.environ["VRAM_LIBRE"] = "8000"
            ck(not L.launch_seppia("qwen4-35b-a3b"), "QEMU: sin VRAM suficiente no se arranca")
            os.environ.pop("VRAM_LIBRE")
        finally:
            subprocess.run(["pkill", "-f", d], check=False)
            subprocess.run(["bash", "-c", f"kill $(cat {d}/relay.pid 2>/dev/null) 2>/dev/null; true"], check=False)


def main():
    import shutil
    falta = [h for h in ("lsof", "curl", "setsid", "bash") if not shutil.which(h)]
    if falta:                                                 # el servidor es Linux; en macOS no hay setsid
        print(f"test_seppia_537: SE OMITE (faltan {', '.join(falta)}; solo se exige en Linux)")
        return 0
    parte_a()
    parte_b()
    print(f"test_seppia_537: {N} comprobaciones, {FALLOS} fallos")
    return 1 if FALLOS else 0


if __name__ == "__main__":
    sys.exit(main())
