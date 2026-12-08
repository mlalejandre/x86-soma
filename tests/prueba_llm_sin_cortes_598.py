#!/usr/bin/env python3
"""SOMA_598_LLM_SIN_CORTES: de punta a punta en QEMU, contra un servidor compatible con OpenAI falso en el anfitrion que hace lo que
cortaba las respuestas largas:

  1. La primera respuesta llega en streaming DESPACIO: 1500 palabras durante unos 45 s, mas que el plazo de la orden "llm" (35 s). Antes
     ese plazo era de reloj: a los 35 s se devolvia lo que hubiera (o nada). Ahora es de inactividad: mientras llegan trozos no se corta.
  2. Acaba con finish_reason "length" (el servidor dejo de escribir por su limite). SOMA tiene que pedirle que siga, pasandole lo
     escrito, y juntar la segunda parte (500 palabras mas y FIN-DE-LA-HISTORIA, finish_reason "stop").
  3. Ninguna peticion lleva max_tokens (SOMA ya no pone limite) y todas van con "stream":true.
  4. llm-cortes explica la ultima llamada y llm-limites dice "sin limite".

    python3 tests/prueba_llm_sin_cortes_598.py        (necesita build/x86_64/soma.iso)
"""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
N1, N2 = 1500, 2000
PETICIONES = []
fallos = 0


def ck(ok, desc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), desc)


def bloque(sal, orden, n=0):
    partes = sal.split("[CMD] " + orden + "\n")
    return partes[n + 1].split("[CMD-FIN]")[0] if len(partes) > n + 1 else ""


def evento(texto=None, fin=None):
    d = {"choices": [{"index": 0, "delta": ({"content": texto} if texto is not None else {}), "finish_reason": fin}]}
    return ("data: " + json.dumps(d) + "\n\n").encode()


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def log_message(self, *x):
        pass

    def do_GET(self):
        b = b'{"data":[{"id":"falso"}]}'
        self.send_response(200)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        q = json.loads(self.rfile.read(n) or b"{}")
        msgs = q.get("messages", [])
        sigue = len(msgs) >= 3 and msgs[-2].get("role") == "assistant" and "Continua" in str(msgs[-1].get("content", ""))
        PETICIONES.append({"t": time.time(), "stream": q.get("stream"), "limite": [k for k in q if "max" in k and "token" in k],
                           "sigue": sigue, "previo": str(msgs[-2].get("content", "")) if sigue else ""})
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Connection", "close")
        self.end_headers()
        if not sigue:
            for i in range(0, N1, 10):                       # 150 trozos, 0,3 s entre ellos: ~45 s en total
                self.wfile.write(evento("".join(" p%d" % k for k in range(i + 1, i + 11))))
                self.wfile.flush()
                time.sleep(0.3)
            self.wfile.write(evento(None, "length"))
        else:
            self.wfile.write(evento("".join(" p%d" % k for k in range(N1 + 1, N2 + 1)) + " FIN-DE-LA-HISTORIA"))
            self.wfile.write(evento(None, "stop"))
        self.wfile.write(b"data: [DONE]\n\n")
        self.wfile.flush()


def libre():
    with socket.socket() as s:
        s.bind(("0.0.0.0", 0))
        return s.getsockname()[1]


def main():
    if not os.path.exists(ISO):
        print("falta", ISO)
        return 2
    port = libre()
    srv = ThreadingHTTPServer(("0.0.0.0", port), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory() as d:
        ordenes = [f"llm-config servidor 10.0.2.2:{port}", "llm-config modelo falso", "llm-limites",
                   "llm escribe una historia muy larga", "llm-cortes", "@5"]
        hdd, raw = d + "/hdd.img", d + "/serie.txt"
        with open(hdd, "wb") as f:
            f.truncate(64 << 20)
        a = ["qemu-system-x86_64", "-machine", "pc", "-m", "2G", "-cdrom", ISO, "-drive", f"file={hdd},format=raw,if=virtio",
             "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-vga", "std",
             "-fw_cfg", "name=opt/soma/cmds,string=big format yes;" + ";".join(ordenes),
             "-serial", f"file:{raw}", "-display", "none", "-no-reboot"]
        try:
            subprocess.run(a, timeout=int(os.environ.get("PLAZO", "260")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            pass
        sal = re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace").replace("\r", ""))
    srv.shutdown()
    ck("sin limite" in bloque(sal, "llm-limites"), "llm-limites: salida sin limite")
    ck(len(PETICIONES) == 2, "dos peticiones: la respuesta y una continuacion (%d)" % len(PETICIONES))
    ck(PETICIONES and all(p["stream"] is True for p in PETICIONES), "todas en streaming")
    ck(PETICIONES and all(not p["limite"] for p in PETICIONES), "ninguna lleva max_tokens: %s" % [p["limite"] for p in PETICIONES])
    if len(PETICIONES) == 2:
        ck(PETICIONES[1]["sigue"] and "p1500" in PETICIONES[1]["previo"] and "p1 " in PETICIONES[1]["previo"] + " ",
           "la continuacion lleva lo ya escrito y pide seguir")
    b = bloque(sal, "llm escribe una historia muy larga")
    ia = b.split("[IA]:", 1)[1].split("\n\n", 1)[0] if "[IA]:" in b else ""
    pal = re.findall(r"\bp(\d+)\b", ia)
    ck(pal == [str(k) for k in range(1, N2 + 1)], "la respuesta llega ENTERA y en orden: %d de %d palabras" % (len(pal), N2))
    ck(ia.rstrip().endswith("FIN-DE-LA-HISTORIA") and "recortada" not in ia, "con el final y sin recortes")
    ck("Error al consultar" not in b, "sin error (antes: plazo de 35 s de reloj)")
    bc = bloque(sal, "llm-cortes")
    ck("termino por si mismo" in bc and "sigue 1" in bc and "fin length" in bc and "fin stop" in bc and "lim no" in bc and "llm:" in bc,
       "llm-cortes explica las dos llamadas (length -> continuacion -> stop)")
    if fallos:
        for o in ("llm-limites", "llm-cortes"):
            print("----", o, "\n", bloque(sal, o)[:1500])
        print("---- respuesta (principio y final)\n", b[:300], "\n...\n", b[-300:])
    print("prueba_llm_sin_cortes_598:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
