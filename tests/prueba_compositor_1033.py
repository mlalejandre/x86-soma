#!/usr/bin/env python3
"""SOMA_1033_COMPOSITOR: desplazarse por una pagina larga en QEMU. Tras rodar, lo que se ve esta hecho a tiras; un clic obliga a la pagina a pintarse entera, y las dos
capturas tienen que ser iguales, punto por punto (menos donde esta el puntero, que cambia de dibujo con el clic). Con y sin cabecera fija y titulos pegajosos.

    make ARCH=x86_64 && python3 tests/prueba_compositor_1033.py          (necesita Pillow y QEMU; unos 60 s)
"""
import http.server, os, random, subprocess, sys, tempfile, threading
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent
try: from PIL import Image, ImageChops
except ImportError: print("prueba_compositor_1033: sin Pillow: SE OMITE"); sys.exit(0)

def pagina(fijos):
    r = random.Random(3); o = ["<!doctype html><meta charset=utf-8><title>largo</title><style>body{margin:0;font:15px sans-serif}#c{position:fixed;top:0;left:0;right:0;height:50px;background:#25a;color:#fff}"
        ".s{position:sticky;top:50px;background:#fd8;padding:6px}.c{margin:12px;padding:12px;border-radius:14px;box-shadow:0 4px 14px rgba(0,0,0,.4)}</style>" + ("<div id=c>Fija</div>" if fijos else "") + "<div style='height:60px'></div>"]
    for i in range(150):
        if fijos and i % 30 == 0: o.append("<div class=s>Pegajoso %d</div>" % i)
        o.append("<div class=c style='background:hsl(%d,60%%,%d%%)'><b>Bloque %d</b> %s</div>" % (r.randrange(360), r.randrange(60, 95), i, " ".join(r.choice("uno dos tres camino piedra agua viento".split()) for _ in range(r.randrange(20, 120)))))
    return ("\n".join(o) + "<script>document.onclick=function(){document.body.appendChild(document.createElement('i'))}</script>").encode()
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self): d = ((RAIZ / "tests/web/1305/cabeceras.html").read_bytes() + b"<script>document.onclick=function(){document.body.appendChild(document.createElement('i'))}</script>") if "cabeceras" in self.path else pagina("fijos" in self.path); self.send_response(200); self.send_header("Content-Type", "text/html"); self.send_header("Content-Length", str(len(d))); self.end_headers(); self.wfile.write(d)
srv = http.server.ThreadingHTTPServer(("0.0.0.0", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
mal = 0
with tempfile.TemporaryDirectory() as d:
    ent = dict(os.environ, SOMA_VIVA=d); v = [sys.executable, str(RAIZ / "tools/soma_viva.py")]
    for que in ("libre", "fijos", "cabeceras"):                            # cabeceras (SOMA_1305): transparentes, redondas, desenfocadas
        subprocess.run(v + ["arranca", "--cpu", "max", "--nucleos", "4", "--memoria", "2G", "--cmds", "navegador http://10.0.2.2:%d/%s" % (srv.server_port, que)], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=240)
        pasos = ["espera 5000", "raton 1200 700"]
        for i, n in enumerate((15, 40, -25, 90, -120)): pasos += ["rueda %d" % n, "espera 1500", "foto a%d" % i, "clic 1200 700", "espera 1200", "foto b%d" % i]
        subprocess.run(v + ["hace", "; ".join(pasos)], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=300); vistas = set()
        for i in range(5):
            A, B = (Image.open(Path(d) / ("%s%d.png" % (c, i))).convert("RGB").crop((622, 252, 1880, 1036)) for c in "ab"); [q.paste(0, (570, 440, 610, 480)) for q in (A, B)]; dif = ImageChops.difference(A, B); z = (dif.point(lambda v: 255 if v > 3 else 0) if que == "cabeceras" else dif).getbbox();      # lo transparente puede variar un nivel o dos, segun se mezcle la capa o se pinte de una vez
            vistas.add(A.tobytes())
            if z: mal += 1; print("MAL %s, parada %d: las tiras y el repintado difieren en %s" % (que, i, z))
        if len(vistas) < 4: mal += 1; print("MAL %s: la pagina no se ha movido (%d vistas distintas)" % (que, len(vistas)))
        subprocess.run(v + ["para"], env=ent, capture_output=True, timeout=60)
print("prueba_compositor_1033:", "MAL" if mal else "BIEN"); sys.exit(1 if mal else 0)
