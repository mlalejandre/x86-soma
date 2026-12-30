"""SOMA_1328: el navegador de verdad, en QEMU, con raton y teclado. Lo usan prueba_interaccion_1328.py y las que vengan.
Las paginas las sirve este mismo programa y llevan un mando dentro: preguntan al servidor que tienen que hacer y le cuentan lo que les pasa, asi que cada paso se comprueba
por lo que ha visto la pagina, no por la pantalla. No sale nada a internet."""
import http.server, json, os, socket, socketserver, subprocess, tempfile, threading, time, urllib.parse

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANDO = """<script>(function(){var N=document.currentScript.getAttribute('data-n')||location.pathname.slice(1);window.NOM=N;
function di(o){o.n=N;o.t=o.t||'';fetch('/ev',{method:'POST',body:JSON.stringify(o)}).catch(function(){})}window.di=di;
['mousedown','mouseup','click','dblclick','keydown','input','change','focusin','wheel','contextmenu','visibilitychange','dragstart','drop'].forEach(function(t){document.addEventListener(t,function(e){var x=e.target;
di({t:t,id:x&&x.id||'',x:e.clientX,y:e.clientY,k:e.key,v:x&&x.value,sy:Math.round(scrollY),vis:document.visibilityState})},true)});
var u=0;document.addEventListener('mousemove',function(e){var n=Date.now();if(n-u<60)return;u=n;di({t:'mousemove',id:e.target&&e.target.id||'',x:e.clientX,y:e.clientY})},true);
(function pide(){fetch('/orden?n='+N).then(function(r){return r.json()}).then(function(o){if(o.js){var r;try{r=(0,eval)(o.js)}catch(e){r='ERROR '+e}di({t:'res',num:o.num,r:r===undefined?null:r})}setTimeout(pide,120)},function(){setTimeout(pide,500)})})();
di({t:'lista'})})()</script>"""


class Nav:
    """con ISO: el sistema; pag(ruta) -> (tipo, texto) o None da el contenido de cada pagina"""
    def __init__(self, pag, mem="2G", extra=(), ordenes=(), ancho=None):
        self.ev = []; self.cola = {}; self.num = 0; self.res = {}; self.pet = []; yo = self; self.raton = None; self.org = None

        class H(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"
            def log_message(self, *a): pass
            def echa(self, tipo, b, cod=200, cab=()):
                b = b.encode() if isinstance(b, str) else b
                self.send_response(cod); self.send_header("Content-Type", tipo); self.send_header("Content-Length", str(len(b))); [self.send_header(*c) for c in cab]; self.end_headers(); self.wfile.write(b)
            def do_POST(self):
                b = self.rfile.read(int(self.headers.get("Content-Length") or 0)); p = urllib.parse.urlparse(self.path).path
                if p != "/ev":
                    yo.pet.append(("POST", self.path, b)); r = pag(self.path, b); return self.echa(*(r or ("text/plain", "no", 404)))
                e = json.loads(b); e["cuando"] = time.time(); yo.ev.append(e)
                if e["t"] == "res": yo.res[e["num"]] = e["r"]
                self.echa("text/plain", "ya")
            def do_GET(self):
                u = urllib.parse.urlparse(self.path)
                if u.path == "/orden":
                    n = urllib.parse.parse_qs(u.query).get("n", [""])[0]; c = yo.cola.get(n) or []; o = c.pop(0) if c else {}
                    return self.echa("application/json", json.dumps(o))
                yo.pet.append(("GET", self.path, b"")); r = pag(self.path, None)
                try: self.echa(*(r or ("text/plain", "no", 404)))
                except OSError: pass
        self.s = socketserver.ThreadingTCPServer(("127.0.0.1", 0), H); self.s.daemon_threads = True; threading.Thread(target=self.s.serve_forever, daemon=True).start()
        self.puerto = self.s.server_address[1]; self.base = "http://10.0.2.2:%d" % self.puerto
        d = tempfile.mkdtemp(); self.raw = d + "/s.txt"; self.mon = d + "/m.sock"; self.d = d
        o = ";".join([x.replace("BASE", self.base) for x in ordenes]).replace(",", ",,")
        iso = os.environ.get("ISO") or os.path.join(R, "build", "x86_64", "soma.iso")
        self.q = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", mem, "-smp", "2", "-cdrom", iso, "-boot", "d", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-fw_cfg", "name=opt/soma/sin_asistente,string=1",
                                   "-fw_cfg", "name=opt/soma/cmds,string=" + o, "-serial", "file:" + self.raw, "-vga", "std", "-display", "none", "-monitor", "unix:%s,server,nowait" % self.mon, "-no-reboot", *extra], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.m = None

    def fin(self): self.q.kill(); self.s.shutdown()
    def consola(self): return open(self.raw, "rb").read().decode("utf-8", "replace") if os.path.exists(self.raw) else ""
    def mando(self, *l):
        if not self.m:
            for _ in range(100):
                try: self.m = socket.socket(socket.AF_UNIX); self.m.connect(self.mon); break
                except OSError: time.sleep(0.1)
            threading.Thread(target=self._traga, daemon=True).start()
        for x in l: self.m.sendall((x + "\n").encode()); time.sleep(0.03)
    def _traga(self):
        try:
            while self.m.recv(65536): pass
        except OSError: pass
    def foto(self, n): self.mando("screendump " + n); time.sleep(0.7)
    def hasta(self, f, s=20):
        t = time.time()
        while time.time() - t < s:
            r = f()
            if r: return r
            time.sleep(0.03)
        return None
    def espera(self, n, t, desde=0, s=20, **k):
        """el primer suceso de la pagina n, de ese tipo, con esos valores, desde el numero que se diga"""
        return self.hasta(lambda: next((e for e in self.ev[desde:] if e["n"] == n and e["t"] == t and all(e.get(a) == b for a, b in k.items())), None), s)
    def js(self, n, codigo, s=20):
        self.num += 1; k = self.num; self.cola.setdefault(n, []).append({"js": codigo, "num": k}); self.hasta(lambda: k in self.res, s); return self.res.get(k, "SIN RESPUESTA")
    # ---- raton y teclado
    def ir(self, x, y):
        if self.raton is None:
            self.mando(*["mouse_move -100 -100"] * 22); self.raton = (0, 0); time.sleep(0.2)
        cx, cy = self.raton; dx, dy = x - cx, y - cy
        while dx or dy:
            a = max(-PASO, min(PASO, dx)); b = max(-PASO, min(PASO, dy)); self.mando("mouse_move %d %d" % (a, b)); time.sleep(0.02); dx -= a; dy -= b
        self.raton = (x, y); time.sleep(0.12)
    def boton(self, b): self.mando("mouse_button %d" % b); time.sleep(0.08)
    def clic(self, x, y, b=1): self.ir(x, y); self.boton(b); self.boton(0)
    def rueda(self, d, n=1):
        for _ in range(n): self.mando("mouse_move 0 0 %d" % d); time.sleep(0.05)
    def tecla(self, *k):
        for x in k: self.mando("sendkey " + x); time.sleep(0.1)
    US = {":": "shift-dot", "/": "slash", ".": "dot", "-": "minus", " ": "spc", "_": "shift-minus", "?": "shift-slash", "=": "equal", "&": "shift-7", ",": "comma"}
    def escribe(self, t):
        for c in t: self.tecla(self.US.get(c) or ("shift-" + c.lower() if c.isupper() else c))


PASO = 40
