#!/usr/bin/env python3
"""SOMA_1297_RITMO: como de fluido va el navegador con paginas de todo tipo: cuadros por segundo de lo que se mueve, lo que cuesta mover el raton y lo que cuesta
desplazarse. El motor es el de verdad y pinta como en el equipo (sin SSE donde alli no lo hay: ENTEROS=1).

  python3 tools/banco_web/fluidez.py [filtro]                 las paginas de abajo, que se escriben solas
  python3 tools/banco_web/fluidez.py webs [filtro]            las webs grabadas con velocidad.py graba (raton y desplazamiento)
  python3 tools/banco_web/fluidez.py ... --guarda antes.json  ; (parche) ;  ... --compara antes.json

  cuadros/s   lo que se ha llegado a pintar por segundo (60 es el tope)      pagina, pintar   ms de procesador por cuadro (el script y los estilos; pintar)
  raton       ms por cada movimiento del raton por la pagina: media, 95 %    tira   ms de pintar los 160 puntos que asoman al desplazarse"""
import http.server, json, os, re, subprocess, sys, tempfile, threading, time
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent; M = Path(os.environ.get("SOMA_MOTOR", R / "build/banco_ent/motor"))      # SOMA_MOTOR: el de otra carpeta, para comparar
BASE = """<!doctype html><meta charset=utf-8><title>%s</title><style>*{box-sizing:border-box}body{margin:0;font:16px Arial;color:#222;background:#f4f4f6}header{background:linear-gradient(90deg,#246,#48a);
color:#fff;padding:18px 30px;position:sticky;top:0}main{max-width:900px;margin:20px auto;padding:0 20px}.t{background:#fff;border-radius:10px;box-shadow:0 4px 14px #0003;padding:16px 20px;margin:16px 0}
button{padding:10px 18px;border-radius:6px;border:1px solid #888;background:#eee;transition:background .3s,transform .3s}button:hover{background:#cde;transform:scale(1.05)}</style><header>%s</header><main>%s</main>
<script>function raf(f){var n=0;(function g(){f(++n);requestAnimationFrame(g)})()}
%s</script>"""
P = "<p>El navegador va colocando cada palabra en su renglon y cada caja en su sitio, y al moverse algo tiene que volver a mirar lo que ha cambiado, y solo eso.</p>"
T = "".join("<div class=t><h3>Tarjeta %d</h3>%s<button>Pulsar %d</button></div>" % (i, P, i) for i in range(12))
L = "<canvas id=c width=1200 height=700 style='width:100%'></canvas>"; X = "var x=c.getContext('2d');"
# un periodico: muchas cajas y reglas :hover que cuelgan de sitios grandes, como en las webs de verdad
NOT = "<style>.sec:hover .mas{color:#c00}.pieza:hover h3 a{text-decoration:underline}.pieza:hover .foto{opacity:.9}.menu li:hover>ul{display:block}.menu ul{display:none;position:absolute;background:#fff}div:hover>.pista{visibility:visible}.pista{visibility:hidden}</style>" + \
    "<ul class=menu>" + "".join("<li>Seccion %d<ul>%s</ul></li>" % (i, "".join("<li><a href=#>Apartado %d</a></li>" % j for j in range(12))) for i in range(10)) + "</ul>" + \
    "".join("<div class=sec><h2>Bloque %d <a class=mas href=#>mas</a></h2>%s</div>" % (s, "".join("<div class=pieza><div class=foto style='height:40px;background:#%03x'></div><h3><a href=#>Titular %d</a></h3><p>Una <b>entradilla</b> con <i>letra</i> y <span>trozos</span></p><span class=pista>!</span></div>" % (0x357 + i * 7, i) for i in range(60))) for s in range(8))
PAGINAS = {
    "reposo_animacion_css": ("<style>@keyframes g{to{transform:rotate(360deg)}}#g{width:120px;height:120px;background:#c33;animation:g 2s linear infinite;margin:30px}</style><div class=t><div id=g></div></div>" + T, ""),
    "css_bloque_grande": ("<style>@keyframes p{50%{transform:scale(1.03);opacity:.7}}#w{animation:p 2s infinite}</style><div id=w>" + T + "</div>", ""),
    "css_degradado": ("<style>@keyframes b{to{background-position:400px 0}}body{background:linear-gradient(120deg,#135,#a37,#135);background-size:400px 100%;animation:b 4s linear infinite}</style>" + T, ""),
    "css_filtro": ("<style>#w{filter:drop-shadow(0 8px 12px #0008)}</style><div id=w class=t style='width:600px;height:400px'><h2 id=k>0</h2>" + P * 3 + "</div>" + T, "raf(function(n){k.textContent='Cuenta '+n})"),
    "css_dialogo_desenfocado": ("<style>#m{position:fixed;inset:0;backdrop-filter:blur(8px);background:#0004;display:flex;align-items:center;justify-content:center}#d{background:#fff;padding:40px;border-radius:12px;box-shadow:0 20px 60px #0008}</style>" + T + "<div id=m><div id=d><h2 id=k>0</h2></div></div>", "raf(function(n){k.textContent='Cuenta '+n})"),
    "dom_contador": ("<div class=t><h2 id=k>0</h2><div id=b style='height:12px;background:#48a;width:0'></div></div>" + T, "raf(function(n){k.textContent='Cuenta: '+n;b.style.width=(n%300)+'px'})"),
    "dom_arrastre": ("<style>#a{position:absolute;left:0;top:120px;width:260px;padding:20px;background:#fff;border-radius:12px;box-shadow:0 10px 30px #0006}</style>" + T + "<div id=a>Ventana que se arrastra<br>con sombra</div>", "raf(function(n){a.style.left=(100+300*Math.sin(n/30))+'px';a.style.top=(200+100*Math.cos(n/30))+'px'})"),
    "dom_lista": ("<ul id=l>" + "".join("<li class=it>Elemento numero %d de la lista</li>" % i for i in range(1500)) + "</ul>", "var E=document.querySelectorAll('.it');raf(function(n){var s=String(n%10);for(var i=0;i<E.length;i++)E[i].style.display=E[i].textContent.indexOf(s)>=0?'':'none'})"),
    "dom_recoloca": ("<div id=z style='height:20px'></div>" + NOT, "raf(function(n){z.style.height=(20+n%40)+'px'})"),
    "svg_circulos": ("<svg viewBox='0 0 800 500' style='width:100%'>" + "".join("<circle cx=%d cy=%d r=14 fill='hsl(%d,70%%,55%%)' stroke='#000'/>" % (40 + i % 20 * 38, 40 + i // 20 * 45, i * 3) for i in range(200)) + "</svg>", "var C=document.querySelectorAll('circle');raf(function(n){for(var i=0;i<C.length;i++)C[i].setAttribute('r',10+6*Math.sin(n/10+i))})"),
    "lienzo_juego": (L, X + "var B=[];for(var i=0;i<150;i++)B.push([Math.random()*1200,Math.random()*700,Math.random()*4-2,Math.random()*4-2,5+Math.random()*15,'hsl('+i*2+',70%,50%)']);raf(function(n){x.fillStyle='#113';x.fillRect(0,0,1200,700);B.forEach(function(b){b[0]+=b[2];b[1]+=b[3];if(b[0]<0||b[0]>1200)b[2]=-b[2];if(b[1]<0||b[1]>700)b[3]=-b[3];x.beginPath();x.arc(b[0],b[1],b[4],0,6.283);x.fillStyle=b[5];x.fill()});x.fillStyle='#fff';x.font='20px Arial';x.fillText('cuadro '+n,20,30)})"),
    "lienzo_particulas": (L, X + "var B=[];for(var i=0;i<1500;i++)B.push([Math.random()*1200,Math.random()*700,Math.random()*4-2,Math.random()*4-2]);raf(function(){x.fillStyle='rgba(0,0,20,.25)';x.fillRect(0,0,1200,700);x.fillStyle='#fc6';for(var i=0;i<B.length;i++){var b=B[i];b[0]+=b[2];b[1]+=b[3];if(b[0]<0||b[0]>1200)b[2]=-b[2];if(b[1]<0||b[1]>700)b[3]=-b[3];x.beginPath();x.arc(b[0],b[1],3,0,6.283);x.fill()}})"),
    "lienzo_sombras": (L, X + "raf(function(n){var g=x.createLinearGradient(0,0,1200,700);g.addColorStop(0,'#135');g.addColorStop(1,'#a37');x.fillStyle=g;x.fillRect(0,0,1200,700);x.shadowColor='#000a';x.shadowBlur=20;x.shadowOffsetY=8;for(var i=0;i<12;i++){x.fillStyle='hsl('+i*30+',80%,60%)';x.beginPath();x.roundRect(60+i*90,200+80*Math.sin(n/20+i),70,200,12);x.fill()}x.shadowColor='transparent'})"),
    "lienzo_sprites": (L, X + "var s=document.createElement('canvas');s.width=s.height=64;var y=s.getContext('2d');y.fillStyle='#e44';y.beginPath();y.arc(32,32,30,0,7);y.fill();y.fillStyle='#fff';y.fillRect(20,20,8,8);raf(function(n){x.clearRect(0,0,1200,700);for(var i=0;i<400;i++){x.save();x.translate((i*37+n*2)%1200,(i*53)%700);x.rotate(n/30+i);x.drawImage(s,-32,-32);x.restore()}})"),
    "lienzo_texto": (L, X + "raf(function(n){x.fillStyle='#fff';x.fillRect(0,0,1200,700);x.fillStyle='#222';x.font='16px Arial';for(var i=0;i<40;i++)x.fillText('Fila '+i+' de la tabla con algo de texto y numeros '+(n+i)+' y mas texto para llenar la linea entera',20,20+i*17)})"),
    "lienzo_puntos_js": (L.replace("1200", "640").replace("700", "400"), X + "var d=x.createImageData(640,400),p=d.data;raf(function(n){for(var i=0,y=0;y<400;y++)for(var X=0;X<640;X++,i+=4){var v=(X+y+n)&255;p[i]=v;p[i+1]=X&255;p[i+2]=y&255;p[i+3]=255}x.putImageData(d,0,0)})"),
    # una foto incrustada (data:) de varios megas de la que se pinta un trozo muchas veces, y un lienzo mayor que su sitio, con giro, recorte y sombra
    "lienzo_foto_incrustada": (L, X + "var s=document.createElement('canvas');s.width=s.height=600;var y=s.getContext('2d'),d=y.createImageData(600,600),v=1;for(var i=0;i<d.data.length;i++)d.data[i]=i%4==3?255:(v=v*16807%2147483647)&255;y.putImageData(d,0,0);var f=new Image();f.onload=function(){raf(function(n){for(var i=0;i<20;i++)x.drawImage(f,i*7,n%50,48,48,i*50,100,48,48)})};f.src=s.toDataURL()"),
    "lienzo_grande": ("<canvas id=c width=1400 height=1400 style='width:600px;display:block;margin:auto;filter:drop-shadow(0 13px 10px #0006)'></canvas>", X + "var s=document.createElement('canvas');s.width=s.height=1000;var y=s.getContext('2d');for(var i=0;i<400;i++){y.fillStyle='hsl('+i*7+',60%,50%)';y.beginPath();y.arc(500+450*Math.cos(i),500+450*Math.sin(i*1.7),40,0,7);y.fill()}raf(function(n){x.setTransform(1,0,0,1,0,0);x.clearRect(0,0,1400,1400);x.translate(700,700);x.save();x.beginPath();x.arc(0,0,690,0,7);x.clip();x.rotate(n/60);x.drawImage(s,-700,-700,1400,1400);x.restore();x.rotate(-n/60);x.drawImage(s,-400,-400,800,800)})"),
    # SOMA_1301: un lienzo que llena la pagina y del que cada vez cambia poco: un reloj, un tablero, un editor
    "lienzo_poco": ("<canvas id=c width=1400 height=900 style='width:100%;border-radius:12px'></canvas>", X + "for(var i=0;i<900;i++){x.fillStyle='hsl('+i*7+',50%,60%)';x.fillRect(i%40*35,(i/40|0)*39,33,37)}raf(function(n){x.fillStyle='#fff';x.fillRect(600,400,150,40);x.fillStyle='#222';x.font='24px Arial';x.fillText('Van '+n,610,430)})"),
    "lienzo_borra_y_repite": ("<canvas id=c width=1400 height=900 style='width:100%'></canvas>", X + "raf(function(n){x.fillStyle='#fff';x.fillRect(0,0,1400,900);for(var i=0;i<300;i++){x.fillStyle='hsl('+i*7+',50%,60%)';x.fillRect(i%20*70,(i/20|0)*60,66,56)}x.fillStyle='#000';x.fillRect(n*3%1400,300,40,40)})"),
    "carga_con_fotos": ("<h2 id=k>0</h2>" + "".join("<img width=120 height=80 src=/foto%d.bmp>" % i for i in range(40)), "raf(function(n){k.textContent='Cuenta '+n})"),
    "periodico": (NOT, ""), "larga": (T * 10, ""),
}
def bmp(k):                                                              # una foto pequena, distinta cada una
    w, h = 60, 40; px = bytes((x * 4 + k * 30 + c * y) & 255 for y in range(h) for x in range(w) for c in range(3))
    return b"BM" + (54 + len(px)).to_bytes(4, "little") + bytes(4) + (54).to_bytes(4, "little") + (40).to_bytes(4, "little") + w.to_bytes(4, "little") + h.to_bytes(4, "little") + b"\1\0\x18\0" + bytes(24) + px
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def do_GET(self):
        n = self.path.strip("/"); f = re.match(r"foto(\d+)\.bmp", n)
        if f: time.sleep(0.1 * int(f[1])); c, t = bmp(int(f[1])), "image/bmp"
        elif n in PAGINAS: c, t = (BASE % ((n, n) + PAGINAS[n])).encode(), "text/html"
        else: self.send_error(404); return
        self.send_response(200); self.send_header("Content-Type", t); self.send_header("Content-Length", str(len(c))); self.end_headers()
        try: self.wfile.write(c)
        except OSError: pass                                             # la pagina se ha cerrado antes
def corre(u, env, args, w, h):
    p = subprocess.run([str(M), u, "-w", str(w), "-h", str(h), "-q"] + args, env=dict(os.environ, BANCO_VENTANA="1", **env), capture_output=True, timeout=300); return (p.stdout + p.stderr).decode("utf-8", "replace")
def lee(s, seg):
    d = {}; m = re.search(r"ventana: entera (\d+) veces, (\d+) ms.*?solo un trozo (\d+), (\d+) ms; (\d+) ms en la pagina.*?solo lo que cambia (\d+) \((\d+) sin nada que pintar\), (\d+) ms", s)
    if m and seg:
        e, em, t, tm, pg, c, nada, cm = map(int, m.groups()); n = e + c - nada
        if n > 5: d["cuadros/s"] = min(60.0, n / seg); d["pagina"] = pg / n; d["pintar"] = (em + cm) / n
    m = re.search(r"RATON \d+ pasos: media ([\d.]+).*?p95 ([\d.]+)", s)
    if m: d["raton"] = float(m[1]); d["raton95"] = float(m[2])
    m = re.search(r"tira ([\d.]+) / ([\d.]+)", s)
    if m: d["tira"] = float(m[1])
    return d
C = ["cuadros/s", "pagina", "pintar", "raton", "raton95", "tira"]
def main():
    a = sys.argv[1:]; op = {}
    for k in ("--guarda", "--compara"):
        if k in a: i = a.index(k); op[k] = a[i + 1]; del a[i:i + 2]
    if "SOMA_MOTOR" not in os.environ: subprocess.run(["sh", str(R / "tools/banco_web/motor.sh")], check=True, env=dict(os.environ, ENTEROS="1"))
    antes = json.loads(Path(op["--compara"]).read_text()) if "--compara" in op else {}; todo = {}
    print("%-26s" % "" + "".join("%*s" % (18 if antes else 10, c) for c in C))
    def dice(n, d):
        todo[n] = d; o = "%-26s" % n[:26]
        for c in C:
            v, w = d.get(c), antes.get(n, {}).get(c); o += "%*s" % (18 if antes else 10, "" if v is None else "%.1f" % v if w is None else "%.1f -> %.1f" % (w, v))
        print(o, flush=True)
    if a[:1] == ["webs"]:
        D = Path(os.environ.get("SOMA_VELOCIDAD", "/tmp/velocidad"))
        for c in sorted(D.iterdir()) if D.is_dir() else []:
            if a[1:] and a[1] not in c.name: continue
            u = URLS.get(c.name)
            if u: dice(c.name, lee(corre(u, {"BANCO_REPITE": str(c), "BANCO_RATON": "200", "BANCO_FLUIDEZ": "1"}, ["-t", "8000"], 1900, 940), 0))
    else:
        s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H); threading.Thread(target=s.serve_forever, daemon=True).start()
        for n in PAGINAS:
            if a and a[0] not in n: continue
            quieta = n in ("periodico", "larga"); d = lee(corre("http://127.0.0.1:%d/%s" % (s.server_port, n), {"BANCO_RATON": "200", "BANCO_FLUIDEZ": "1"} if quieta else {}, ["-t", "1500" if quieta else "4000"], 1280, 800), 0 if quieta else 4); dice(n, d)
    if "--guarda" in op: Path(op["--guarda"]).write_text(json.dumps(todo))
sys.path.insert(0, str(Path(__file__).resolve().parent)); import velocidad
URLS = {velocidad.carpeta(u).name: u for u in velocidad.WEBS + ["https://www.idealo.es/", "https://developer.mozilla.org/es/docs/Web/CSS", "https://www.rtve.es/noticias/", "https://www.xataka.com/", "https://www.correos.es/", "https://www.filmaffinity.com/es/main.html", "https://www.ikea.com/es/es/"]}
if __name__ == "__main__": main()
