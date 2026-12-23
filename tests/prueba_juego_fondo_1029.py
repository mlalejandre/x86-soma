#!/usr/bin/env python3
"""SOMA_1029_JUEGO_FLUIDO: un juego de Mega Drive con una pagina animada detras, en QEMU con 4 nucleos: cuantos cuadros por segundo llegan a la ventana y
cuanto se lleva el navegador del escritorio, sin pagina y con ella. No esta en make test: tarda unos minutos y las cifras dependen de la maquina.
    make ARCH=x86_64 && python3 tests/prueba_juego_fondo_1029.py [--iso otra.iso]"""
import functools, http.server, os, re, subprocess, sys, tempfile, threading
from pathlib import Path
R = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(R / "tests")); import prueba_consolas_577 as pc
iso = sys.argv[sys.argv.index("--iso") + 1] if "--iso" in sys.argv else str(R / "build/soma.iso"); D = tempfile.mkdtemp(); rom = D + "/juego.md"; pc.rom_md(rom)
(Path(D) / "index.html").write_text("""<!doctype html><meta charset=utf-8><title>animada</title><style>.c{float:left;width:120px;height:60px;margin:4px;color:#fff}</style><div id=r></div><script>
var d=[];for(var i=0;i<120;i++){var e=document.createElement('div');e.className='c';r.appendChild(e);d.push(e)}
var n=0;setInterval(function(){n++;for(var i=0;i<120;i++){d[i].style.background='hsl('+((n*7+i*9)%360)+',70%,45%)';d[i].textContent=n+i}},33);</script>""")
class H(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
h = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(H, directory=D)); threading.Thread(target=h.serve_forever, daemon=True).start()
def mide(web):
    env = dict(os.environ, SOMA_VIVA=D + "/viva"); S = [sys.executable, str(R / "tools/soma_viva.py")]; o = "@5000;" + ("navegador http://10.0.2.2:%d/;" % h.server_port if web else "") + "@9000;megadrive qemu;@6000;megadrive medir;escritorio medir;@20000;megadrive medir;escritorio medir"
    subprocess.run(S + ["arranca", "--iso", iso, "--cpu", "max", "--nucleos", "4", "--memoria", "3G", "--extra", "-fw_cfg name=opt/soma/rom,file=" + rom, "--cmds", o, "--tras", "7" if web else "6"], env=env, stdout=subprocess.DEVNULL, timeout=500)
    s = subprocess.run(S + ["serie", "90"], env=env, capture_output=True, text=True, errors="replace").stdout; subprocess.run(S + ["para"], env=env, stdout=subprocess.DEVNULL)
    f = re.findall(r"(\d+) dibujados por segundo", s); v = re.findall(r"Navegador\s+(\d+) veces, media [\d,]+ ms, peor [\d,]+ ms, en total ([\d,]+) ms", s); return int(f[-1]) if f else -1, v[-1] if v else ("0", "0")
a = mide(0); b = mide(1); print("sin pagina detras: %d cuadros por segundo\ncon la animada:    %d cuadros por segundo; el navegador, pintado %s veces (%s ms)" % (a[0], b[0], *b[1]))
bien = a[0] > 0 and b[0] >= a[0] * 7 // 10; print("bien" if bien else "MAL: la pagina de detras le quita mas de un 30 %"); sys.exit(not bien)
