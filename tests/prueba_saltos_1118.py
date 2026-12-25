#!/usr/bin/env python3
"""SOMA_1118_SALTOS: adelantar y retrasar un video de MediaSource (como los de YouTube), en QEMU. Cada salto tiene que acabar, andar desde donde se pide y ensenar la imagen de
alli (cada segundo del video es de un gris distinto); tambien arrastrando (diez saltos seguidos: vale el ultimo), en pausa y al cambiar de un <video> a otro.

    make ARCH=x86_64 && python3 tests/prueba_saltos_1118.py          (necesita ffmpeg, Pillow y QEMU; un par de minutos)
"""
import http.server, os, shutil, subprocess, sys, tempfile, threading, time, urllib.parse
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent
try: from PIL import Image
except ImportError: print("prueba_saltos_1118: sin Pillow: SE OMITE"); sys.exit(0)
if not shutil.which("ffmpeg"): print("prueba_saltos_1118: sin ffmpeg: SE OMITE"); sys.exit(0)

PAG = """<!doctype html><meta charset=utf-8><title>saltos</title><body style="margin:0"><video id=v width=640 height=360></video><video id=w width=320 height=180></video><script>
var di=x=>fetch('/di?'+encodeURIComponent(x)),duerme=t=>new Promise(k=>setTimeout(k,t));
async function pon(v){var ms=new MediaSource();v.src=URL.createObjectURL(ms);await new Promise(k=>ms.onsourceopen=k);
 for(var [u,t] of [['v.mp4','video/mp4; codecs="avc1.64001e"'],['a.mp4','audio/mp4; codecs="mp4a.40.2"']]){var b=ms.addSourceBuffer(t),d=await(await fetch(u)).arrayBuffer();await new Promise(k=>{b.onupdateend=k;b.appendBuffer(d)})}ms.endOfStream();v.muted=true}
async function salta(v,t){var t0=performance.now();await new Promise(k=>{v.onseeked=k;v.currentTime=t});var a=performance.now()-t0;if(!v.paused){var c=v.currentTime;while(v.currentTime<=c+.02)await duerme(10)}return[Math.round(a),v.currentTime]}
(async function(){var v=document.getElementById('v'),w=document.getElementById('w');await pon(v);await v.play();await duerme(2000);
 for(var t of [20.05,24.5,60,55,12.2,5.01]){var r=await salta(v,t);await di('salto '+t+' '+r[0]+' '+r[1].toFixed(2));await duerme(500)}
 var t0=performance.now();for(var i=0;i<10;i++){v.currentTime=30+i*3;await duerme(50)}while(v.seeking||v.currentTime<57.02)await duerme(10);await di('arrastrar 57 '+Math.round(performance.now()-t0)+' '+v.currentTime.toFixed(2));
 v.pause();await duerme(200);r=await salta(v,33.5);await di('pausa 33.5 '+r[0]+' '+r[1].toFixed(2));await duerme(1500);await di('FOTO 33');await duerme(4000);
 await pon(w);await w.play();r=await salta(w,41.2);await di('otro 41.2 '+r[0]+' '+r[1].toFixed(2));w.pause();await duerme(1500);await di('FOTO2 41');await duerme(4000);await di('FIN')})().catch(e=>di('MAL '+e))
</script>"""
L = []
class H(http.server.SimpleHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path.startswith("/di?"): L.append(urllib.parse.unquote(self.path[4:])); self.send_response(204); self.send_header("Content-Length", "0"); self.end_headers(); return
        super().do_GET()
mal = 0
def falla(t):
    global mal; mal += 1; print("MAL:", t)
def espera(que, s):
    t = time.time()
    while time.time() - t < s:
        if any(x.startswith((que, "MAL")) for x in L): return
        time.sleep(.2)
with tempfile.TemporaryDirectory() as d:
    F = ["ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-f", "lavfi"]; M = ["-movflags", "frag_keyframe+empty_moov+default_base_moof"]
    subprocess.run(F + ["-i", "color=black:size=320x180:rate=25:duration=70", "-vf", "geq=lum='30+3*floor(T)':cb=128:cr=128", "-c:v", "libx264", "-bf", "3", "-x264-params", "keyint=125:min-keyint=125:scenecut=0", "-pix_fmt", "yuv420p"] + M + [d + "/v.mp4"], check=True)
    subprocess.run(F + ["-i", "sine=frequency=330:duration=70:sample_rate=44100", "-c:a", "aac", "-ac", "2", "-frag_duration", "5000000"] + M + [d + "/a.mp4"], check=True)
    Path(d, "p.html").write_text(PAG, encoding="utf-8")
    srv = http.server.ThreadingHTTPServer(("0.0.0.0", 0), lambda *a: H(*a, directory=d)); threading.Thread(target=srv.serve_forever, daemon=True).start()
    ent = dict(os.environ, SOMA_VIVA=d + "/q"); v = [sys.executable, str(RAIZ / "tools/soma_viva.py")]
    subprocess.run(v + ["arranca", "--cpu", "max", "--nucleos", "4", "--memoria", "3G", "--cmds", "navegador http://10.0.2.2:%d/p.html" % srv.server_port], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=300)
    def gris(nombre, x, y, seg):
        subprocess.run(v + ["hace", "foto " + nombre], env=ent, stdin=subprocess.DEVNULL, capture_output=True, timeout=60)
        p = Image.open("%s/q/%s.png" % (d, nombre)).convert("RGB").getpixel((x, y)); q = round((30 + 3 * seg - 16) * 255 / 219)
        print("%s: gris %d, el del segundo %d es %d" % (nombre, p[0], seg, q))
        if abs(p[0] - q) > 1: falla("la imagen no es la del segundo %d" % seg)
    espera("FOTO 33", 120); gris("uno", 900, 400, 33)
    espera("FOTO2", 60); gris("dos", 1300, 550, 41)
    espera("FIN", 30); subprocess.run(v + ["para"], env=ent, capture_output=True, timeout=60)
for x in L:
    print(" ", x); k = x.split()
    if k[0] == "MAL": falla(x)
    if len(k) == 4 and not (float(k[1]) - .3 <= float(k[3]) <= float(k[1]) + 1.5): falla("%s: esta en %s" % (k[0], k[3]))
    if len(k) == 4 and k[0] != "arrastrar" and int(k[2]) > 3000: falla("%s %s tarda %s ms" % tuple(k[:3]))
if "FIN" not in L: falla("no acaba: se ha quedado en %r" % (L[-1:] or "el principio"))
print("prueba_saltos_1118:", "MAL" if mal else "BIEN"); sys.exit(1 if mal else 0)
