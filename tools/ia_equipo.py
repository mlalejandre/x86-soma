#!/usr/bin/env python3
"""SOMA_410_IA_EQUIPO: la IA para SOMA en un equipo real (el ThinkPad que arranca del pendrive).

En QEMU, ejecutar.py arranca llama-server en el servidor por SSH (tools/llm_server.py) y lo para al salir. En el portatil no hay
nadie que lo haga: SOMA se lo pide al lanzador del servidor (tools/soma_lanzador.py, puerto 8086), que necesita su clave. Esto:

  1. comprueba que hay SSH con el servidor (el mismo que usa ejecutar.py: SERVER_USER@SERVER_IP);
  2. sube tools/soma_lanzador.py a ~/.local/share/soma/ y lo deja como servicio de usuario de systemd (con las mismas rutas de
     llama-server y de los modelos que usa ejecutar.py: las variables de entorno que tengas puestas en el Mac se le pasan);
     si systemd de usuario no va, lo arranca con nohup;
  3. intenta que arranque solo con el servidor (loginctl enable-linger, si sudo no pide contrasena; si no, dice la orden);
  4. lee su clave y comprueba desde aqui que el lanzador responde con ella;
  5. devuelve lo que va en IA.TXT del pendrive (SOMA lo importa al arrancar y lo deja en blanco).

    python3 tools/ia_equipo.py            prepara el servidor y muestra la clave   (o: python ejecutar.py --preparar-ia)
"""
from __future__ import annotations

import json
import os
import shlex
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import llm_server as L  # noqa: E402

RAIZ = Path(__file__).resolve().parent.parent
LANZADOR = RAIZ / "tools" / "soma_lanzador.py"
REMOTO = "$HOME/.local/share/soma/soma_lanzador.py"
LANZADOR_PORT = int(os.getenv("SOMA_LANZADOR_PORT", "8086"))
ALFABETO = set("abcdefghjkmnpqrstuvwxyz23456789")
IA_TXT_TAM = 4096                        # SOMA lo reescribe en su sitio: tiene que tener al menos 4 KiB
# las mismas que conserva soma_lanzador.py --instalar-servicio
VARIABLES = ("SERVER_PORT", "SERVER_PORT_4090", "LLAMA_SERVER_BIN", "MODELS_DIR", "REMOTE_MODEL_PATH", "REMOTE_MODEL_ALIAS", "SOMA_PID_FILE",
             "SOMA_LOG_FILE", "REMOTE_CTX", "REMOTE_THREADS", "REMOTE_PREDICT", "CUDA_DEVICE", "LLAMA_EXTRA_ARGS", "SOMA_LANZADOR_PORT",
             "LD_LIBRARY_PATH", "SOMA_EMB_PORT", "SOMA_EMB_BIN", "SOMA_EMB_MODEL", "SOMA_EMB_THREADS", "SOMA_EMB_CTX",
             "SOMA_EMB_EXTRA_ARGS", "STRATA_BIN", "STRATA_PERFILES", "STRATA_PERFIL", "STRATA_EXTRA_ARGS",
             "SEPPIA_BIN", "SEPPIA_ROOT", "SEPPIA_MODEL", "SEPPIA_VISION", "SEPPIA_DRAFTER", "SEPPIA_QUANT", "SEPPIA_CTX", "SEPPIA_GPU",
             "SEPPIA_VRAM_MIB", "SEPPIA_PORT", "SEPPIA_ALIAS", "SEPPIA_LOG", "SEPPIA_EXTRA_ARGS", "SOMA_RELAY_PID_FILE")   # SOMA_537_SEPPIA_1M


def _ssh(cmd: str, timeout: int = 60) -> subprocess.CompletedProcess:
    return L.run_ssh(cmd, timeout=timeout)


def _scp(local: Path, remoto: str) -> subprocess.CompletedProcess:
    return subprocess.run(["scp", "-q", "-o", "ConnectTimeout=4", "-o", "BatchMode=yes", str(local), f"{L.SERVER_USER}@{L.SERVER_IP}:{remoto}"],
                          capture_output=True, text=True, timeout=60, check=False)


def clave_valida(k: str) -> bool:
    return len(k) >= 8 and set(k) <= ALFABETO


def lanzador_responde(clave: str, ip: str | None = None, puerto: int | None = None) -> tuple[int, str]:
    """(codigo HTTP de /v1/estado con la clave, estado); 0 si no responde"""
    url = f"http://{ip or L.SERVER_IP}:{puerto or LANZADOR_PORT}/v1/estado"
    req = urllib.request.Request(url, headers={"Authorization": f"Bearer {clave}"})
    try:
        with urllib.request.urlopen(req, timeout=4) as r:
            return r.status, json.loads(r.read().decode("utf-8", "replace") or "{}").get("estado", "")
    except urllib.error.HTTPError as e:
        return e.code, ""
    except Exception:
        return 0, ""


def ia_txt(servidor: str, clave: str, modelo: str = "") -> bytes:
    """el IA.TXT de la particion SISTEMA: texto, CRLF, relleno con saltos de linea hasta 4 KiB"""
    t = ("# IA.TXT - lo escribe ejecutar.py al grabar el pendrive (SOMA_410). SOMA lo importa al arrancar (Ajustes > IA queda\r\n"
         "# configurado con el servidor de la red local y la clave de su lanzador) y lo deja en blanco. No lo compartas.\r\n"
         f"servidor={servidor}\r\nclave-lanzador={clave}\r\n" + (f"modelo={modelo}\r\n" if modelo else "")).encode()
    if len(t) > IA_TXT_TAM:
        raise ValueError("IA.TXT no cabe en 4 KiB")
    return t + b"\n" * (IA_TXT_TAM - len(t))


def preparar(log=print, ssh=_ssh, scp=_scp, responde=lanzador_responde, espera_s: float = 20.0) -> dict | None:
    """Deja el lanzador en marcha en el servidor. Devuelve {"servidor", "clave", "modelo", "avisos"} o None (y explica por que)."""
    destino = f"{L.SERVER_USER}@{L.SERVER_IP}"
    log(f"IA del equipo real: preparando el lanzador en {destino} (SSH) ...")
    try:
        r = ssh("exit", 15)
    except Exception as e:                                   # noqa: BLE001
        r = subprocess.CompletedProcess([], 255, "", str(e))
    if r.returncode != 0:
        log(f"  No hay SSH sin contrasena con {destino}: {r.stderr.strip()[:200]}")
        log(f"  Para arreglarlo una vez:  ssh-copy-id {destino}   (o SERVER_USER / SERVER_IP si el servidor es otro).")
        return None
    r = ssh("mkdir -p \"$HOME/.local/share/soma\" && command -v python3 >/dev/null && echo ok", 20)
    if "ok" not in r.stdout:
        log("  El servidor no tiene python3 (hace falta para el lanzador).")
        return None
    r = scp(LANZADOR, ".local/share/soma/soma_lanzador.py")
    if r.returncode != 0:
        log(f"  No se pudo copiar el lanzador al servidor: {r.stderr.strip()[:200]}")
        return None
    if scp(LANZADOR.parent / "ia_tls.py", ".local/share/soma/ia_tls.py").returncode != 0:   # SOMA_573_IA_CIFRADA: el puerto con TLS
        log("  (no se pudo copiar ia_tls.py: el servidor de IA ira solo por HTTP)")
    env = " ".join(f"{n}={shlex.quote(os.environ[n])}" for n in VARIABLES if n in os.environ)
    avisos = []
    r = ssh(f"cd \"$HOME\" && env {env} python3 {REMOTO} --instalar-servicio >/dev/null && systemctl --user daemon-reload && "
            f"systemctl --user enable soma-lanzador >/dev/null 2>&1; systemctl --user restart soma-lanzador && echo servicio", 60)
    if "servicio" in r.stdout:
        log("  Lanzador instalado como servicio de usuario (soma-lanzador) y reiniciado con esta version.")
        r = ssh("loginctl show-user \"$USER\" -p Linger 2>/dev/null", 20)
        if "Linger=yes" not in r.stdout:
            r = ssh("sudo -n loginctl enable-linger \"$USER\" 2>/dev/null && echo linger", 20)
            if "linger" in r.stdout:
                log("  Activado: arrancara solo cada vez que se encienda el servidor.")
            else:
                avisos.append(f"Para que el lanzador arranque solo al encender el servidor (sin iniciar sesion), una vez en el servidor: "
                              f"sudo loginctl enable-linger {L.SERVER_USER}")
    else:
        log(f"  systemd de usuario no disponible ({(r.stderr or r.stdout).strip()[:120]}): se arranca con nohup (hasta que se reinicie el servidor).")
        ssh(f"pkill -f 'share/soma/soma_lanzador.py' >/dev/null 2>&1; cd \"$HOME\" && env {env} nohup python3 {REMOTO} "
            f">/tmp/soma-lanzador.log 2>&1 </dev/null & echo lanzado", 20)
        avisos.append("El lanzador va con nohup: tras reiniciar el servidor hay que volver a ejecutar python ejecutar.py --preparar-ia "
                      "(o instalar el servicio de systemd de usuario).")
    r = ssh(f"python3 {REMOTO} --clave", 20)
    clave = r.stdout.strip().splitlines()[-1].strip() if r.stdout.strip() else ""
    if not clave_valida(clave):
        log(f"  No se pudo leer la clave del lanzador: {(r.stderr or r.stdout).strip()[:200]}")
        return None
    fin = time.time() + espera_s
    st, estado = responde(clave)
    while st != 200 and time.time() < fin:
        time.sleep(1.0)
        st, estado = responde(clave)
    if st != 200:
        why = {0: "no responde (un cortafuegos en el servidor? puerto %d)" % LANZADOR_PORT, 401: "no acepta la clave", 403: "rechaza a este equipo"}
        log(f"  El lanzador {why.get(st, f'responde {st}')}: SOMA no podra arrancar modelos hasta arreglarlo.")
        avisos.append(f"Desde este equipo el lanzador de {L.SERVER_IP}:{LANZADOR_PORT} {why.get(st, f'responde {st}')}.")
    else:
        log(f"  El lanzador responde en {L.SERVER_IP}:{LANZADOR_PORT} (llama-server: {estado or '?'}).")
    for a in avisos:
        log("  AVISO: " + a)
    modelo = L.DEFAULT_ALIAS                                          # SOMA_536_SEPPIA: Seppia, si el servidor lo tiene
    try:
        if ssh(f"[ -x \"{L.seppia_bin_sh()}\" ] && echo SI", 15).stdout.strip().endswith("SI"):
            modelo = L.SEPPIA_ALIAS
    except Exception:
        pass
    return {"servidor": f"http://{L.SERVER_IP}:{L.SERVER_PORT}", "clave": clave, "modelo": modelo, "avisos": avisos,
            "responde": st == 200}


def main() -> int:
    d = preparar()
    if not d:
        return 1
    print("\n" + "=" * 72)
    print(f"Clave del lanzador para SOMA:   {d['clave']}")
    print("=" * 72)
    print("Al grabar el pendrive (python ejecutar.py -> t480s-usb) va sola en IA.TXT y SOMA la importa al arrancar.")
    print(f"A mano: Ajustes > IA > Local / red: servidor {d['servidor']}, Lanzador = la clave, y Arrancar servidor.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
