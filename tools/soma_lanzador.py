#!/usr/bin/env python3
# soma_lanzador.py - SOMA_196: lanzador de llama-server para SOMA. SE EJECUTA EN EL SERVIDOR (el equipo Linux que tiene la GPU y
# los modelos), no en SOMA ni en el Mac.
#
# SOMA en un equipo real no tiene SSH: no puede hacer lo que hace tools/llm_server.py desde ejecutar.py. Este servicio hace lo
# mismo (misma orden, mismos parametros, mismos archivos de PID y de registro, mismas variables de entorno) cuando SOMA se lo
# pide por HTTP desde Ajustes > IA o con la orden llm-config:
#
#   GET  /v1/estado    {"estado": "listo" | "cargando" | "parado" | "error", "modelo": ..., "detalle": ...}
#   GET  /v1/modelos   {"data": [{"id": alias, "archivo": ruta relativa, "gib": tamano, "motor": "llama"|"strata", "vision": bool}, ...]}
#
# SOMA_355_STRATA: ademas de los .gguf (llama-server), cada perfil de Strata (~/strata-custom/*.json, o STRATA_PERFILES) sale como un
# modelo mas ("strata-<perfil>"). Se lanza con  strata serve --profile P --host 0.0.0.0 --port SERVER_PORT --parallel 1  en el mismo
# puerto que llama-server, asi que SOMA lo usa igual (API compatible con OpenAI en /v1). Los modelos con vision (un perfil que lo
# diga, o un .gguf con su mmproj*.gguf en la misma carpeta, que se pasa con --mmproj) aceptan imagenes desde SOMA.
#   POST /v1/lanzar    {"modelo": alias}   para lo que hubiera en el puerto y arranca llama-server con ese modelo
#
# SOMA_536_SEPPIA: Seppia (Qwen4-35B-A3B) es el modelo por defecto: sale el primero de la lista. Un reenvio en SERVER_PORT (8087) ->
# 127.0.0.1:SEPPIA_PORT deja que SOMA lo use igual que los demas (solo atiende a la red local).
# SOMA_537_SEPPIA_1M: la configuracion del lanzador del Mac: seppia serve con 1 048 576 tokens de contexto (UD-IQ4_XS, Engram IQ4_NL,
# KV Seal3, DFlash2 INT8, vision BF16) en el puerto 8006 y en su GPU. Si ya esta en marcha con esa configuracion se reutiliza; con
# otra, no se toca (se dice); antes de arrancarlo se mira que haya VRAM.
#   POST /v1/parar     para llama-server (libera la VRAM)
#
# SOMA_573_IA_CIFRADA: ademas, un puerto con TLS (SOMA_IA_TLS_PORT, 8443) delante de SERVER_PORT (tools/ia_tls.py, certificado propio
# en ~/.config/soma/ia_tls.crt), para que lo que se pregunta a SOMA no viaje en claro por la red local. HTTP sigue en SERVER_PORT.
#   GET  /v1/certificado  {"pem": ..., "huella": "AB:CD:...", "puerto": 8443}   (SOMA: llm-config tls lo fija y pasa a https://)
# SOMA_IA_TLS=0 lo apaga.
#
# SOMA_278_EMBEDDINGS: segundo servidor, independiente del anterior, para la memoria de SOMA (bge-m3, en CPU, puerto 8089). Arrancarlo
# o pararlo NO toca al del LLM:
#   GET  /v1/embeddings/estado   igual que /v1/estado, para el servidor de embeddings
#   POST /v1/embeddings/lanzar   arranca llama-server --embeddings con el primer bge-m3*.gguf que haya bajo MODELS_DIR
#   POST /v1/embeddings/parar    lo para
#
# Seguridad: solo atiende a equipos de la red local y toda peticion debe traer la clave (Authorization: Bearer <clave>).
# La clave se crea la primera vez y se guarda en ~/.config/soma/lanzador.clave (solo legible por el usuario).
#
# Uso:
#   python3 soma_lanzador.py                      arranca el servicio (puerto 8086) y muestra la clave
#   python3 soma_lanzador.py --clave              muestra la clave y sale
#   python3 soma_lanzador.py --nueva-clave        cambia la clave
#   python3 soma_lanzador.py --instalar-servicio  lo deja como servicio de usuario de systemd (arranca solo con el equipo)

from __future__ import annotations

import argparse
import hmac
import ipaddress
import json
import os
import re
import secrets
import shlex
import shutil
import signal
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

# Las mismas variables de entorno (y valores por defecto) que tools/llm_server.py
SERVER_PORT = int(os.getenv("SERVER_PORT_4090", os.getenv("SERVER_PORT", "8087")))
LLAMA_SERVER_BIN = os.getenv("LLAMA_SERVER_BIN", "/home/mlalejandre/llama.cpp-qwen38-opt/build/bin/llama-server")
MODELS_DIR = os.getenv("MODELS_DIR", "/mnt/IA/models")
DEFAULT_MODEL_PATH = os.getenv("REMOTE_MODEL_PATH", "/mnt/IA/models/nail-35b/Nail-Qwen3.6-35B-A3B-UD-Q4_K_S.gguf")
DEFAULT_ALIAS = os.getenv("REMOTE_MODEL_ALIAS", "nail-35b")
PID_FILE = os.getenv("SOMA_PID_FILE", "/tmp/soma-llama.pid")
LOG_FILE = os.getenv("SOMA_LOG_FILE", "/tmp/soma-llama.log")
CTX = int(os.getenv("REMOTE_CTX", "32768"))
THREADS = int(os.getenv("REMOTE_THREADS", "8"))
PREDICT = int(os.getenv("REMOTE_PREDICT", "16384"))
CUDA_DEVICE = os.getenv("CUDA_DEVICE", "0")
EXTRA_ARGS = os.getenv("LLAMA_EXTRA_ARGS", "")
# SOMA_355_STRATA
STRATA_BIN = os.getenv("STRATA_BIN", "strata")              # nombre (se busca en el PATH, ~/.local/bin y ~/bin) o ruta
STRATA_DIR = os.path.expanduser(os.getenv("STRATA_PERFILES", "~/strata-custom"))
# SOMA_356_STRATA_UNO: que perfiles salen en la lista: el de tu script (por defecto), varios separados por comas, o "*" (todos)
STRATA_PERFIL = os.getenv("STRATA_PERFIL", "iq3s-latin-vision-120k.json")
STRATA_EXTRA_ARGS = os.getenv("STRATA_EXTRA_ARGS", "")
# SOMA_536_SEPPIA / SOMA_537_SEPPIA_1M: rutas relativas a la carpeta del usuario del servidor ("~/..."; tools/llm_server.py usa las mismas)
SEPPIA_BIN = os.getenv("SEPPIA_BIN", "~/seppia/v0.5.0/bin/seppia")
SEPPIA_ROOT = os.getenv("SEPPIA_ROOT", "~/models/Qwen4-35B-A3B")
SEPPIA_MODEL = os.getenv("SEPPIA_MODEL", SEPPIA_ROOT + "/UD-IQ4_XS/UD-IQ4_XS/Qwen4-35B-A3B-UD-IQ4_XS-00001-of-00002.gguf")
SEPPIA_VISION = os.getenv("SEPPIA_VISION", SEPPIA_ROOT + "/UD-IQ4_XS/mmproj-BF16.gguf")
SEPPIA_DRAFTER = os.getenv("SEPPIA_DRAFTER", SEPPIA_ROOT + "/DFlash2")
SEPPIA_QUANT = os.getenv("SEPPIA_QUANT", "kv=seal3,draft=int8,vision=bf16")
SEPPIA_CTX = int(os.getenv("SEPPIA_CTX", "1048576"))
SEPPIA_GPU = os.getenv("SEPPIA_GPU", "GPU-66dfdb30-6668-d08c-836e-0e317bd19a1c")
SEPPIA_VRAM_MIB = int(os.getenv("SEPPIA_VRAM_MIB", "22528"))       # VRAM libre que hace falta para arrancarlo
SEPPIA_PORT = int(os.getenv("SEPPIA_PORT", "8006"))
SEPPIA_ALIAS = os.getenv("SEPPIA_ALIAS", "qwen4-35b-a3b")
SEPPIA_LOG = os.getenv("SEPPIA_LOG", "~/seppia/logs/desktop-1m-seal3.log")
SEPPIA_EXTRA_ARGS = os.getenv("SEPPIA_EXTRA_ARGS", "")
RELAY_PID_FILE = os.getenv("SOMA_RELAY_PID_FILE", "/tmp/soma-seppia-relay.pid")


def seppia_args(home: str) -> list[str]:
    """SOMA_537_SEPPIA_1M: la orden de Seppia, con "~" cambiado por home (la carpeta del usuario, o "$HOME" para una orden de shell)"""
    h = lambda r: home + r[1:] if r.startswith("~") else r
    a = [h(SEPPIA_BIN), "serve", h(SEPPIA_MODEL), "--drafter", "dflash2", "--drafter-path", h(SEPPIA_DRAFTER), "--quant", SEPPIA_QUANT,
         "--vision", h(SEPPIA_VISION), "--embed-host", "--ctx", str(SEPPIA_CTX), "--temperature", "1.0", "--top-p", "0.95",
         "--host", "127.0.0.1", "--port", str(SEPPIA_PORT)]
    return a + shlex.split(SEPPIA_EXTRA_ARGS)


def seppia_firma(home: str) -> list[tuple[str, str]]:
    """los pares de argumentos que dicen que un Seppia en marcha es esta configuracion (como has_arg del lanzador del Mac)"""
    h = lambda r: home + r[1:] if r.startswith("~") else r
    return [("serve", h(SEPPIA_MODEL)), ("--ctx", str(SEPPIA_CTX)), ("--quant", SEPPIA_QUANT), ("--drafter", "dflash2"),
            ("--drafter-path", h(SEPPIA_DRAFTER)), ("--vision", h(SEPPIA_VISION)), ("--port", str(SEPPIA_PORT))]

# SOMA_536_SEPPIA: reenvio TCP de SERVER_PORT (toda la red) a un puerto de 127.0.0.1, solo para equipos de la red local. Proceso
# aparte (python3 -c RELAY_CODE PUERTO_LAN PUERTO_LOCAL): lo usan este lanzador y tools/llm_server.py (por SSH, desde ejecutar.py).
RELAY_CODE = r"""
import ipaddress, socket, sys, threading
lp, dp = int(sys.argv[1]), int(sys.argv[2])
def ok(a):
    try:
        ip = ipaddress.ip_address(a.split("%")[0])
    except ValueError:
        return False
    ip = getattr(ip, "ipv4_mapped", None) or ip
    return ip.is_loopback or ip.is_private or ip.is_link_local
def pump(a, b):
    try:
        while True:
            d = a.recv(65536)
            if not d:
                break
            b.sendall(d)
    except OSError:
        pass
    try:
        b.shutdown(socket.SHUT_WR)
    except OSError:
        pass
def atiende(c, addr):
    if not ok(addr[0]):
        c.close(); return
    try:
        d = socket.create_connection(("127.0.0.1", dp), timeout=10)
    except OSError:
        c.close(); return
    d.settimeout(None)
    t = threading.Thread(target=pump, args=(c, d), daemon=True); t.start()
    pump(d, c); t.join(600)
    c.close(); d.close()
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("0.0.0.0", lp)); s.listen(64)
while True:
    c, addr = s.accept()
    threading.Thread(target=atiende, args=(c, addr), daemon=True).start()
"""

# SOMA_278_EMBEDDINGS
EMB_PORT = int(os.getenv("SOMA_EMB_PORT", "8089"))
EMB_BIN = os.getenv("SOMA_EMB_BIN", "")                    # vacio: /opt/llama.cpp/build/bin/llama-server si existe; si no, LLAMA_SERVER_BIN
EMB_MODEL = os.getenv("SOMA_EMB_MODEL", "")                # vacio: el primer bge-m3*.gguf bajo MODELS_DIR
EMB_THREADS = int(os.getenv("SOMA_EMB_THREADS", "4"))
EMB_CTX = int(os.getenv("SOMA_EMB_CTX", "8192"))
EMB_EXTRA_ARGS = os.getenv("SOMA_EMB_EXTRA_ARGS", "")
EMB_PID_FILE = os.getenv("SOMA_EMB_PID_FILE", "/tmp/soma-emb.pid")
EMB_LOG_FILE = os.getenv("SOMA_EMB_LOG_FILE", "/tmp/soma-emb.log")
EMB_ALIAS = "bge-m3"

LANZADOR_PORT = int(os.getenv("SOMA_LANZADOR_PORT", "8086"))
LANZADOR_HOST = os.getenv("SOMA_LANZADOR_HOST", "0.0.0.0")   # SOMA_303_CI: las pruebas escuchan solo en 127.0.0.1
KEY_FILE = Path(os.getenv("SOMA_LANZADOR_CLAVE", str(Path.home() / ".config" / "soma" / "lanzador.clave")))
KEY_ALPHABET = "abcdefghjkmnpqrstuvwxyz23456789"      # sin l, i, o, 0, 1: hay que teclearla en SOMA
SPLIT_RE = re.compile(r"-(\d{5})-of-(\d{5})\.gguf$")

_lock = threading.Lock()
_proc: subprocess.Popen | None = None
_alias = ""
_started = 0.0
_eproc: subprocess.Popen | None = None           # SOMA_278_EMBEDDINGS
_estarted = 0.0


def info(msg: str) -> None:
    print(f"[LANZADOR] {msg}", flush=True)


# ---------------------------------------------------------------- clave

def read_key(create: bool = True) -> str:
    try:
        k = KEY_FILE.read_text().strip()
        if k:
            return k
    except OSError:
        pass
    return new_key() if create else ""


def new_key() -> str:
    k = "".join(secrets.choice(KEY_ALPHABET) for _ in range(16))
    KEY_FILE.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(KEY_FILE, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        f.write(k + "\n")
    os.chmod(KEY_FILE, 0o600)
    return k


# ---------------------------------------------------------------- modelos (misma logica que llm_server.py)

def alias_for(path: str) -> str:
    if path == DEFAULT_MODEL_PATH:
        return DEFAULT_ALIAS
    name = SPLIT_RE.sub("", os.path.basename(path))
    name = re.sub(r"\.gguf$", "", name, flags=re.I)
    return re.sub(r"[^a-z0-9._-]+", "-", name.lower()).strip("-")[:48] or "model"


def strata_bin() -> str:
    """SOMA_355_STRATA: el ejecutable de Strata. Como servicio de systemd el PATH no trae ~/.local/bin: se mira ahi tambien."""
    if os.sep in STRATA_BIN:
        return STRATA_BIN if os.access(STRATA_BIN, os.X_OK) else ""
    path = os.pathsep.join([os.environ.get("PATH", ""), os.path.expanduser("~/.local/bin"), os.path.expanduser("~/bin")])
    return shutil.which(STRATA_BIN, path=path) or ""


def strata_elegido(nombre: str) -> bool:
    """SOMA_356_STRATA_UNO: en ~/strata-custom hay muchos perfiles de pruebas; solo se ofrecen los de STRATA_PERFIL."""
    want = [w.strip() for w in STRATA_PERFIL.split(",") if w.strip()]
    if "*" in want:
        return True
    return any(nombre == w or nombre == w + ".json" for w in want)


def strata_profiles() -> list[dict]:
    """SOMA_355_STRATA: un modelo por perfil JSON de Strata. "vision" si el perfil lo menciona (vision, mmproj, image)."""
    out = []
    try:
        names = sorted(n for n in os.listdir(STRATA_DIR) if n.lower().endswith(".json") and strata_elegido(n))
    except OSError:
        return out
    for n in names:
        path = os.path.join(STRATA_DIR, n)
        if not os.path.isfile(path):
            continue
        try:
            with open(path, "r", encoding="utf-8", errors="replace") as f:
                txt = f.read(1 << 20)
            json.loads(txt)                                   # un perfil roto no se ofrece
        except (OSError, ValueError):
            continue
        low = txt.lower()
        alias = "strata-" + (re.sub(r"[^a-z0-9._-]+", "-", n[:-5].lower()).strip("-")[:40] or "perfil")
        out.append({"id": alias, "archivo": "strata: " + n, "gib": 0, "ruta": path, "motor": "strata",
                    "vision": any(k in low for k in ("vision", "mmproj", "image"))})
    return out


def mmproj_for(path: str) -> str:
    """SOMA_355_STRATA: el proyector de vision (mmproj*.gguf) que haya en la carpeta del modelo, para lanzarlo con --mmproj."""
    d = os.path.dirname(path)
    try:
        cand = sorted(n for n in os.listdir(d) if n.lower().endswith(".gguf") and "mmproj" in n.lower())
    except OSError:
        return ""
    return os.path.join(d, cand[0]) if cand else ""


def list_models() -> list[dict]:
    groups: dict[str, dict] = {}
    for root, _dirs, files in os.walk(MODELS_DIR, followlinks=True):
        for fn in files:
            if not fn.lower().endswith(".gguf") or "mmproj" in fn.lower():
                continue                              # proyectores de vision: no son modelos autonomos
            path = os.path.join(root, fn)
            if "/embeddings/" in path.replace(os.sep, "/") or "bge-m3" in fn.lower():
                continue                              # SOMA_278: los modelos de embeddings no son LLM; se arrancan con /v1/embeddings/lanzar
            try:
                size = os.path.getsize(path)
            except OSError:
                continue
            m = SPLIT_RE.search(path)
            g = groups.setdefault(SPLIT_RE.sub(".gguf", path), {"size": 0, "first": None})
            g["size"] += size
            if m is None or m.group(1) == "00001":
                g["first"] = path                     # llama.cpp carga el resto de partes solo
    out, seen = [], set()
    for g in sorted((g for g in groups.values() if g["first"]), key=lambda g: g["first"].lower()):
        alias, n = alias_for(g["first"]), 2
        base = alias
        while alias in seen:                          # dos archivos con el mismo nombre en carpetas distintas
            alias = f"{base[:44]}-{n}"
            n += 1
        seen.add(alias)
        rel = g["first"][len(MODELS_DIR):].lstrip("/") if g["first"].startswith(MODELS_DIR) else g["first"]
        mm = mmproj_for(g["first"])
        out.append({"id": alias, "archivo": rel, "gib": round(g["size"] / 2**30, 1), "ruta": g["first"], "motor": "llama", "vision": bool(mm), "mmproj": mm})
    if not out and os.path.exists(DEFAULT_MODEL_PATH):
        mm = mmproj_for(DEFAULT_MODEL_PATH)
        out.append({"id": DEFAULT_ALIAS, "archivo": os.path.basename(DEFAULT_MODEL_PATH), "gib": 0, "ruta": DEFAULT_MODEL_PATH, "motor": "llama", "vision": bool(mm), "mmproj": mm})
    for m in strata_profiles():                               # SOMA_355_STRATA
        if m["id"] not in seen:
            seen.add(m["id"])
            out.append(m)
    sp = seppia_model()                                       # SOMA_536_SEPPIA: el primero (el de por defecto)
    if sp:
        out = [sp] + [m for m in out if m["id"] != sp["id"]]
    return out


# ---------------------------------------------------------------- SOMA_536_SEPPIA

def _home(r: str) -> str:
    return os.path.expanduser(r)


def seppia_model() -> dict | None:
    if not (os.access(_home(SEPPIA_BIN), os.X_OK) and os.path.isfile(_home(SEPPIA_MODEL))):
        return None
    return {"id": SEPPIA_ALIAS, "archivo": f"Seppia 1M ({os.path.basename(SEPPIA_MODEL)})", "gib": 0, "ruta": _home(SEPPIA_BIN),
            "motor": "seppia", "vision": True, "defecto": True, "contexto": SEPPIA_CTX}


def seppia_up() -> bool:
    """Seppia contesta en su puerto y sirve el modelo (lo mismo que mira el lanzador del Mac)."""
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{SEPPIA_PORT}/v1/models", timeout=3.0) as r:
            return SEPPIA_ALIAS.lower() in r.read(65536).decode("utf-8", "replace").lower()
    except Exception:
        return False


def seppia_pids() -> list[int]:
    """procesos "seppia" vivos (sin zombis) de este usuario"""
    out = []
    try:
        for d in os.listdir("/proc"):
            if not d.isdigit():
                continue
            try:
                with open(f"/proc/{d}/stat", "rb") as f:
                    st = f.read().decode("utf-8", "replace")
                comm, rest = st[st.index("(") + 1:st.rindex(")")], st[st.rindex(")") + 2:]
                if comm == "seppia" and not rest.startswith("Z") and os.stat(f"/proc/{d}").st_uid == os.getuid():
                    out.append(int(d))
            except (OSError, ValueError):
                continue
    except OSError:
        pass
    return out


def seppia_es_nuestro(pid: int) -> bool:
    """el Seppia en marcha tiene la configuracion de SOMA (1M, Seal3...)"""
    try:
        with open(f"/proc/{pid}/cmdline", "rb") as f:
            a = [x.decode("utf-8", "replace") for x in f.read().split(b"\0")]
    except OSError:
        return False
    pares = {(a[i], a[i + 1]) for i in range(len(a) - 1)}
    return all(p in pares for p in seppia_firma(str(Path.home())))


def vram_libre_mib() -> int:
    """VRAM libre de la GPU de Seppia (-1 si no se puede saber)"""
    try:
        r = subprocess.run(["nvidia-smi", "-i", SEPPIA_GPU, "--query-gpu=memory.free", "--format=csv,noheader,nounits"],
                           capture_output=True, text=True, timeout=15)
        return int(r.stdout.strip().splitlines()[0]) if r.returncode == 0 else -1
    except (OSError, subprocess.SubprocessError, ValueError, IndexError):
        return -1


def pid_vivo(pid: int) -> bool:
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def relay_pid() -> int:
    try:
        p = int(Path(RELAY_PID_FILE).read_text().strip())
        return p if pid_vivo(p) else 0
    except (OSError, ValueError):
        return 0


def relay_start() -> tuple[bool, str]:
    """reenvio SERVER_PORT -> 127.0.0.1:SEPPIA_PORT (si no estaba ya)"""
    if relay_pid():
        return True, ""
    try:
        p = subprocess.Popen([sys.executable, "-c", RELAY_CODE, str(SERVER_PORT), str(SEPPIA_PORT)], stdin=subprocess.DEVNULL,
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    except OSError as e:
        return False, f"no se pudo abrir el reenvio del puerto {SERVER_PORT}: {e}"
    time.sleep(0.4)
    if p.poll() is not None:
        return False, f"el puerto {SERVER_PORT} esta ocupado: no se puede reenviar a Seppia"
    Path(RELAY_PID_FILE).write_text(f"{p.pid}\n")
    return True, ""


def relay_stop() -> None:
    p = relay_pid()
    if p:
        try:
            os.kill(p, signal.SIGTERM)
        except OSError:
            pass
    try:
        os.remove(RELAY_PID_FILE)
    except OSError:
        pass


def kill_seppia() -> None:
    """para Seppia (todos los procesos seppia de este usuario, y lo que escuche en SEPPIA_PORT): libera la VRAM para otro modelo.
    Solo si este servidor tiene Seppia: en otro equipo ese puerto puede ser de otra cosa."""
    if not seppia_model():
        return
    pids = set(seppia_pids())
    try:
        r = subprocess.run(["lsof", f"-iTCP:{SEPPIA_PORT}", "-sTCP:LISTEN", "-t"], capture_output=True, text=True, timeout=8)
        pids |= {int(x) for x in r.stdout.split() if x.isdigit()}
    except (OSError, subprocess.SubprocessError):
        pass
    pids.discard(os.getpid())
    for sig, wait in ((signal.SIGTERM, 5.0), (signal.SIGKILL, 0.5)):
        vivo = False
        for p in pids:
            try:
                g = os.getpgid(p)
                if g != os.getpgid(0):
                    os.killpg(g, sig)
                else:
                    os.kill(p, sig)
                vivo = True
            except OSError:
                pass
        if not vivo:
            break
        time.sleep(wait)


def launch_seppia(alias: str, model: dict) -> tuple[bool, str]:
    global _proc, _alias, _started
    with _lock:
        vivos = seppia_pids()
        if len(vivos) > 1:
            return False, "hay varias instancias de Seppia en marcha en el servidor: detenlas antes"
        if vivos and not seppia_es_nuestro(vivos[0]):
            return False, (f"ya hay un Seppia con otra configuracion (pid {vivos[0]}): detenlo antes de arrancar el de SOMA "
                           f"(1M, {SEPPIA_QUANT}, puerto {SEPPIA_PORT})")
        if vivos or seppia_up():                              # el mismo, ya en marcha (p. ej. desde el Mac): se reutiliza
            kill_port(seppia=False)
            ok, why = relay_start()
            if ok:
                _alias, _started = alias, time.time()
                info(f"Seppia 1M ya estaba en marcha (pid {vivos[0] if vivos else '?'}): reenvio {SERVER_PORT} -> {SEPPIA_PORT}")
            return ok, why
        kill_port()                                           # lo que hubiera en el puerto del LLM (llama-server, Strata...)
        libre = vram_libre_mib()
        if 0 <= libre < SEPPIA_VRAM_MIB:
            return False, f"no hay VRAM suficiente para Seppia: {libre} MiB libres de {SEPPIA_VRAM_MIB} (nvidia-smi)"
        try:
            log_path = _home(SEPPIA_LOG)
            os.makedirs(os.path.dirname(log_path), exist_ok=True)
            log = open(log_path, "ab")
            env = dict(os.environ, CUDA_DEVICE_ORDER="PCI_BUS_ID", CUDA_VISIBLE_DEVICES=SEPPIA_GPU)
            _proc = subprocess.Popen(seppia_args(str(Path.home())), stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                     env=env, start_new_session=True)
            log.close()
        except OSError as e:
            _proc = None
            return False, f"no se pudo lanzar Seppia ({SEPPIA_BIN}): {e}"
        Path(PID_FILE).write_text(f"{_proc.pid}\n")
        _alias, _started = alias, time.time()
        ok, why = relay_start()
        if not ok:
            return False, why
    info(f"Seppia 1M lanzado (contexto {SEPPIA_CTX}, puerto {SEPPIA_PORT}), pid {_proc.pid}; reenvio {SERVER_PORT} -> {SEPPIA_PORT}")
    return True, ""


# ---------------------------------------------------------------- llama-server

def health() -> int | None:
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{SERVER_PORT}/health", timeout=2.0) as r:
            return r.status
    except urllib.error.HTTPError as e:
        if e.code != 404:
            return e.code
    except Exception:
        return None
    try:                                                      # SOMA_355_STRATA: un servidor sin /health (Strata): listo si /v1/models contesta
        with urllib.request.urlopen(f"http://127.0.0.1:{SERVER_PORT}/v1/models", timeout=3.0) as r:
            return 200 if r.status == 200 else 503
    except urllib.error.HTTPError as e:
        return 503 if e.code in (503, 404) else e.code
    except Exception:
        return 503


def loaded_model() -> str:
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{SERVER_PORT}/v1/models", timeout=3.0) as r:
            return str(json.load(r)["data"][0]["id"])
    except Exception:
        return ""


def log_tail(chars: int = 150) -> str:
    try:
        with open(LOG_FILE, "rb") as f:
            f.seek(0, 2)
            f.seek(max(0, f.tell() - 4000))
            lines = [l.strip() for l in f.read().decode("utf-8", "replace").splitlines() if l.strip()]
        return " | ".join(lines[-2:])[-chars:]
    except OSError:
        return ""


def kill_port(seppia: bool = True) -> None:
    """Para lo que escuche en el puerto del LLM: el proceso lanzado por nosotros, el del archivo de PID (ejecutar.py) o cualquier otro.
    SOMA_536_SEPPIA: tambien el reenvio a Seppia y, con seppia, el propio Seppia (ocupa la GPU)."""
    global _proc
    relay_stop()
    if seppia:
        kill_seppia()
    pids: set[int] = set()
    if _proc is not None and _proc.poll() is None:
        pids.add(_proc.pid)
    try:
        pids.add(int(Path(PID_FILE).read_text().strip()))
    except (OSError, ValueError):
        pass
    try:
        r = subprocess.run(["lsof", f"-iTCP:{SERVER_PORT}", "-sTCP:LISTEN", "-t"], capture_output=True, text=True, timeout=8)
        pids.update(int(p) for p in r.stdout.split() if p.isdigit())
    except (OSError, subprocess.SubprocessError):
        pass
    pids.discard(os.getpid())
    for sig, wait in ((signal.SIGTERM, 3.0), (signal.SIGKILL, 0.5)):
        alive = False
        for p in pids:
            try:                                              # SOMA_355_STRATA: todo su grupo (Strata arranca strata-vision aparte)
                if os.getpgid(p) == p:
                    os.killpg(p, sig)
                else:
                    os.kill(p, sig)
                alive = True
            except OSError:
                pass
        if not alive:
            break
        time.sleep(wait)
    if _proc is not None:
        try:
            _proc.wait(timeout=3)
        except subprocess.SubprocessError:
            pass
        _proc = None
    try:
        os.remove(PID_FILE)
    except OSError:
        pass


def launch(alias: str) -> tuple[bool, str]:
    global _proc, _alias, _started
    model = next((m for m in list_models() if m["id"] == alias), None)
    if model is None:
        return False, f"no hay ningun modelo llamado '{alias}' en {MODELS_DIR}"
    if model.get("motor") == "strata":                        # SOMA_355_STRATA
        return launch_strata(alias, model)
    if model.get("motor") == "seppia":                        # SOMA_536_SEPPIA
        return launch_seppia(alias, model)
    if not os.access(LLAMA_SERVER_BIN, os.X_OK):
        return False, f"no encuentro llama-server en {LLAMA_SERVER_BIN} (variable LLAMA_SERVER_BIN)"
    args = [
        LLAMA_SERVER_BIN,
        "-m", model["ruta"],
        "--alias", alias,
        "--host", "0.0.0.0",          # imprescindible: si no, la LAN recibe RST
        "--port", str(SERVER_PORT),
        "-ngl", "all",
        "--split-mode", "none",
        "--flash-attn", "on",
        "-c", str(CTX),
        "-n", str(PREDICT),
        "-np", "1",
        "-ctk", "q8_0", "-ctv", "q8_0",
        "--threads", str(THREADS),
    ]
    if model.get("mmproj"):                                   # SOMA_355_STRATA: con su proyector, el modelo ve imagenes
        args += ["--mmproj", model["mmproj"]]
    if EXTRA_ARGS:
        args += shlex.split(EXTRA_ARGS)
    with _lock:
        kill_port()
        env = dict(os.environ, CUDA_VISIBLE_DEVICES=CUDA_DEVICE)
        try:
            log = open(LOG_FILE, "wb")
            _proc = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, start_new_session=True)
            log.close()
        except OSError as e:
            _proc = None
            return False, f"no se pudo lanzar llama-server: {e}"
        Path(PID_FILE).write_text(f"{_proc.pid}\n")
        _alias, _started = alias, time.time()
    info(f"llama-server lanzado con '{alias}' ({model['archivo']}), pid {_proc.pid}")
    return True, ""


def strata_ajenos() -> list[int]:
    """SOMA_355_STRATA: procesos strata o strata-vision de este usuario que no lanzo el lanzador (p. ej. el script del Mac en el
    puerto 18081). Ocupan las GPU: lanzar otro encima acabaria sin memoria."""
    mine: set[int] = set()
    if _proc is not None and _proc.poll() is None:
        try:
            mine.add(os.getpgid(_proc.pid))
        except OSError:
            pass
    out = []
    for name in ("strata", "strata-vision"):
        try:
            r = subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", name], capture_output=True, text=True, timeout=5)
        except (OSError, subprocess.SubprocessError):
            continue
        for p in r.stdout.split():
            if not p.isdigit():
                continue
            try:
                if os.getpgid(int(p)) in mine:
                    continue
            except OSError:
                continue
            out.append(int(p))
    return out


def launch_strata(alias: str, model: dict) -> tuple[bool, str]:
    """SOMA_355_STRATA: strata serve con el perfil, escuchando en la red local en el puerto de siempre del LLM."""
    global _proc, _alias, _started
    exe = strata_bin()
    if not exe:
        return False, f"no encuentro Strata ({STRATA_BIN}) en el PATH, ~/.local/bin ni ~/bin (variable STRATA_BIN)"
    args = [exe, "serve", "--profile", model["ruta"], "--host", "0.0.0.0", "--port", str(SERVER_PORT), "--parallel", "1"]
    if STRATA_EXTRA_ARGS:
        args += shlex.split(STRATA_EXTRA_ARGS)
    with _lock:
        kill_port()                                           # lo que hubiera en el puerto (llama-server u otro Strata nuestro)
        otros = strata_ajenos()
        if otros:
            return False, ("ya hay un Strata en marcha en el servidor (pid " + ", ".join(map(str, otros[:4])) +
                           "), quiza el del Mac en el puerto 18081: detenlo primero (Control+C en su terminal)")
        env = dict(os.environ)                                # sin CUDA_VISIBLE_DEVICES: el perfil reparte las GPU
        env.pop("CUDA_VISIBLE_DEVICES", None)
        env["PATH"] = os.pathsep.join([os.path.dirname(exe), os.path.expanduser("~/.local/bin"), os.path.expanduser("~/bin"), env.get("PATH", "")])
        try:
            log = open(LOG_FILE, "wb")
            _proc = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, start_new_session=True)
            log.close()
        except OSError as e:
            _proc = None
            return False, f"no se pudo lanzar Strata: {e}"
        Path(PID_FILE).write_text(f"{_proc.pid}\n")
        _alias, _started = alias, time.time()
    info(f"Strata lanzado con '{alias}' ({os.path.basename(model['ruta'])}), pid {_proc.pid}")
    return True, ""


def status() -> dict:
    h = health()
    if h is None and seppia_model() and seppia_up():          # SOMA_536_SEPPIA: Seppia en marcha (desde el Mac) y nada en el puerto
        with _lock:
            relay_start()
        h = health()
    if h == 200:
        return {"estado": "listo", "modelo": loaded_model() or _alias, "detalle": ""}
    with _lock:
        ours = _proc is not None
        dead = ours and _proc.poll() is not None
    if h == 503 or (ours and not dead):
        return {"estado": "cargando", "modelo": _alias, "detalle": f"{int(time.time() - _started)} s" if ours else ""}
    if dead:
        return {"estado": "error", "modelo": _alias, "detalle": "el servidor del modelo ha terminado: " + (log_tail() or "sin registro")}
    return {"estado": "parado", "modelo": "", "detalle": ""}


# ---------------------------------------------------------------- SOMA_278_EMBEDDINGS: servidor de embeddings (memoria de SOMA)

def emb_bin() -> str:
    if EMB_BIN:
        return EMB_BIN
    opt = "/opt/llama.cpp/build/bin/llama-server"
    return opt if os.access(opt, os.X_OK) else LLAMA_SERVER_BIN


def emb_model() -> str:
    if EMB_MODEL:
        return EMB_MODEL if os.path.isfile(EMB_MODEL) else ""
    found = []
    for root, _dirs, files in os.walk(MODELS_DIR, followlinks=True):
        for fn in files:
            if fn.lower().endswith(".gguf") and "bge-m3" in fn.lower():
                found.append(os.path.join(root, fn))
    q8 = [f for f in found if "q8" in os.path.basename(f).lower()]
    return sorted(q8 or found)[0] if found else ""


def emb_health() -> int | None:
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{EMB_PORT}/health", timeout=2.0) as r:
            return r.status
    except urllib.error.HTTPError as e:
        return e.code
    except Exception:
        return None


def emb_log_tail(chars: int = 150) -> str:
    try:
        with open(EMB_LOG_FILE, "rb") as f:
            f.seek(0, 2)
            f.seek(max(0, f.tell() - 4000))
            lines = [l.strip() for l in f.read().decode("utf-8", "replace").splitlines() if l.strip()]
        return " | ".join(lines[-2:])[-chars:]
    except OSError:
        return ""


def emb_kill() -> None:
    """Para SOLO el servidor de embeddings (su proceso, su archivo de PID y lo que escuche en su puerto); nunca toca al del LLM."""
    global _eproc
    pids: set[int] = set()
    if _eproc is not None and _eproc.poll() is None:
        pids.add(_eproc.pid)
    try:
        pids.add(int(Path(EMB_PID_FILE).read_text().strip()))
    except (OSError, ValueError):
        pass
    try:
        r = subprocess.run(["lsof", f"-iTCP:{EMB_PORT}", "-sTCP:LISTEN", "-t"], capture_output=True, text=True, timeout=8)
        pids.update(int(p) for p in r.stdout.split() if p.isdigit())
    except (OSError, subprocess.SubprocessError):
        pass
    pids.discard(os.getpid())
    for sig, wait in ((signal.SIGTERM, 2.0), (signal.SIGKILL, 0.5)):
        alive = False
        for p in pids:
            try:
                os.kill(p, sig)
                alive = True
            except OSError:
                pass
        if not alive:
            break
        time.sleep(wait)
    if _eproc is not None:
        try:
            _eproc.wait(timeout=3)
        except subprocess.SubprocessError:
            pass
        _eproc = None
    try:
        os.remove(EMB_PID_FILE)
    except OSError:
        pass


def emb_launch() -> tuple[bool, str]:
    global _eproc, _estarted
    if EMB_PORT == SERVER_PORT:
        return False, f"el puerto de embeddings ({EMB_PORT}) es el mismo que el del LLM: cambia SOMA_EMB_PORT"
    model = emb_model()
    if not model:
        return False, f"no encuentro ningun bge-m3*.gguf bajo {MODELS_DIR} (o fija SOMA_EMB_MODEL)"
    binary = emb_bin()
    if not os.access(binary, os.X_OK):
        return False, f"no encuentro llama-server en {binary} (variable SOMA_EMB_BIN)"
    args = [binary, "-m", model, "--alias", EMB_ALIAS, "--embeddings", "--pooling", "cls", "-ngl", "0", "-c", str(EMB_CTX),
            "--threads", str(EMB_THREADS), "--host", "0.0.0.0", "--port", str(EMB_PORT)]
    if EMB_EXTRA_ARGS:
        args += shlex.split(EMB_EXTRA_ARGS)
    with _lock:
        emb_kill()
        env = dict(os.environ, CUDA_VISIBLE_DEVICES="")           # en CPU: no quita ni un MiB a las GPU del LLM
        try:
            log = open(EMB_LOG_FILE, "wb")
            _eproc = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, start_new_session=True)
            log.close()
        except OSError as e:
            _eproc = None
            return False, f"no se pudo lanzar llama-server (embeddings): {e}"
        Path(EMB_PID_FILE).write_text(f"{_eproc.pid}\n")
        _estarted = time.time()
    info(f"servidor de embeddings lanzado con {os.path.basename(model)}, pid {_eproc.pid}, puerto {EMB_PORT}")
    return True, ""


def emb_status() -> dict:
    h = emb_health()
    if h == 200:
        return {"estado": "listo", "modelo": EMB_ALIAS, "detalle": ""}
    with _lock:
        ours = _eproc is not None
        dead = ours and _eproc.poll() is not None
    if h == 503 or (ours and not dead):
        return {"estado": "cargando", "modelo": EMB_ALIAS, "detalle": f"{int(time.time() - _estarted)} s" if ours else ""}
    if dead:
        return {"estado": "error", "modelo": EMB_ALIAS, "detalle": "llama-server (embeddings) ha terminado: " + (emb_log_tail() or "sin registro")}
    return {"estado": "parado", "modelo": "", "detalle": ""}


# ---------------------------------------------------------------- HTTP

def client_allowed(addr: str) -> bool:
    try:
        ip = ipaddress.ip_address(addr.split("%")[0])
    except ValueError:
        return False
    if getattr(ip, "ipv4_mapped", None):
        ip = ip.ipv4_mapped
    return ip.is_loopback or ip.is_private or ip.is_link_local


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    server_version = "soma-lanzador"

    def _send(self, code: int, obj: dict) -> None:
        body = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def _ok(self) -> bool:
        if not client_allowed(self.client_address[0]):
            self._send(403, {"error": "el lanzador solo atiende a equipos de la red local"})
            return False
        got = self.headers.get("Authorization", "")
        if not hmac.compare_digest(got.encode(), ("Bearer " + self.server.key).encode()):
            time.sleep(1.0)                           # frena los intentos de adivinar la clave
            self._send(401, {"error": "clave del lanzador incorrecta"})
            return False
        return True

    def do_GET(self) -> None:
        if not self._ok():
            return
        if self.path == "/v1/estado":
            self._send(200, status())
        elif self.path == "/v1/embeddings/estado":
            self._send(200, emb_status())
        elif self.path == "/v1/certificado":                     # SOMA_573_IA_CIFRADA
            if not _tls_info:
                self._send(404, {"error": "este lanzador no tiene el puerto con TLS (falta tools/ia_tls.py u openssl, o SOMA_IA_TLS=0)"})
            else:
                self._send(200, _tls_info)
        elif self.path == "/v1/modelos":
            self._send(200, {"data": [dict({k: m.get(k) for k in ("id", "archivo", "gib", "motor", "vision")}, **({"defecto": True} if m.get("defecto") else {}),
                                           **({"contexto": m["contexto"]} if m.get("contexto") else {}))
                                      for m in list_models()]})   # SOMA_536_SEPPIA: el de por defecto lo dice
        else:
            self._send(404, {"error": "no existe"})

    def do_POST(self) -> None:
        try:
            n = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            n = -1
        if n < 0 or n > 4096:
            self._send(400, {"error": "peticion no valida"})
            return
        raw = self.rfile.read(n)
        if not self._ok():
            return
        if self.path == "/v1/parar":
            with _lock:
                kill_port()
            info("llama-server parado a peticion de " + self.client_address[0])
            self._send(200, {"ok": True})
            return
        if self.path == "/v1/embeddings/parar":              # SOMA_278_EMBEDDINGS
            with _lock:
                emb_kill()
            info("servidor de embeddings parado a peticion de " + self.client_address[0])
            self._send(200, {"ok": True})
            return
        if self.path == "/v1/embeddings/lanzar":
            ok, why = emb_launch()
            self._send(200 if ok else 500, {"ok": True, "modelo": EMB_ALIAS} if ok else {"error": why})
            return
        if self.path != "/v1/lanzar":
            self._send(404, {"error": "no existe"})
            return
        try:
            alias = json.loads(raw or b"{}").get("modelo", "")
        except (ValueError, AttributeError):
            alias = ""
        if not isinstance(alias, str) or not alias:
            self._send(400, {"error": "falta el modelo"})
            return
        ok, why = launch(alias)
        self._send(200 if ok else 500, {"ok": True, "modelo": alias} if ok else {"error": why})

    def log_message(self, *a) -> None:
        pass


UNIT = """[Unit]
Description=Lanzador de llama-server para SOMA
After=network-online.target

[Service]
ExecStart={python} {script}
Restart=on-failure
{env}
[Install]
WantedBy=default.target
"""


def install_service() -> int:
    unit_dir = Path.home() / ".config" / "systemd" / "user"
    unit_dir.mkdir(parents=True, exist_ok=True)
    names = ("SERVER_PORT", "SERVER_PORT_4090", "LLAMA_SERVER_BIN", "MODELS_DIR", "REMOTE_MODEL_PATH", "REMOTE_MODEL_ALIAS", "SOMA_PID_FILE",
             "SOMA_LOG_FILE", "REMOTE_CTX", "REMOTE_THREADS", "REMOTE_PREDICT", "CUDA_DEVICE", "LLAMA_EXTRA_ARGS", "SOMA_LANZADOR_PORT",
             "SOMA_LANZADOR_CLAVE", "LD_LIBRARY_PATH", "SOMA_EMB_PORT", "SOMA_EMB_BIN", "SOMA_EMB_MODEL", "SOMA_EMB_THREADS",
             "SOMA_EMB_CTX", "SOMA_EMB_EXTRA_ARGS", "SOMA_EMB_PID_FILE", "SOMA_EMB_LOG_FILE", "STRATA_BIN", "STRATA_PERFILES", "STRATA_PERFIL", "STRATA_EXTRA_ARGS",
             "SEPPIA_BIN", "SEPPIA_ROOT", "SEPPIA_MODEL", "SEPPIA_VISION", "SEPPIA_DRAFTER", "SEPPIA_QUANT", "SEPPIA_CTX", "SEPPIA_GPU",
             "SEPPIA_VRAM_MIB", "SEPPIA_PORT", "SEPPIA_ALIAS", "SEPPIA_LOG", "SEPPIA_EXTRA_ARGS", "SOMA_RELAY_PID_FILE")   # SOMA_537_SEPPIA_1M
    env = "".join(f'Environment="{n}={os.environ[n]}"\n' for n in names if n in os.environ)   # conserva la configuracion de ahora
    unit = unit_dir / "soma-lanzador.service"
    unit.write_text(UNIT.format(python=sys.executable, script=Path(__file__).resolve(), env=env))
    print(f"Servicio escrito en {unit}\n\nPara activarlo (una sola vez):\n"
          "  systemctl --user daemon-reload\n"
          "  systemctl --user enable --now soma-lanzador\n"
          f"  sudo loginctl enable-linger {os.environ.get('USER', '$USER')}     # que arranque con el equipo, sin iniciar sesion\n\n"
          f"Clave para SOMA (Ajustes > IA > Lanzador, o  llm-config lanzador clave ...):  {read_key()}")
    return 0


def update_service() -> int:
    """SOMA_412_IA_SSH: como --instalar-servicio, pero con las variables que ya tuviera el servicio (lo llama SOMA por SSH al subir
    una version nueva: no sabe las rutas de llama-server ni de los modelos que puso el Mac, y no las tiene que perder)."""
    unit = Path.home() / ".config" / "systemd" / "user" / "soma-lanzador.service"
    try:
        for line in unit.read_text().splitlines():
            line = line.strip()
            if line.startswith('Environment="') and line.endswith('"') and "=" in line[13:]:
                n, v = line[13:-1].split("=", 1)
                if n.replace("_", "").isalnum() and n not in os.environ:
                    os.environ[n] = v
    except OSError:
        pass
    return install_service()


# ---------------------------------------------------------------- SOMA_573_IA_CIFRADA: el puerto con TLS
_tls_info: dict = {}


def arranca_tls() -> None:
    """SOMA_645_GITHUB_ESTABLE: en un hilo, despues de empezar a atender por HTTP. Preparar el certificado pregunta las IP del
    equipo (en macOS, buscar el propio nombre puede tardar decenas de segundos) y ejecuta openssl: antes el lanzador ya aceptaba
    conexiones pero no contestaba hasta acabar, y la prueba de los embeddings (278) se quedaba sin respuesta en la CI de macOS."""
    if os.getenv("SOMA_IA_TLS", "1") == "0":
        return
    threading.Thread(target=_arranca_tls, daemon=True).start()


def _arranca_tls() -> None:
    try:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import ia_tls                                             # noqa: E402 (junto a este archivo)
    except ImportError:
        info("sin tools/ia_tls.py junto al lanzador: el servidor de IA solo por HTTP")
        return
    puerto = int(os.getenv("SOMA_IA_TLS_PORT", "8443"))
    try:
        ia_tls.crea_certificado(ia_tls.ips_locales())
        pem = ia_tls.CRT.read_text()
    except (SystemExit, OSError) as e:
        info(f"no se pudo preparar el certificado TLS: {e}")
        return
    def hilo() -> None:
        try:
            ia_tls.sirve(puerto, ("127.0.0.1", SERVER_PORT))
        except OSError as e:
            info(f"no puedo escuchar con TLS en el puerto {puerto}: {e}")
            _tls_info.clear()
    _tls_info.update({"pem": pem, "huella": ia_tls.huella(pem), "puerto": puerto})
    threading.Thread(target=hilo, daemon=True).start()
    info(f"TLS en el puerto {puerto} -> {SERVER_PORT} | huella SHA-256: {_tls_info['huella']} | en SOMA:  llm-config tls")


def main() -> int:
    ap = argparse.ArgumentParser(description="Lanzador de llama-server para SOMA (se ejecuta en el servidor)")
    ap.add_argument("--clave", action="store_true", help="muestra la clave y sale")
    ap.add_argument("--nueva-clave", action="store_true", help="cambia la clave y sale")
    ap.add_argument("--instalar-servicio", action="store_true", help="instala el servicio de usuario de systemd")
    ap.add_argument("--actualizar-servicio", action="store_true", help="lo mismo, conservando las variables del servicio que ya hubiera")   # SOMA_412_IA_SSH
    a = ap.parse_args()
    if a.nueva_clave:
        print(new_key())
        return 0
    if a.clave:
        print(read_key())
        return 0
    if a.actualizar_servicio:                                     # SOMA_412_IA_SSH
        return update_service()
    if a.instalar_servicio:
        return install_service()
    key = read_key()
    try:
        srv = ThreadingHTTPServer((LANZADOR_HOST, LANZADOR_PORT), Handler)
    except OSError as e:
        print(f"[LANZADOR] no puedo escuchar en el puerto {LANZADOR_PORT}: {e}", file=sys.stderr)
        return 1
    srv.key = key
    info(f"escuchando en el puerto {LANZADOR_PORT}; llama-server ira en el {SERVER_PORT}")
    info(f"modelos en {MODELS_DIR}: {len(list_models())}; llama-server: {LLAMA_SERVER_BIN}")
    em = emb_model()
    info(f"embeddings (memoria de SOMA): {os.path.basename(em) if em else 'NO hay bge-m3*.gguf'} en el puerto {EMB_PORT}")
    info(f"CLAVE para SOMA (Ajustes > IA > Lanzador, o  llm-config lanzador clave ...):  {key}")
    arranca_tls()                                                 # SOMA_573_IA_CIFRADA
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
