#!/usr/bin/env python3
"""SOMA_1326_MEMORIA_JS (y 1324, 1325): en QEMU, con el navegador de verdad: abre la pagina de fotos de tests/web/1325, pide el informe de "navegador fluidez",
cambia de motor de JavaScript y deja una captura.
    make ARCH=x86_64 && python3 tests/prueba_navegador_1326.py [captura.png]"""
import functools, http.server, os, socket, socketserver, subprocess, sys, tempfile, threading, time

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")


class H(http.server.SimpleHTTPRequestHandler):
    nombre = ""

    def log_message(self, *a): pass

    def do_GET(self): H.nombre = self.headers.get("User-Agent", H.nombre); super().do_GET()


def main():
    if not os.path.exists(ISO): print("falta", ISO); return 2
    s = socketserver.ThreadingTCPServer(("127.0.0.1", 0), functools.partial(H, directory=os.path.join(R, "tests/web/1325"))); s.daemon_threads = True
    threading.Thread(target=s.serve_forever, daemon=True).start(); u = "http://10.0.2.2:%d/fotos.html" % s.server_address[1]
    d = tempfile.mkdtemp(); raw = d + "/s.txt"; mon = d + "/m.sock"
    cmds = "@9000;navegador %s;@9000;navegador fluidez;@4000;navegador fluidez;echo CAPTURA;@4000;navegador js arbol;navegador js instrucciones;echo FIN1326" % u
    q = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", "2G", "-smp", "2", "-cdrom", ISO, "-boot", "d", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0",
                          "-fw_cfg", "name=opt/soma/cmds,string=" + cmds.replace(",", ",,"), "-serial", "file:" + raw, "-display", "none", "-monitor", "unix:%s,server,nowait" % mon, "-no-reboot"],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    lee = lambda: open(raw, "rb").read().decode("utf-8", "replace") if os.path.exists(raw) else ""
    foto = 0
    try:
        for _ in range(480):
            t = lee()
            if "CAPTURA" in t and not foto:
                foto = 1; k = socket.socket(socket.AF_UNIX); k.connect(mon); time.sleep(0.2); k.send(("screendump %s/c.ppm\n" % d).encode()); time.sleep(1.5); k.close()
            if "FIN1326" in t: break
            time.sleep(0.5)
    finally:
        q.kill()
    t = lee(); mal = 0
    for ok, que in ((H.nombre.endswith("SOMA-Browser/2.0") and "Chrome/" in H.nombre, "el nombre: " + H.nombre), ("recoger memoria: " in t, "navegador fluidez trae lo del motor"),
                    ("por instrucciones): la tarea" in t, "y dice como va el JavaScript"), ("JavaScript por el " in t and "JavaScript por instrucciones," in t, "navegador js arbol | instrucciones"), ("PANIC" not in t, "sin panico")):
        mal += not ok; print("  ok   " if ok else "  FALLO", que)
    if os.path.exists(d + "/c.ppm") and len(sys.argv) > 1:
        from PIL import Image
        Image.open(d + "/c.ppm").save(sys.argv[1])
    if mal: print(t[-3000:])
    return 1 if mal else 0


sys.exit(main())
