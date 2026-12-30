#!/usr/bin/env python3
"""SOMA_1336_ZOOM_ENTERO: ampliar una pagina con los dedos (o con el zoom) no debe cambiarla: tiene que verse igual, mas grande.
Pinta cada pagina al 100 % y ampliada al 200 %, reduce la segunda a la mitad y cuenta en que parte de la ventana no coinciden.
Lo que no coincide es algo que no ha crecido con lo demas (una medida fija que no lleva el zoom) o algo que la pagina ha movido
por su cuenta al ampliar.

    sh tools/banco_web/motor.sh
    python3 tools/banco_web/pinza.py sitios.txt [--zoom 200] [--guarda carpeta]     webs grabadas: una linea por web, "direccion carpeta" (las de tools/banco_web/velocidad.py)
    python3 tools/banco_web/pinza.py tests/web/*/*.html                             o paginas sueltas

Con cada pagina se hace tambien dos veces la del 100 %: lo que cambia entre esas dos es lo que la pagina mueve sola (un carrusel,
un reloj) y no cuenta. Unos pocos puntos por ciento son el redondeo de las letras; mas de eso hay que mirarlo (--guarda deja las
dos imagenes juntas). Necesita Pillow."""
import argparse, os, subprocess, sys, tempfile
try: from PIL import Image, ImageChops, ImageFilter
except ImportError: print("hace falta Pillow (pip install pillow)"); sys.exit(2)
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); M = os.path.join(R, "build", "banco", "motor")
ap = argparse.ArgumentParser(); ap.add_argument("que", nargs="+"); ap.add_argument("--zoom", type=int, default=200); ap.add_argument("--guarda"); ap.add_argument("--espera", type=int, default=0); a = ap.parse_args()
if not os.path.exists(M): print("falta el banco: sh tools/banco_web/motor.sh"); sys.exit(2)
W, H = 1200, 800; tmp = tempfile.mkdtemp()
def foto(u, carpeta, nombre, *z):
    f = os.path.join(tmp, nombre)
    if os.path.exists(f): os.remove(f)
    t = str(a.espera or (4000 if carpeta else 700))
    try: subprocess.run([M, u, "-w", str(W), "-h", str(H), "-t", t, "-q", *z, "-o", f, "-t", "600", "-o", f], env=dict(os.environ, **({"BANCO_REPITE": carpeta} if carpeta else {})), capture_output=True, timeout=180)
    except subprocess.TimeoutExpired: return None
    try: return Image.open(f).convert("RGB")
    except Exception: return None
def dif(x, y):
    d = ImageChops.difference(x.filter(ImageFilter.BoxBlur(2)), y.filter(ImageFilter.BoxBlur(2))).convert("L").point(lambda v: 255 if v > 48 else 0)
    return 100.0 * d.histogram()[255] / (d.size[0] * d.size[1])
casos = []
for q in a.que:
    if q.endswith(".txt"):
        for l in open(q):
            p = l.split()
            if len(p) >= 2 and os.path.isdir(p[1]): casos.append((p[0], p[1], os.path.basename(p[1])))
    else: casos.append(("file://" + os.path.abspath(q), None, "/".join(q.split("/")[-2:])))
if a.guarda: os.makedirs(a.guarda, exist_ok=True)
k = a.zoom / 100.0; cw, ch = int(W / k), int(H / k); mal = 0
for u, carpeta, n in casos:
    x = foto(u, carpeta, "a.ppm"); x2 = foto(u, carpeta, "a2.ppm"); y = foto(u, carpeta, "b.ppm", "-Z", "%d,0,0" % a.zoom)
    if not x or not x2 or not y: print("%-44s sin imagen" % n[:44], flush=True); continue
    q = x.crop((0, 0, cw, ch)); yr = y.resize((cw, ch), Image.BOX); ruido = dif(q, x2.crop((0, 0, cw, ch))); d = dif(q, yr); distinta = d > ruido + 6; mal += distinta
    print("%-44s sola %5.1f %%   ampliada %5.1f %%  %s" % (n[:44], ruido, d, "DISTINTA" if distinta else ""), flush=True)
    if a.guarda and d > ruido + 3:
        c = Image.new("RGB", (cw * 2 + 10, ch), (255, 0, 255)); c.paste(q, (0, 0)); c.paste(yr, (cw + 10, 0)); c.save(os.path.join(a.guarda, n.replace("/", "_") + ".png"))
print("%d paginas, %d distintas" % (len(casos), mal)); sys.exit(1 if mal else 0)
