#!/usr/bin/env python3
"""SOMA_1113_TROZOS: un GIF en una pagina quieta, en QEMU. Solo se repinta su sitio, y lo que se ve tiene que ser siempre un cuadro entero: cada captura es igual, punto por
punto, a una de las que salen cuando un clic obliga a pintarlo todo. Suelta, con cabecera fija, bajo un velo y tras desplazarse.

    make ARCH=x86_64 && python3 tests/prueba_trozos_1113.py          (necesita Pillow y QEMU; unos 3 minutos)
"""
import http.server, io, os, subprocess, sys, tempfile, threading
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent
try: from PIL import Image, ImageDraw
except ImportError: print("prueba_trozos_1113: sin Pillow: SE OMITE"); sys.exit(0)

N = 3                                                                    # cuadros del GIF
def gif():
    fr = []
    for i in range(N):
        im = Image.new("RGB", (120, 90), [(200, 30, 30), (30, 160, 60), (40, 60, 210)][i]); d = ImageDraw.Draw(im)
        for y in range(0, 90, 6): d.line([0, y, 119, (y + 40 * i) % 90], fill=(255, 255, 255)); d.line([119, y, 0, (y + 25 * i) % 90], fill=(0, 0, 0))
        fr.append(im.convert("P", palette=Image.ADAPTIVE))
    b = io.BytesIO(); fr[0].save(b, "GIF", save_all=True, append_images=fr[1:], duration=400, loop=0); return b.getvalue()
def pagina(que):
    o = ["<!doctype html><meta charset=utf-8><title>trozos</title><style>body{margin:0;font:15px sans-serif}.g{position:relative;margin:12px;height:110px;background:#eef;border-radius:14px;box-shadow:0 4px 14px rgba(0,0,0,.4)}"
         ".g img{margin:10px 0 0 30px}.g b{position:absolute;left:60px;top:40px;color:#fff;font-size:26px;text-shadow:1px 1px 3px #000}#c{position:fixed;z-index:9;top:0;left:0;right:0;height:50px;background:#25a;color:#fff}#v{position:fixed;z-index:9;inset:0;background:#0006}</style>"]
    if que == "fija": o.append("<div id=c>Fija</div><div style='height:60px'></div>")
    if que == "velo": o.append("<div id=v></div>")
    for i in range(30): o.append("<div class=g>%s</div>" % ("<img src=/a.gif width=240 height=90><b>Encima %d</b>" % i if i % 3 == 0 else "Bloque quieto %d" % i))
    return ("\n".join(o) + "<script>document.onclick=function(){document.body.appendChild(document.createElement('i'))}</script>").encode()
G = gif()
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self): g = self.path == "/a.gif"; d = G if g else pagina(self.path[1:]); self.send_response(200); self.send_header("Content-Type", "image/gif" if g else "text/html"); self.send_header("Content-Length", str(len(d))); self.end_headers(); self.wfile.write(d)
srv = http.server.ThreadingHTTPServer(("0.0.0.0", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
mal = 0
with tempfile.TemporaryDirectory() as d:
    ent = dict(os.environ, SOMA_VIVA=d); v = [sys.executable, str(RAIZ / "tools/soma_viva.py")]
    for que in ("libre", "fija", "velo"):
        subprocess.run(v + ["arranca", "--cpu", "max", "--nucleos", "4", "--memoria", "2G", "--cmds", "navegador http://10.0.2.2:%d/%s" % (srv.server_port, que)], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=300)
        pasos = ["espera 6000", "raton 1200 700"]
        for p in range(2):
            if p: pasos += ["rueda 15", "espera 2500"]
            for i in range(10): pasos += ["foto t%d_%d" % (p, i), "espera 170"]                 # como van saliendo
            for i in range(10): pasos += ["clic 1200 700", "espera 170", "foto e%d_%d" % (p, i)]     # recien pintada entera
        subprocess.run(v + ["hace", "; ".join(pasos)], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=300)
        for p in range(2):
            S = {c: [Image.open(Path(d) / ("%s%d_%d.png" % (c, p, i))).convert("RGB").crop((622, 252, 1190, 1036)).tobytes() for i in range(10)] for c in "te"}
            T, E = set(S["t"]), set(S["e"])
            print("%s, sitio %d: %d cuadros distintos a trozos, %d enteros" % (que, p, len(T), len(E)))
            if len(T) < 2: mal += 1; print("MAL: el GIF no se mueve")
            if len(T | E) > N: mal += 1; print("MAL: han salido %d vistas distintas y el GIF tiene %d cuadros: alguna estaba a medias" % (len(T | E), N))
            if p and T & antes: mal += 1; print("MAL: la pagina no se ha movido")
            antes = T
            if os.environ.get("GUARDA"):
                import collections; C = collections.Counter(S["t"] + S["e"]); o = Path(os.environ["GUARDA"]); o.mkdir(exist_ok=True)
                for j, (b, n) in enumerate(C.most_common()): Image.frombytes("RGB", (568, 784), b).save(o / ("%s%d_%d_x%d_%s.png" % (que, p, j, n, "".join(c + "".join(str(i) for i in range(10) if S[c][i] == b) for c in "te"))))
        subprocess.run(v + ["para"], env=ent, capture_output=True, timeout=60)
print("prueba_trozos_1113:", "MAL" if mal else "BIEN"); sys.exit(1 if mal else 0)
