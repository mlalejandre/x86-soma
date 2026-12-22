#!/usr/bin/env python3
"""SOMA_959_BANCO: el motor web de verdad (red, HTML, CSS, JavaScript, maquetacion y pintado) abre las paginas de tests/web, que se comprueban
solas. Compila tools/banco_web/motor.c con src/apps/web_page.c, web_css.c, web_layout.c, web_html.c, web_net.c, web_js_run.c, web_js_dom.c,
web_js_api.c, web_js_prelude.h, web_font.c, web_img.c y los demas web_*.c. Solo en Linux x86_64.
  python3 tests/test_motor_web_959.py [filtro] [--chrome]      --chrome: las mismas paginas en Chrome, para saber si la prueba es justa"""
import http.server, os, platform, re, shutil, subprocess, sys, threading
from pathlib import Path
R = Path(__file__).resolve().parent.parent
if platform.system() != "Linux" or platform.machine() != "x86_64" or not shutil.which(os.environ.get("HOST_CC", "gcc").split()[0]):
    print("test_motor_web_959: solo en Linux x86_64: SE OMITE"); sys.exit(0)
arg = [a for a in sys.argv[1:] if not a.startswith("--")]
subprocess.run(["sh", str(R / "tools/banco_web/motor.sh")], check=True)
MOTOR = R / "build/banco/motor"
class H(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k): super().__init__(*a, directory=str(R / "tests/web"), **k)
    def log_message(self, *a): pass
srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
B = "http://127.0.0.1:%d/" % srv.server_port
bien = mal = 0
def di(ok, n, d=""):
    global bien, mal
    if ok: bien += 1
    else: mal += 1; print("MAL", n, d)
def motor(pag, *a):
    r = subprocess.run([str(MOTOR), B + pag, *a], capture_output=True, text=True, errors="replace", timeout=120)
    return r.stdout + ("" if r.returncode == 0 else "\nSALIDA %d %s" % (r.returncode, r.stderr[-300:]))
for f in sorted((R / "tests/web").glob("[0-9]*.html")):
    if arg and arg[0] not in f.name: continue
    t = f.read_text(encoding="utf-8"); ms = (re.search(r"<!--\s*espera (\d+)", t) or [0, "300"])[1]
    if "--chrome" in sys.argv:
        c = subprocess.run(["google-chrome", "--headless=new", "--no-sandbox", "--window-size=1280,800", "--virtual-time-budget=6000", "--dump-dom", B + "marco.html?" + f.name], capture_output=True, text=True).stdout
        o = (re.search(r"RES\[(.*?)\]FIN", c, re.S) or [0, "sin respuesta"])[1]
    else: o = motor(f.name, "-q", "-t", ms, "-e", "fin()")
    di(o.strip().startswith("BIEN"), f.name, o.strip()[:1500])
if not arg or arg[0] in "959":
    d = motor("959_diagnostico.html", "-q", "-D")
    di("propiedad-inventada (x2)" in d, "css desconocido con las veces", d); di("-moz-cosa" not in d and "quotes" not in d and "user-select" not in d, "ni prefijos ajenos ni la hoja del navegador", d)
    di("CosaQueNoHay" in d and "OtraQueNoHay" in d, "apis que faltan", d); di("404 " + B + "no_existe_959.js" in d, "descargas", d); di("noExiste959 no esta definido" in d, "errores", d)
    s = (R / "src/apps/browser.c").read_text(encoding="utf-8"); di('"__diag("' in s, "el informe llega al nucleo por W3C_EVAL_RES")
    s = (R / "src/agent/shell_apps.c").read_text(encoding="utf-8"); di('"diagnostico"' in s, "la orden navegador diagnostico")
print("test_motor_web_959: %d bien, %d mal" % (bien, mal)); sys.exit(1 if mal else 0)
