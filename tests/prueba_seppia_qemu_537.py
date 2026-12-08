#!/usr/bin/env python3
"""SOMA_536_SEPPIA / SOMA_537_SEPPIA_1M: de punta a punta en QEMU. En el anfitrion corren el lanzador REAL (tools/soma_lanzador.py) y el Seppia falso de
tests/test_seppia_537.py (como vLLM: solo contesta a su nombre de modelo, "Qwen4-35B-A3B"). SOMA arranca con Seppia como modelo por
defecto, lista los modelos del lanzador (Seppia el primero), lo arranca, adopta su nombre y su contexto (1M) y le pregunta.

    python3 tests/prueba_seppia_qemu_537.py        (necesita build/x86_64/soma.iso)
"""
import os
import re
import signal
import subprocess
import sys
import tempfile

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tests"))
import test_seppia_537 as T  # noqa: E402

ISO = os.path.join(R, "build", "x86_64", "soma.iso")
fallos = 0


def ck(ok, desc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), desc)


def bloque(sal, orden, n=0):
    partes = sal.split("[CMD] " + orden + "\n")
    return partes[n + 1].split("[CMD-FIN]")[0] if len(partes) > n + 1 else ""


def main():
    if not os.path.exists(ISO):
        print("falta", ISO)
        return 2
    with tempfile.TemporaryDirectory() as d:
        T.preparar(d)
        p_l, p_llm, p_s = T.libre(), T.libre(), T.libre()
        env = dict(os.environ, SOMA_LANZADOR_PORT=str(p_l), SERVER_PORT=str(p_llm), SERVER_PORT_4090=str(p_llm), SOMA_EMB_PORT=str(T.libre()),
                   MODELS_DIR=d + "/models", LLAMA_SERVER_BIN=d + "/llama-server", SOMA_LANZADOR_CLAVE=d + "/clave", SOMA_LANZADOR_HOST="127.0.0.1",
                   SOMA_PID_FILE=d + "/llm.pid", SOMA_LOG_FILE=d + "/llm.log", **T.env_seppia(d, p_s))
        srv = subprocess.Popen([sys.executable, os.path.join(R, "tools", "soma_lanzador.py")], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            if not T.escucha(p_l):
                print("el lanzador no arranca")
                return 1
            key = open(d + "/clave").read().strip()
            ordenes = ["llm-config", f"llm-config servidor 10.0.2.2:{p_llm}", f"llm-config lanzador servidor 10.0.2.2:{p_l}",
                       f"llm-config lanzador clave {key}", "llm-config lanzador modelos", "llm-config lanzar qwen4-35b-a3b", "llm-config",
                       "llm di hola", "llm-limites", "@20"]
            hdd, raw = d + "/hdd.img", d + "/serie.txt"
            with open(hdd, "wb") as f:
                f.truncate(64 << 20)
            a = ["qemu-system-x86_64", "-machine", "pc", "-m", "2G", "-cdrom", ISO, "-drive", f"file={hdd},format=raw,if=virtio",
                 "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-vga", "std",
                 "-fw_cfg", "name=opt/soma/cmds,string=big format yes;" + ";".join(ordenes),
                 "-serial", f"file:{raw}", "-display", "none", "-no-reboot"]
            try:
                subprocess.run(a, timeout=int(os.environ.get("PLAZO", "200")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            except subprocess.TimeoutExpired:
                pass
            sal = re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace").replace("\r", ""))
        finally:
            srv.send_signal(signal.SIGTERM)
            try:
                srv.wait(timeout=5)
            except subprocess.TimeoutExpired:
                srv.kill()
            subprocess.run(["pkill", "-f", d], check=False)
    b0 = bloque(sal, "llm-config")
    ck("qwen4-35b-a3b" in b0, "SOMA arranca con Seppia (qwen4-35b-a3b) como modelo por defecto")
    bm = bloque(sal, "llm-config lanzador modelos")
    ck(bm.find("qwen4-35b-a3b") >= 0 and (bm.find("nail-q4") < 0 or bm.find("qwen4-35b-a3b") < bm.find("nail-q4")), "el lanzador ofrece Seppia el primero")
    bl = bloque(sal, "llm-config lanzar qwen4-35b-a3b")
    ck("LISTO" in bl, "SOMA arranca Seppia por el lanzador y espera a que este listo")
    ck("Qwen4-35B-A3B" in bloque(sal, "llm-config", 1), "adopta el nombre con el que Seppia sirve el modelo")
    ck("eco:" in bloque(sal, "llm di hola"), "SOMA pregunta a Seppia (con temperature 1.0 y top_p 0.95) y recibe la respuesta")
    bl2 = bloque(sal, "llm-limites")
    ck("1048576 tokens" in bl2 and "automaticos" in bl2 and "salida maxima: sin limite" in bl2, "SOMA usa el contexto de 1M de Seppia (automatico) y no limita la salida (SOMA_598)")
    if fallos:
        for o in ("llm-config", "llm-config lanzador modelos", "llm-config lanzar qwen4-35b-a3b", "llm di hola", "llm-limites"):
            print("----", o, "\n", bloque(sal, o)[:600])
    print("prueba_seppia_qemu_537:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
