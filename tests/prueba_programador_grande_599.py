#!/usr/bin/env python3
"""SOMA_599_PROGRAMADOR_GRANDE: en QEMU, el programador escribe un programa de Python de unos 200 KB (6000 funciones, 12 000 lineas),
mas de tres veces el tope de antes (64 KB). El modelo es un servidor compatible con OpenAI falso en el anfitrion; el programa se
comprueba de verdad (python -s en su proceso de ring 3), se escribe entero y se ejecuta.

    python3 tests/prueba_programador_grande_599.py        (necesita build/x86_64/soma.iso)
"""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
NF = 6000
PROG = "".join("def f%05d(x):\n    return x + %d\n" % (i, i) for i in range(NF)) + "print('total', f%05d(1))\n" % (NF - 1)
fallos = 0


def ck(ok, desc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), desc)


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def log_message(self, *x):
        pass

    def do_GET(self):
        b = b'{"data":[{"id":"falso"}]}'
        self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)

    def do_POST(self):
        q = json.loads(self.rfile.read(int(self.headers.get("Content-Length", "0"))) or b"{}")
        txt = json.dumps(q)
        r = "OK" if "revisor" in txt else "```python\n" + PROG + "```\n"
        self.send_response(200); self.send_header("Content-Type", "text/event-stream"); self.send_header("Connection", "close"); self.end_headers()
        for i in range(0, len(r), 4000):
            self.wfile.write(("data: " + json.dumps({"choices": [{"delta": {"content": r[i:i + 4000]}, "finish_reason": None}]}) + "\n\n").encode())
        self.wfile.write(("data: " + json.dumps({"choices": [{"delta": {}, "finish_reason": "stop"}]}) + "\n\ndata: [DONE]\n\n").encode())


def main():
    if not os.path.exists(ISO):
        print("falta", ISO)
        return 2
    with socket.socket() as s:
        s.bind(("0.0.0.0", 0)); port = s.getsockname()[1]
    srv = ThreadingHTTPServer(("0.0.0.0", port), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory() as d:
        ordenes = [f"llm-config servidor 10.0.2.2:{port}", "llm-config modelo falso",
                   "programa /workspace/grande.py un programa con muchas funciones en Python", "wc /workspace/grande.py", "python /workspace/grande.py", "coderlog", "@5"]
        hdd, raw = d + "/hdd.img", d + "/serie.txt"
        with open(hdd, "wb") as f:
            f.truncate(64 << 20)
        a = ["qemu-system-x86_64", "-machine", "pc", "-m", "2G", "-cdrom", ISO, "-drive", f"file={hdd},format=raw,if=virtio",
             "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-vga", "std",
             "-fw_cfg", "name=opt/soma/cmds,string=big format yes;" + ";".join(ordenes),
             "-serial", f"file:{raw}", "-display", "none", "-no-reboot"]
        try:
            subprocess.run(a, timeout=int(os.environ.get("PLAZO", "300")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            pass
        sal = re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace").replace("\r", ""))
    srv.shutdown()

    def bloque(o):
        p = sal.split("[CMD] " + o + "\n")
        return p[1].split("[CMD-FIN]")[0] if len(p) > 1 else ""
    bp = bloque("programa /workspace/grande.py un programa con muchas funciones en Python")
    bl = bloque("wc /workspace/grande.py")
    nums = [int(x) for x in re.findall(r"\d+", bl)]
    tam = len(PROG) if len(PROG) in nums else (max(nums) if nums else 0)
    ck(len(PROG) > 3 * 65536, "el programa pedido pasa del triple del tope de antes, 64 KB (%d bytes)" % len(PROG))
    ck(abs(tam - len(PROG)) <= 2, "se escribe entero: %d de %d bytes" % (tam, len(PROG)))
    ck("total %d" % (NF - 1 + 1) in bloque("python /workspace/grande.py"), "y se ejecuta (la ultima funcion existe)")
    ck("no cabe" not in bp, "la revision tambien recibe el programa entero (antes: la peticion no cabe)")
    if fallos:
        print("---- programa\n", bp[-1500:], "\n---- wc\n", bl[:600], "\n---- python\n", bloque("python /workspace/grande.py")[:600])
    print("prueba_programador_grande_599:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
