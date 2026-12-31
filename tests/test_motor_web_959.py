#!/usr/bin/env python3
"""SOMA_959_BANCO: el motor web de verdad (red, HTML, CSS, JavaScript, maquetacion y pintado) abre las paginas de tests/web, que se comprueban
solas. Compila tools/banco_web/motor.c con src/apps/web_page.c, web_css.c, web_layout.c, web_html.c, web_net.c, web_js_run.c, web_js_dom.c,
web_js_api.c, web_js_prelude.h, web_font.c, web_img.c y los demas web_*.c. Solo en Linux x86_64.
  python3 tests/test_motor_web_959.py [filtro] [--chrome]      --chrome: las mismas paginas en Chrome, para saber si la prueba es justa
SOMA_1116_ESPERAS: casi todo el tiempo es esperar a que las paginas hagan lo suyo, asi que sin filtro cada pagina y cada bloque va en su proceso (con su propio servidor) y
varios a la vez: SOMA_WEB_J (4 por nucleo). Lo que falla se repite solo antes de darlo por malo. SOMA_WEB_J=1: de uno en uno, como antes."""
import gzip, struct, zlib, random, tempfile, http.server, json, time, urllib.parse, os, platform, re, shutil, subprocess, sys, threading, base64, hashlib
from pathlib import Path
R = Path(__file__).resolve().parent.parent
if platform.system() != "Linux" or platform.machine() != "x86_64" or not shutil.which(os.environ.get("HOST_CC", "gcc").split()[0]):
    print("test_motor_web_959: solo en Linux x86_64: SE OMITE"); sys.exit(0)
arg = [a for a in sys.argv[1:] if not a.startswith("--")]
SOLO = next((a[7:] for a in sys.argv[1:] if a.startswith("--solo=")), "")                     # SOMA_1116_ESPERAS
def toca(n, *mas): return SOLO == n if SOLO else not arg or any(arg[0] in x for x in (n,) + mas)
if not SOLO: subprocess.run(["sh", str(R / "tools/banco_web/motor.sh")], check=True)
def reparte(j):
    from concurrent.futures import ThreadPoolExecutor
    yo = Path(__file__).read_text(encoding="utf-8"); largas = ["1094", "1032", "1113", "1036", "1038"]; u = largas + [x for x in re.findall(r'^if toca\("(\d+)"', yo, re.M) if x not in largas + ["1027"]] + sorted(f.name for f in (R / "tests/web").glob("[0-9]*.html")); t0 = time.time(); dur = {}
    def uno(n):
        t = time.time(); r = subprocess.run([sys.executable, __file__, "--solo=" + n], capture_output=True, text=True, errors="replace"); dur[n] = max(dur.get(n, 0), time.time() - t)
        v = re.search(r"test_motor_web_959: (\d+) bien, (\d+) mal", r.stdout); return n, r, (int(v[1]), int(v[2])) if v and int(v[1]) + int(v[2]) else (0, 1)      # una parte que no comprueba nada es que se ha perdido
    with ThreadPoolExecutor(j) as e: L = list(e.map(uno, u))
    b = m = 0
    for n, r, (x, y) in L:
        if y or r.returncode:
            print("se repite sola: " + n, flush=True); _, r, (x, y) = uno(n)
            if y or r.returncode: print(r.stdout[-6000:] + r.stderr[-1500:]); y = max(y, 1)
        b += x; m += y
    print("las mas largas: " + ", ".join("%s %.0f s" % (n, dur[n]) for n in sorted(dur, key=dur.get)[:-6:-1]) + "; en total %.0f s, %d a la vez" % (time.time() - t0, j))
    print("test_motor_web_959: %d bien, %d mal" % (b, m)); sys.exit(1 if m else 0)
J_ = int(os.environ.get("SOMA_WEB_J") or 4 * (os.cpu_count() or 1))
if not SOLO and not arg and J_ > 1 and not [a for a in sys.argv[1:] if a.startswith("--")]: reparte(J_)
MOTOR = R / ("build/banco_san/motor" if os.environ.get("SAN") else "build/banco_objp/motor" if os.environ.get("OBJP") else "build/banco/motor")        # SAN=1: con los comprobadores de memoria
class H(http.server.SimpleHTTPRequestHandler):
    veces = {}
    def __init__(self, *a, **k): super().__init__(*a, directory=str(R / "tests/web"), **k)
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def handle_one_request(self):
        try: super().handle_one_request()
        except OSError: self.close_connection = True
    def _r(self, st, cuerpo=b"", **cab):
        self.send_response(st)
        for k, v in cab.items(): self.send_header(k.replace("_", "-"), v)
        self.send_header("Content-Length", str(len(cuerpo))); self.end_headers()
        if self.command != "HEAD": self.wfile.write(cuerpo)
    def _trozos(self, tipo, trozos, pausa):
        self.send_response(200); self.send_header("Content-Type", tipo); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
        try:
            for t in trozos: self.wfile.write(b"%x\r\n%s\r\n" % (len(t), t)); self.wfile.flush(); time.sleep(pausa)
            self.wfile.write(b"0\r\n\r\n")
        except OSError: CORTADAS.append(self.path)
        self.close_connection = True
    def _ws(self, q):                                       # SOMA_982_WEBSOCKET: un servidor de websockets
        k = self.headers.get("Sec-WebSocket-Key")
        if not k or "no" in q: return self._r(403)
        pr = (self.headers.get("Sec-WebSocket-Protocol") or "").split(", ")[-1]; self.send_response(101)
        for c, v in {"Upgrade": "websocket", "Connection": "Upgrade", "Sec-WebSocket-Accept": base64.b64encode(hashlib.sha1((k + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode(), **({"Sec-WebSocket-Protocol": pr} if pr else {})}.items(): self.send_header(c, v)
        self.end_headers(); self.close_connection = True; e = self.rfile; w = self.wfile
        def pon(op, d, fin=True):
            n = len(d); w.write(bytes([(0x80 if fin else 0) | op]) + (bytes([n]) if n < 126 else b"\x7e" + n.to_bytes(2, "big") if n < 65536 else b"\x7f" + n.to_bytes(8, "big")) + d); w.flush()
        pon(1, json.dumps({"origen": self.headers.get("Origin"), "galletas": self.headers.get("Cookie") or ""}).encode())
        while True:
            h = e.read(2)
            if len(h) < 2: return
            n = h[1] & 127; n = int.from_bytes(e.read(2), "big") if n == 126 else int.from_bytes(e.read(8), "big") if n == 127 else n
            assert h[1] & 128, "sin mascara"; m = e.read(4); d = bytes(x ^ m[i & 3] for i, x in enumerate(e.read(n))); op = h[0] & 15
            if op < 3: ac = d if op else ac + d; ti = op or ti; d = ac; op = ti
            if not h[0] >> 7: continue
            if op == 8: pon(8, d); return
            if op == 10: pon(1, b"pong:" + d); continue
            t = d if op == 2 else d.decode()
            if t == "trozos": pon(1, "uno \u00f1 ".encode(), False); pon(9, b"p"); pon(0, "dos \U0001f600".encode()[:6], False); pon(0, "dos \U0001f600".encode()[6:]); continue
            if t == "cierra": pon(8, (4001).to_bytes(2, "big") + "adi\u00f3s".encode()); return
            if t == "cuelga": return
            if t == "muchos": [pon(1, str(i).encode()) for i in range(500)]; continue
            pon(op, d)
    def _todo(self):                                        # SOMA_960_FETCH: un servidor con lo que piden las aplicaciones web
        u = urllib.parse.urlsplit(self.path); q = dict(urllib.parse.parse_qsl(u.query)); o = self.headers.get("Origin") or ""
        n = int(self.headers.get("Content-Length") or 0); b = self.rfile.read(n) if n else b""
        if u.path == "/1032/v.mp4" and "trozos" in q and self.headers.get("Range"):      # SOMA_1039: un MP4 en trozos dado como archivo
            d = (R / "tests/web/1032/v.mp4").read_bytes(); a, z = (int(x or 1 << 30) for x in re.match(r"bytes=(\d+)-(\d*)", self.headers["Range"]).groups())
            return self._r(206, d[a:z + 1], Content_Type="video/mp4", Content_Range="bytes %d-%d/%d" % (a, min(z, len(d) - 1), len(d))) if a < len(d) else self._r(416)
        VISTAS.append((self.command, self.path))
        co = {"Access-Control-Allow-Origin": o} if q.get("cors") and o else {}
        if q.get("cors") == "cred": co["Access-Control-Allow-Credentials"] = "true"
        if q.get("cors") and q.get("ve"): co["Access-Control-Expose-Headers"] = q["ve"]
        if self.command == "OPTIONS": return self._r(204, **co, **({"Access-Control-Allow-Methods": "PUT, DELETE", "Access-Control-Allow-Headers": "x-uno, content-type, authorization", "Access-Control-Max-Age": "600"} if q.get("cors") else {}))
        if u.path.startswith("/ws"): return self._ws(q)
        if u.path == "/eco":
            j = json.dumps({"metodo": self.command, "cab": {k.lower(): v for k, v in self.headers.items()}, "cuerpo": b.decode("latin-1")}).encode()
            return self._r(int(q.get("st", 200)), j, Content_Type="application/json", X_Uno="uno", X_Dos="dos", Set_Cookie="c960=%s" % q.get("ck", "si"), **co)
        if u.path == "/va": return self._r(int(q.get("st", 302)), b"", Location=q["a"], **co)
        if u.path == "/chat": return self._trozos("text/event-stream", [("data: {\"n\":%d}\n\n" % i).encode() for i in range(int(q.get("n", 5)))], float(q.get("p", 0.12)))
        if u.path == "/sucesos": return self._trozos("text/event-stream", [b"retry: 50\n: nota\ndata: a\ndata: b\nid: 7\n\n", b"event: otro\nda", b"ta: \xc3\xb1\n\n", ("data: ult=%s\n\n" % self.headers.get("Last-Event-ID")).encode()], 0.02)
        if u.path == "/gz": return self._r(200, gzip.compress(b"hola comprimida " * 50), Content_Encoding="gzip", Content_Type="text/plain", **co)
        if u.path == "/mod":                                    # SOMA_999_MODULOS: un modulo que tarda, con los que importa (h=2,3) y lo que se ha pedido cada uno
            H.veces[q["i"]] = H.veces.get(q["i"], 0) + 1; time.sleep(float(q.get("s", .15)))
            if q["i"] == "mal": return self._r(404, b"no", Content_Type="text/plain")
            h = [x for x in q.get("h", "").split(",") if x]; b = "".join("import {v as v%s} from '/mod?i=%s%s';" % (x, x, "&h=" + q["n" + x] if "n" + x in q else "") for x in h) + "(window.L=window.L||[]).push('%s');export const v='%s'%s;" % (q["i"], q["i"], "".join("+v" + x for x in h))
            return self._r(200, b.encode(), Content_Type="text/javascript")
        if u.path == "/modveces": b = json.dumps(H.veces).encode(); H.veces = {}; return self._r(200, b, Content_Type="application/json", Cache_Control="no-store")
        if u.path == "/foto": time.sleep(float(q.get("s", .4))); return self._r(200, base64.b64decode("R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7"), Content_Type="image/gif")   # SOMA_1001
        if u.path == "/hoja": time.sleep(float(q.get("s", .6))); return self._r(200, b"#q{width:%dpx}" % int(q.get("w", 77)), Content_Type="text/css", Cache_Control="no-store")   # SOMA_1005
        if u.path == "/p1030.html":                             # SOMA_1030_PRECARGA: una pagina que llega en dos mitades; la segunda, cuando ya se ha pedido lo de la primera (o a los 4 s)
            a, c = PAG_1030; gz = q.get("z") == "gzip"; z = zlib.compressobj(9, zlib.DEFLATED, 31); V_1030.clear()
            m = [z.compress(a) + z.flush(zlib.Z_FULL_FLUSH), z.compress(c) + z.flush()] if gz else [a, c]
            self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.send_header(*(("Content-Length", str(sum(map(len, m)))) if q.get("cl") else ("Transfer-Encoding", "chunked")))
            if gz: self.send_header("Content-Encoding", "gzip")
            self.end_headers(); pon = lambda d: (self.wfile.write(d if q.get("cl") else b"%x\r\n%s\r\n" % (len(d), d)), self.wfile.flush())
            pon(m[0]); fin = time.time() + 4
            while time.time() < fin and len(V_1030) < 9: time.sleep(.01)
            time.sleep(.15); V_1030.append("--"); pon(m[1])
            if not q.get("cl"): self.wfile.write(b"0\r\n\r\n")
            return
        if u.path.startswith("/p1030/"):
            V_1030.append(u.path[7:] + ("?" + u.query if u.query else "")); time.sleep(float(q.get("s", 0)))
            if u.path.endswith(".css"): return self._r(200, b".%s{color:rgb(1,2,3)}" % u.path[7:-4].encode(), Content_Type="text/css", Cache_Control="no-store")
            return self._r(200, b"(window.L=window.L||[]).push('%s')" % u.path[7:-3].encode(), Content_Type="text/javascript", Cache_Control="no-store")
        if u.path == "/png1031":                                 # SOMA_1031_NUCLEOS: fotos que cuestan de decodificar, siempre las mismas
            i = int(q["i"]); w, h = 500 + 40 * i, 400; r = random.Random(i); f = b"".join(b"\0" + bytes([y * i // 2 & 255, y & 255, 90]) * (w // 2) + r.randbytes((w - w // 2) * 3) for y in range(h)); c = lambda n, d: len(d).to_bytes(4, "big") + n + d + zlib.crc32(n + d).to_bytes(4, "big")
            return self._r(200, b"\x89PNG\r\n\x1a\n" + c(b"IHDR", w.to_bytes(4, "big") + h.to_bytes(4, "big") + b"\x08\x02\0\0\0") + c(b"IDAT", zlib.compress(f, 1)) + c(b"IEND", b""), Content_Type="image/png")
        if u.path == "/fotos1031": return self._r(200, b"<!doctype html><body style='margin:0'>" + b"".join(b"<img src='/png1031?i=%d' style='width:310px;float:left'>" % i for i in range(1, 9)), Content_Type="text/html")
        if u.path == "/guarda":                                 # SOMA_1111_FETCH_CACHE: respuestas que se pueden guardar; el cuerpo dice cuantas veces se ha servido entero
            k = q["k"]; n = V_1111.setdefault(k, [0, 0]); et = '"%s"' % k; cab = {"Content_Type": "application/json", "X_Uno": "uno", **({"Cache_Control": q["cc"]} if "cc" in q else {}), **({"ETag": et} if "et" in q else {}), **({"Vary": q["v"]} if "v" in q else {}), **co}
            if q.get("cors") == "*": cab["Access-Control-Allow-Origin"] = "*"
            if "et" in q and self.headers.get("If-None-Match") == et: n[1] += 1; return self._r(304, b"", **{c: v for c, v in cab.items() if c != "Content_Type"})
            n[0] += 1; return self._r(200, json.dumps({"n": n[0], "ac": self.headers.get("Accept"), "o": o, "relleno": "x" * int(q.get("l", 0))}).encode(), **cab)
        if u.path.startswith("/lenta_1297/"):                      # SOMA_1297_RITMO: una foto que llega cuando le toca
            k = int(re.search(r"(\d+)\.bmp", u.path)[1]); time.sleep(k * 0.1); px = bytes((x * 9 + y * 7 + k * 40) & 255 for y in range(8) for x in range(24))
            return self._r(200, b"BM" + struct.pack("<IIIIiiHHIIIIII", 54 + len(px), 0, 54, 40, 8, 8, 1, 24, 0, len(px), 0, 0, 0, 0) + px, Content_Type="image/bmp")
        if u.path == "/eco1119": return self._r(200, ("<!doctype html><title>eco</title><p id=q>%s %s %s</p>" % (self.command, self.path, b.decode())).encode(), Content_Type="text/html")      # SOMA_1119
        if u.path == "/foto1117":                                # SOMA_1117_FOTOS: un PNG de puntos al azar (no se comprime) con lo de abajo en verde; ms: lo que tarda; corta: cuantas veces se corta a medias
            w, h, ms, corta = (int(q.get(x, 0)) for x in ("w", "h", "ms", "corta")); k = (w, h)
            if k not in FOTOS:
                al = random.Random(1117).randbytes(w * 3 + 4096); f = b"".join(b"\0" + (b"\0\xff\0" * w if y > h * 0.85 else al[y % 4096:y % 4096 + w * 3]) for y in range(h)); z = zlib.compressobj(0); z = z.compress(f) + z.flush()
                t = lambda n, c: len(c).to_bytes(4, "big") + n + c + zlib.crc32(n + c).to_bytes(4, "big"); FOTOS[k] = b"\x89PNG\r\n\x1a\n" + t(b"IHDR", w.to_bytes(4, "big") + h.to_bytes(4, "big") + b"\x08\x02\0\0\0") + t(b"IDAT", z) + t(b"IEND", b"")
            d = FOTOS[k]; ra = self.headers.get("Range"); de = int(ra[6:].split("-")[0]) if ra and "no" not in q else 0; PIDE.append((u.query, de)); n = len([1 for x in PIDE if x[0] == u.query])
            self.send_response(206 if de else 200); self.send_header("Content-Type", "image/png"); self.send_header("Content-Length", str(len(d) - de))
            if de: self.send_header("Content-Range", "bytes %d-%d/%d" % (de, len(d) - 1, len(d)))
            self.end_headers(); c = d[de:]; c = c[:len(c) * 2 // 5] if n <= corta else c
            for i in range(0, len(c), 262144):
                self.wfile.write(c[i:i + 262144])
                if ms: time.sleep(ms / 1000 * 262144 / len(c))
            if n <= corta: self.close_connection = True
            return
        if u.path == "/guardaveces": return self._r(200, json.dumps(V_1111).encode(), Content_Type="application/json", Cache_Control="no-store")
        if u.path == "/adjunto": return self._r(200, b"a;b\n1;2\n", Content_Type="text/csv", Content_Disposition=q["d"])   # SOMA_1012
        if u.path == "/lenta": time.sleep(float(q.get("s", 1))); return self._r(200, b"lenta", Content_Type="text/plain")
        if self.command in ("GET", "HEAD"): return getattr(super(), "do_" + self.command)()
        return self._r(405)
    do_GET = do_HEAD = do_POST = do_PUT = do_DELETE = do_PATCH = do_OPTIONS = _todo
VISTAS = []; CORTADAS = []; V_1030 = []; V_1111 = {}; FOTOS = {}; PIDE = []
# lo que hay que pedir antes de que llegue la segunda mitad, y lo que no se debe pedir nunca
PAG_1030 = [b"""<!doctype html><html><head><title>uno</title><!-- <script src="/p1030/comentario.js"></script> --><meta charset=utf-8>
<base href="/p1030/"><link rel="stylesheet" href="a.css"><link rel='alternate stylesheet' href='alterna.css'><LINK REL=preload AS=script HREF=pre.js>
<script>var t='<script src="/p1030/texto.js"><\\/script>';</script><noscript><link rel=stylesheet href=noscript.css></noscript><template><script src="plantilla.js"></script></template>
<script src="uno.js?s=.3"></script><script async src="asincrono.js"></script><script defer src=tras.js></script><script nomodule src="viejo.js"></script>
<script type="text/plain" src="plano.js"></script><script type=module src="modulo.js"></script><script src="dos.js?a=1&amp;b=2" data-x="a>b"></script>
<link rel=preload as=image href=foto.js><link rel=preload as=style href=b.css><style>/*""" + base64.b64encode(random.Random(1030).randbytes(5000)) + b"""*/ p > a{}</style></head><body><p class=a>a</p>
<script src="tr""", b"""es.js"></script><p class=z>z</p><link rel=stylesheet href=z.css><script>var EN_LINEA=(window.L||[]).join()</script></body></html>"""]
srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
srv2 = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H); threading.Thread(target=srv2.serve_forever, daemon=True).start()   # otro origen
if "--sirve" in sys.argv:                                 # para verlas en SOMA (QEMU): navegador http://10.0.2.2:PUERTO/960_fetch.html?otro=PUERTO2
    print("puertos", srv.server_port, srv2.server_port, flush=True); threading.Event().wait()
B = "http://127.0.0.1:%d/" % srv.server_port
bien = mal = 0; INC_ = ""
def di(ok, n, d=""):
    global bien, mal
    if ok: bien += 1
    else: mal += 1; print("MAL", n, d)
def motor(pag, *a):
    r = subprocess.run([str(MOTOR), B + pag + "?otro=%d" % srv2.server_port, *a], capture_output=True, text=True, errors="replace", timeout=180, env=dict(os.environ, BANCO_INC="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0"))
    global INC_                                                 # SOMA_994: tras cada pasada corta de estilos el banco hace la entera, y tienen que coincidir
    if "distintos 0;" not in r.stderr: INC_ += "\n".join(l for l in r.stderr.split("\n") if l.startswith("INC"))[:600]
    return r.stdout + ("" if r.returncode == 0 else "\nSALIDA %d %s" % (r.returncode, r.stderr[-300:]))
for f in sorted((R / "tests/web").glob("[0-9]*.html")):
    if SOLO and SOLO != f.name or arg and arg[0] not in f.name: continue
    t = f.read_text(encoding="utf-8"); ms = (re.search(r"<!--\s*espera (\d+)", t) or [0, "300"])[1]
    dg = (re.search(r"<!--\s*dialogos: ([^>]*?)\s*-->", t) or [0, ""])[1]          # SOMA_983: lo que contesta el usuario: s|n|t:texto
    if "--chrome" in sys.argv:
        # con Node y puppeteer-core (SOMA_PUPPETEER=carpeta con node_modules): la misma pagina en Chrome, con el reloj de verdad
        js = "const p=require('puppeteer-core');(async()=>{const b=await p.launch({executablePath:'/usr/bin/google-chrome',args:['--no-sandbox'],headless:true});const g=await b.newPage();await g.setViewport({width:1280,height:800});const D='" + dg + "'.split('|');g.on('dialog',d=>{const r=D.shift()||'n';r[0]=='n'?d.dismiss():r[0]=='t'?d.accept(r.slice(2)):d.accept(d.defaultValue())});g.on('pageerror',e=>console.log('ERROR '+e.message));await g.goto(process.argv[1],{waitUntil:'load'});await new Promise(r=>setTimeout(r,%s));for(let q=0;q<4000&&await g.evaluate('(window.PEND_||0)>0');q++){const v=await g.evaluate('window.SACA_?SACA_():``');if(!v){await new Promise(r=>setTimeout(r,10));continue}const m=v.slice(1).trim().split(' ').map(Number);if(v[0]=='k'){for(const t of v.slice(2).match(/\\{[^}]*\\}|[^{]/gu)){if(t[0]!='{'){await g.keyboard.type(t);continue}let b=t.slice(1,-1);if(b.startsWith('pega:')){await g.evaluate(x=>{const d=new DataTransfer;d.setData('text/plain',x);const e=document.activeElement;if(e.dispatchEvent(new ClipboardEvent('paste',{clipboardData:d,bubbles:true,cancelable:true})))document.execCommand('insertText',false,x)},b.slice(5));continue}const M=[];while(b[1]=='+'){M.push(b[0]=='S'?'Shift':'Control');b=b.slice(2)}const N={Back:'Backspace',Del:'Delete',Left:'ArrowLeft',Right:'ArrowRight',Up:'ArrowUp',Down:'ArrowDown'};for(const x of M)await g.keyboard.down(x);await g.keyboard.press(N[b]||b);for(const x of M)await g.keyboard.up(x)}}else{await g.mouse.move(m[0],m[1]);if(v[0]=='c')await g.mouse.click(m[0],m[1]);if(v[0]=='2')await g.mouse.click(m[0],m[1],{count:2});if(v[0]=='r')await g.mouse.wheel({deltaY:m[2]});if(v[0]=='R')await g.mouse.wheel({deltaX:m[2]});if(v[0]=='b')await g.mouse.click(m[0],m[1],{button:'right'});if(v[0]=='d'){await g.mouse.down();for(let i=1;i<=4;i++){await g.mouse.move(m[0]+(m[2]-m[0])*i/4,m[1]+(m[3]-m[1])*i/4);await new Promise(r=>setTimeout(r,40))}await g.mouse.up();await new Promise(r=>setTimeout(r,40))}}await g.evaluate('HECHO_()')}console.log(await g.evaluate('fin()'));await b.close()})()" % ms
        o = subprocess.run(["node", "-e", js, B + f.name + "?otro=%d" % srv2.server_port], capture_output=True, text=True, cwd=os.environ.get("SOMA_PUPPETEER", ".")); o = o.stdout + o.stderr[:700]
    else: o = motor(f.name, "-q", "-A", dg, "-t", ms, "-f", "!(window.PEND_ > 0)", "-e", "fin()")
    di(o.strip().startswith("BIEN") or "\nBIEN " in o, f.name, o.strip()[:1500])
    if INC_: di(False, f.name + " (estilos)", INC_); INC_ = ""
    px = re.search(r"<!--\s*pixeles ([^>]*)-->", t)          # SOMA_965: colores que da Chrome en unos puntos (x,y,rrggbb): SOMA, casi iguales
    if px and "--chrome" not in sys.argv:
        ppm = R / ("build/banco/pixeles_%d.ppm" % os.getpid()); ppm.parent.mkdir(parents=True, exist_ok=True); motor(f.name, "-q", "-t", ms, "-o", str(ppm)); d = ppm.read_bytes(); w, h = map(int, d[:40].split()[1:3]); b = d[-w * h * 3:]; m = []; ppm.unlink()
        for x, y, c in re.findall(r"(\d+),(\d+),([0-9a-f]{6})", px[1]):
            i = (int(y) * w + int(x)) * 3; q = b[i:i + 3]
            if max(abs(q[k] - int(c[k * 2:k * 2 + 2], 16)) for k in range(3)) > 7: m.append("%s,%s: %s en vez de %s" % (x, y, q.hex(), c))
        di(not m, f.name + " (pixeles)", "\n  ".join(m))
if not SOLO or SOLO == "959": di(subprocess.run([sys.executable, str(R / "tools/js_a_h.py"), "--mira"]).returncode == 0, "los .h de web_js_*.js estan al dia")
if toca("1030"):                             # SOMA_1030_PRECARGA: lo que pide una pagina sale segun llega su HTML
    for z in ("", "z=gzip", "cl=1", "z=gzip&cl=1"):
        r = subprocess.run([str(MOTOR), B + "p1030.html?" + z, "-q", "-t", "700", "-e", "[EN_LINEA,L.slice().sort().join(),getComputedStyle(document.querySelector('.a')).color,getComputedStyle(document.querySelector('.z')).color,performance.getEntriesByType('resource').length].join('|')"], capture_output=True, text=True, errors="replace", timeout=60, env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0"))
        k = V_1030.index("--") if "--" in V_1030 else 0; antes, luego = V_1030[:k], V_1030[k + 1:]; n = " (%s)" % (z or "a trozos")
        di(sorted(antes) == sorted(["a.css", "pre.js", "uno.js?s=.3", "asincrono.js", "tras.js", "modulo.js", "dos.js?a=1&b=2", "b.css"]), "se pide antes de tener la pagina entera" + n, str(V_1030) + r.stderr[-200:])
        di(sorted(luego) == ["tres.js", "z.css"], "lo de la segunda mitad, despues; y nada dos veces" + n, str(V_1030))
        di("uno,dos,tres|asincrono,dos,modulo,tras,tres,uno|rgb(1, 2, 3)|rgb(1, 2, 3)|10" in r.stdout.replace("asincrono,uno", "uno").replace("uno,asincrono,dos,tres|", "uno,dos,tres|").replace("uno,dos,asincrono,tres|", "uno,dos,tres|"), "cada script en su orden, los estilos puestos y todo en performance" + n, r.stdout[-300:])
    VISTAS.clear(); r = motor("1030_red_viva.html", "-q", "-t", "900", "-e", "document.title"); v = [p for _, p in VISTAS if "1030" in p]
    di("hecho" in r and "/eco?fin1030" in v and v.index("/eco?fin1030") < v.index("/eco?tras1030"), "la red avanza mientras un script trabaja", str(v) + r[-200:])
if toca("1031"):                             # SOMA_1031_NUCLEOS: fotos y recogida de memoria entre varios nucleos
    def con(n, *a, **k): r = subprocess.run([str(MOTOR), *a], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_HILOS=str(n), BANCO_MIDE="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0", **k)); return r.stdout, r.stderr
    fotos = {}
    for n in (0, 3):
        f = R / ("build/banco/1031_%d.ppm" % n); o, e = con(n, B + "fotos1031", "-q", "-t", "900", "-e", "[].map.call(document.images,function(i){return i.complete&&i.naturalWidth}).join()", "-o", str(f)); fotos[n] = f.read_bytes()
        di("540,580,620,660,700,740,780,820" in o, "las ocho fotos, con %d ayudantes" % n, o[-200:]); v = int((re.search(r"ayudantes llamados (\d+)", e) or [0, "-1"])[1]); di(v == 0 if n == 0 else v >= 6, "decodificadas fuera del hilo principal: %d" % v, e[-300:])
    di(fotos[0] == fotos[3] and len(set(fotos[0])) > 200, "las fotos salen iguales, pixel a pixel")
    for n, k in ((3, {}), (3, {"HL_GC_STRESS": "3000"}), (1, {"HL_GC_STRESS": "9000"}), (0, {"HL_GC_STRESS": "9000"})):
        o, e = con(n, B + "1031_recogida.html", "-q", "-e", "fin()", HL_GC_MIN="0", HL_GC_COMPRUEBA="1", **k); v = re.search(r"repartidas (\d+) \(distintas de en serie: (\d+)\)", e)
        di("BIEN" in o and v and v[2] == "0" and ((int(v[1]) > 0) == (n > 0)), "recogida con %d ayudantes %s: %s" % (n, k or "", v and v[0]), o[-300:] + e[-300:])
if toca("1032"):                             # SOMA_1032_VIDEO: los videos de las paginas; el reproductor lo hace el banco (sm_paso), que lee el flujo con el mismo mkv.h
    ESP = """tipos maybe/false probably/true /false /false
archivo loadstart durationchange resize loadedmetadata loadeddata canplay canplaythrough 6.0 160x90 rs4 ns1 p.mp4
cajas v320x180 w160x90 x400x225 k480x270 h240x135 j106x60
suena true play true true
falta NotSupportedError 4 3
sin tocar NotAllowedError
ms open NaN
ini Infinity
huecos 0.1-1.1,2.1-3.1
doble InvalidStateError
lleno 0.1-3.1
anda true play playing
otra calidad 0.1-5.1
cambia 80x46 true
quita 1.1-5.1
sin datos true rs1
fin ended 6.1
acaba true true true
NotSupportedError
suelta closed 0 0
worker lenta true true
hondo 2200
sin fin RangeError"""
    r = subprocess.run([str(MOTOR), B + "1032/video.html", "-q", "-t", "60000", "-f", "window.LISTO", "-e", "fin()"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_MEDIO_DUR="6000", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0"))
    o = r.stdout.strip().splitlines()
    for k, l in enumerate(ESP.splitlines()): di(l in o, "video: " + l, "\n".join(o)[-1500:] + r.stderr[-300:] if k == 0 else next((x for x in o if x.split(" ")[0] == l.split(" ")[0]), "falta"))
if toca("1033"):                             # SOMA_1033_COMPOSITOR: pintada a tiras o de una vez, la pagina es la misma
    for f in ("967_maqueta", "975_retoques", "976_emoji", "963_transforma", "1019_portadas", "1010_letras", "1023_elementos"):
        r = subprocess.run([str(MOTOR), B + f + ".html", "-q", "-t", "500"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_TIRAS="2", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
        di("TIRAS 0 filas distintas" in r, "a tiras: " + f, r[-400:])
if toca("1034"):                             # SOMA_1034_REPINTA: cada vez que un cambio de estilos se queda con la maquetacion que habia, la que saldria es la misma: cajas y puntos
    for s in (7, 101, 2024, 31337):
        r = subprocess.run([str(MOTOR), B + "1034_repinta.html?s=%d" % s, "-q", "-t", "1500" if not os.environ.get("SAN") else "9000", "-e", "fin()"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_REPINTA="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
        v = re.search(r"REPINTA (\d+) veces sin recolocar y (\d+) solo un trozo, (\d+) mal", r); di("BIEN" in r and v and int(v[1]) > 30 and int(v[2]) > 30 and v[3] == "0", "repintar sin recolocar, semilla %d" % s, r[-500:])
if toca("1036"):                             # SOMA_1036_RECOLOCA: recolocar solo lo que cambia da lo mismo que recolocarlo todo, tambien metiendo, quitando y moviendo elementos
    for s in (3, 41, 123, 777):
        r = subprocess.run([str(MOTOR), B + "1036_recoloca.html?s=%d&n=160" % s, "-q", "-f", "hecho", "-e", "fin()"], capture_output=True, text=True, errors="replace", timeout=600, env=dict(os.environ, BANCO_REPINTA="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
        v = re.search(r"REPINTA (\d+) veces sin recolocar y (\d+) solo un trozo, (\d+) mal", r); di("BIEN" in r and v and int(v[2]) > 60 and v[3] == "0", "recolocar solo un trozo, semilla %d" % s, r[-900:])
if toca("1038"):                             # SOMA_1038_DEPRISA: reglas de hermanos, clases y posiciones, y cambios del arbol, al azar: la pasada corta de estilos da lo mismo que la entera
    for s in (2, 13, 47, 91):
        r = subprocess.run([str(MOTOR), B + "1038_hermanos.html?s=%d&n=40" % s, "-q", "-f", "hecho", "-e", "fin()"], capture_output=True, text=True, errors="replace", timeout=600, env=dict(os.environ, BANCO_INC="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0"))
        v = re.search(r"cortas (\d+), elementos \d+, distintos (\d+);", r.stderr); di("BIEN" in r.stdout and v and int(v[1]) > 20 and v[2] == "0", "estilos de lo que cambia, semilla %d" % s, (r.stdout + r.stderr)[-900:])
if toca("1037"):                             # SOMA_1037_COMPLETA: requestFullscreen con un clic, tambien dentro de un marco
    r = motor("1037/completa.html", "-q", "-t", "400", "-c", "60 50", "-f", "window.UNO", "-c", "20 135", "-f", "window.DOS", "-e", "fin()")
    di("MAL" not in r and r.count("bien ") == 17 and "aviso v v\nbien ocupa" in r and "aviso f nada" in r, "pantalla completa", r)
if toca("1012"):                             # SOMA_1012_BAJAR: lo que la pagina manda a Descargas
    r = motor("bajar_1012.html", "-q", "-t", "300", *sum([["-e", "baja(%d)" % i, "-t", "250"] for i in range(7)], []), "-e", "document.title+location.pathname"); g = [l for l in r.splitlines() if l.startswith("BAJA ")]
    di(g == ["BAJA informe.csv|8||a;b;c", "BAJA dibujo.png|%s||PNG" % (g[1].split("|")[1] if len(g) > 1 else "?"), "BAJA texto.txt|4||hola", "BAJA bajar_1012.txt|5|bajar_1012.txt|dato", "BAJA cuentas de mayo.csv|8|adjunto|a;b", "BAJA a\u00f1o.csv|8|adjunto|a;b"], "descargas (1012)", r)
    di("1012/bajar_1012.html" in r and "OTRA" not in r, "la pagina sigue donde estaba", r)
if toca("1023"):                             # SOMA_1023_ELEMENTOS: lo que se puede pulsar, dicho por el motor
    r = motor("1023_elementos.html", "-q", "-t", "300", "-E"); L = [l.split("\t") for l in r.splitlines() if "\t" in l]; E = {l[6]: l for l in L[1:] if len(l) >= 10}
    di(L and L[0][:5] == ["P", "0", "0", "1280", "800"], "la cabecera con la vista", r)
    di([l[0] for l in L[1:] if l[0] != "x"] == list("aabbobtcetetkrsmekbbbamb"), "los tipos, en el orden de la pagina", r)
    for no in ("sin destino", "Tapado", "no se ve", "tampoco", "Muy abajo", "No se ve"): di(no not in E, "no sale lo que no recibiria un clic: " + no, r)
    di("secreto-1023" not in r and int(E["(pw)"][1]) & 512, "la contrasena no sale; solo que hay algo escrito", r)
    m = {k: int(E[k][1]) for k in E}
    di(m["Usuario"] & 4 and m["Entrar"] & 4 and not m["Buscar"] & 28, "el formulario con contrasena queda marcado, el buscador no", str(m))
    di(m["(numero)"] & 8 and m["Pagar ahora"] & 8 and m["Acepto"] & 1, "el de pago y la casilla marcada", str(m))
    di(m["Bajar el manual"] & 32 and m["Quieto"] & 2 and m["Dentro del marco"] & 128, "descarga, desactivado y dentro de un marco", str(m))
    di("Quiero el bolet\u00edn" in E, "una casilla se llama como su <label for>", r)
    di(m["Aceptar y seguir"] & 2048 and not m["Aceptar el contrato"] & 2048 and not m["Pulsar"] & 2048, "el boton de un aviso de cookies, y solo ese", str(m))
    di(m["Usuario"] >> 12 == m["Entrar"] >> 12 == 1 and m["Buscar productos"] >> 12 == m["Buscar"] >> 12 == 2 and m["Pagar ahora"] >> 12 == 3 and m["Pulsar"] >> 12 == 0, "de que formulario es cada cosa", str(m))
    di("En su ranura" in E, "un boton dentro de un componente se llama como lo que le ponen", r)
    di(E["(pais)"][7] == "Francia" and E["(pais)"][9] == "Espa\u00f1a|Francia|Italia" and E["Usuario"][7] == "ana" and E["Primer enlace"][8] == "/uno", "valores, opciones y destinos", r)
    pide = ["Primer enlace", "Pulsar", "Tarjeta con algo dentro", "Con rol", "Buscar", "Acepto", "Dibujada", "Pagar ahora", "Ayuda", "Dentro del marco"]
    v = motor("1023_elementos.html", "-q", "-t", "300", *sum([["-c", "%s %s" % (E[k][2], E[k][3])] for k in pide], []), "-e", "VISTOS.join()+'|'+document.getElementById('fa').checked").strip().splitlines()[-1]
    di(v == "e1,b1,p1d,rol,busb,ac,lfa,fa,paga,ayuda,dentro|true", "un clic en el punto de cada cosa lo recibe ella", v)
    r2 = motor("1023_elementos.html", "-q", "-t", "300", "-y", "2000", "-E")
    di("Muy abajo" in r2 and "Primer enlace" not in r2 and "Ayuda" in r2 and r2.startswith("P\t0\t1618"), "con la pagina corrida sale lo de abajo y lo fijo", r2)
    s = (R / "src/user/websvc.c").read_text(encoding="utf-8"); di("W3C_ELEMS" in s and "wp_elementos" in s, "la lista llega al nucleo por W3C_ELEMS")
if toca("1098"):                             # SOMA_1098_ENCAJE: lo que se veia mal en webs de verdad (los mismos numeros que da Chrome)
    CLIC = "scrollTo(0,e1.getBoundingClientRect().y-50);todo()"
    r = motor("encaje_1098.html", "-q", "-t", "200", "-e", CLIC)
    di("a1:100,0,236,30 a2:50,40,240,30 a3:0,48,336,48 a4:0,40,336,26 a5:168,0,100,30 | c4:0,0,168,20 | c1:92 c2:55 c3:55 c5:168 c6:168 | d1:0,161,200,166 d2:0,0,2,56 d3:5,2,7,20 d4:118,0,100,20 | d5:0 | e1 | open200<i>ranura</i> | 2 | false | CHAMART\u00cdN | s\u00e1b\u20ac" in r, "flotantes, flex, celdas, sombra declarada y letras de un octeto", r)
    r = motor("encaje_1098.html", "-q", "-t", "200", "-e", "var p=b2.getBoundingClientRect(),q=b3.getBoundingClientRect(),y=b1.getBoundingClientRect().y;[p.right-q.right,p.y-q.y,document.elementFromPoint(300,y+5).id,document.elementFromPoint(b1.getBoundingClientRect().x-5,y+5).id].join()")
    di("0,0,,b1" in r, "un absoluto dentro de un enlace en linea se mide con el enlace", r)
    x = motor("encaje_1098.html", "-q", "-t", "200", "-e", "(function(){var b=h.shadowRoot.getElementById('l2').getBoundingClientRect();return 'PTO '+Math.round(b.x+b.width/2)+' '+Math.round(b.y+b.height/2+scrollY)})()"); x = re.search(r"PTO (\d+ \d+)", x)
    r = motor("encaje_1098.html", "-q", "-t", "200", "-c", x.group(1) if x else "0 0", "-e", "'R2 '+h.shadowRoot.getElementById('r2').checked"); di("R2 true" in r, "pulsar un <label for> dentro de un arbol sombra", r + str(x))
    J = "'abcdefghijklmnopqrstuvwxyz'.split('').map(function(x){var e=document.getElementById(x),p=e.parentNode.getBoundingClientRect();e=e.getBoundingClientRect();return x+':'+[e.x-p.x,e.y-p.y,e.width,e.height].map(Math.round).join()}).filter(function(x){return !/^[ux]/.test(x)}).join(' ')"
    r = motor("pistas_1098.html", "-q", "-w", "1280", "-h", "800", "-t", "100", "-e", J)
    di("a:0,0,358,44 b:0,6,64,10 c:105,6,205,32 d:318,6,40,10 e:3,44,355,32 f:4,0,90,10 g:102,0,205,32 h:315,0,20,10 i:0,0,120,162 j:6,46,108,30 k:6,116,108,20 l:6,46,108,70 m:6,116,108,40 n:6,48,108,7 o:6,118,108,7 p:0,23,89,12 q:70,6,70,9 r:0,0,193,20 s:207,0,193,20 t:7,0,9,100 v:7,0,9,18 w:16,2,9,18 y:0,0,300,9 z:0,0,886,9" in r, "subgrid, cajas anonimas con max-width en %, columnas, vertical-align y tablas con %", r)
    r = motor("altos_1098.html", "-q", "-w", "1280", "-h", "800", "-t", "100", "-e", "'cdefgijklmnopq'.split('').map(function(x){var e=document.getElementById(x),p=e.parentNode.getBoundingClientRect();e=e.getBoundingClientRect();return x+':'+[e.y-p.y,e.height].map(Math.round).join()}).join(' ')+' r:'+r.offsetHeight")
    di("c:24,452 d:24,452 e:0,252 f:0,250 g:0,460 i:0,202 j:0,252 k:0,552 l:0,150 m:0,150 n:10,150 o:10,150 p:0,120 q:120,30 r:18" in r, "topes de alto en % y un titulo con balance que cabe en un renglon", r)
    r = motor("varios_1098.html", "-q", "-w", "1280", "-h", "800", "-t", "400", "-e", "'abcdefghijklmnopqr'.split('').map(function(x){var e=document.getElementById(x),p=e.parentNode.getBoundingClientRect();e=e.getBoundingClientRect();return x+':'+(x>'e'&&x<'i'?[e.width]:x=='k'?[e.y-p.y]:[e.x-p.x,e.width,e.height]).map(Math.round).join()}).join(' ')")
    di("a:0,150,60 b:0,75,30 c:0,150,60 d:0,100,40 e:0,20,20 f:150 g:116 h:230 i:0,30,20 j:0,23,36 k:9 l:0,400,24 m:0,195,24 n:0,20,30 o:0,100,25 p:0,30,5 q:0,9,5 r:7,1266,5" in r, "imagenes con tope en %, iconos de 1em, columnas, float en un flex, unset, inherit y valores que no valen", r)
    r = motor("encaje_1098.html", "-q", "-t", "50", "-e", (R / "tests/web/intl_1098.js").read_text(encoding="utf-8"))
    di('i12g.i345d,f50l~c\u20ac|12,00 euros|\u20ac1,234.50|12,3~%|12~mil|12 km|5,00-8,00~\u20ac|12.345.678.901.234.567.890|viernes, 12 de febrero de 2027, 9:05|12 feb|12 February 2027|12\u201314 feb|5|12/2/2027, 9:05:03|9:05 AM|910a\xe1Bn\xf1z|Malaga Nono|1|Portugal|a, b e i' in r, "Intl: partes, moneda, rangos, fechas largas, orden con acentos y normalize", r)
    r = motor("plantillas_1098.html", "-q", "-t", "100", "-e", "document.title"); di("todo bien 11" in r, "lo de dentro de un <template> sale en innerHTML y se copia con el", r)
    r = motor("dibujo_abierto_1098.html", "-q", "-t", "50", "-e", "document.title"); di("abody bbody cforeignObject ddesc etitle fsvg gsvg hsvg ia jbody kbody mbody nmi omath pbody" in r, "un <svg> o un <math> sin cerrar se cierra con el primer <div>", r)
    r = motor("dibujo_abierto_1098.html", "-q", "-t", "50", "-e", "(function(){var r=[];['MutationObserver','IntersectionObserver','ResizeObserver','Headers'].forEach(function(n){var k=0;for(var p in new window[n](function(){}))k+=p=='observe'||p=='append';r.push(k)});return 'VE'+r.join('')})()"); di("VE1111" in r, "los metodos de las interfaces se ven con for in: asi las copia Zone.js", r)
    r = motor("zona_1098.html", "-q", "-t", "800", "-e", "Object.keys(C).sort().map(function(k){return k+C[k]}).join()"); di("atr1,div1,doc2,fr1,img1,scr1,xhr1" in r, "un onload redefinido por la pagina (Zone.js) avisa una vez, no dos", r)
    t = tempfile.mktemp(suffix=".ppm"); motor("esquina_1098.html", "-q", "-w", "400", "-h", "200", "-t", "100", "-o", t); b = Path(t).read_bytes()[-400 * 200 * 3:]; os.unlink(t)
    di(min(b[(20 * 400 + 390) * 3:(21 * 400) * 3]) > 240, "una esquina redonda que se sale por la derecha no es negra", str(list(b[(20 * 400 + 390) * 3:(21 * 400) * 3])))
if toca("1100"):                             # SOMA_1100_PAGINA: lo que quedaba en web_page.c (los mismos valores que da Chrome)
    r = motor("pagina_1100.html", "-q", "-w", "800", "-h", "600", "-t", "500", "-e", "var g=document.getElementById('g').getBoundingClientRect(),h=document.getElementById('h').getBoundingClientRect();'<<'+R.concat(['G '+g.width+','+g.height+' H '+h.height]).join('|')+'>>'")
    di(all(x in r for x in ("a flex: 2 3 40%|a gap: 5px 9px|", "|c top: 50px|c bottom: 20px|c inset: 50px 310px 20px 40px|c inset-inline: 40px 310px|", "|d inset: 20px -5px -20px 5px|", "|e flex: 0 0 auto|", "|f inset: 1px 2px 3px 4px|f inset-inline: 4px 2px|f margin-block: 1px|f border-radius: 4px 5px|f outline: 3px none rgb(0, 0, 0)|f transform-origin: 390px 12px|f background: rgba(0, 0, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box|")), "getComputedStyle de las formas cortas", r)
    di("|sombra truetruedivlabel,divinput,divlabel,divinput|fuera true|G 200,80 H 84>>" in r, "<label for> con click() en un arbol sombra y content: url(...)", r)
MEZ_1107 = [('a0', (24, 24), (255, 136, 0)), ('mezcla0', (54, 44), (0, 73, 0)), ('b0', (94, 74), (0, 136, 0)), ('fondo0', (134, 84), (255, 255, 0)), ('a1', (182, 24), (255, 136, 0)), ('mezcla1', (212, 44), (0, 73, 0)), ('b1', (252, 74), (0, 136, 255)), ('fondo1', (292, 84), (255, 255, 0)), ('a2', (340, 24), (255, 255, 0)), ('mezcla2', (370, 44), (0, 136, 255)), ('b2', (410, 74), (0, 136, 255)), ('fondo2', (450, 84), (255, 255, 0)), ('a3', (498, 24), (255, 195, 0)), ('mezcla3', (528, 44), (255, 126, 128)), ('b3', (568, 74), (126, 195, 128)), ('fondo3', (608, 84), (255, 255, 0)), ('a4', (24, 122), (255, 136, 0)), ('mezcla4', (54, 142), (255, 199, 255)), ('b4', (94, 172), (0, 136, 255)), ('fondo4', (134, 182), (255, 255, 0)), ('a5', (182, 122), (255, 255, 255)), ('mezcla5', (212, 142), (255, 119, 0)), ('b5', (252, 172), (255, 119, 0)), ('fondo5', (292, 182), (255, 255, 255)), ('a6', (340, 122), (255, 136, 0)), ('mezcla6', (370, 142), (255, 255, 0)), ('b6', (410, 172), (0, 136, 255)), ('fondo6', (450, 182), (255, 255, 0)), ('a7', (498, 122), (255, 136, 0)), ('mezcla7', (528, 142), (255, 126, 255)), ('b7', (568, 172), (0, 136, 255)), ('fondo7', (608, 182), (255, 255, 0))]      # de Chrome
if toca("1107"):                             # SOMA_1107_GRUPOS: el mapa de openstreetmap.org salia blanco, su logotipo recortado y sus iconos descolocados (los mismos colores que da Chrome)
    t = tempfile.mktemp(suffix=".ppm"); r = motor("grupos_1107.html", "-q", "-w", "640", "-h", "320", "-t", "600", "-o", t, "-e", "(function(){var c=document.createElement('canvas').getContext('2d'),f=function(){c.font='14px Arial';c.measureText('hola');c.font='20px ic1107';return c.measureText('\\uf658').width},o=[f(),f(),b.offsetWidth];b.style.color='red';o.push(b.offsetWidth);return '<<'+o+'>>'})()")
    b = Path(t).read_bytes()[-640 * 320 * 3:]; os.unlink(t); px = lambda x, y: tuple(b[(y * 640 + x) * 3:(y * 640 + x) * 3 + 3])
    cerca = lambda a, c: all(abs(p - q) < 4 for p, q in zip(a, c)); peor = [(k, p, px(*p), c) for k, p, c in MEZ_1107 if not cerca(px(*p), c)]
    di(not peor, "mix-blend-mode mezcla con lo de su contexto de apilamiento y no con lo de detras: %d puntos" % len(MEZ_1107), str(peor[:4]))
    di(cerca(px(70, 275), (0, 255, 0)), "un SVG con medidas y sin viewBox se estira como una foto", str(px(70, 275)))
    di("<<20,20,20,20>>" in r, "un icono de una fuente de 300 unidades mide lo mismo despues de medir otra letra", r)
if toca("1111"):                             # SOMA_1111_FETCH_CACHE: lo que pide el JavaScript pasa por la cache: lo mismo que da Chrome, y pidiendo al servidor las mismas veces
    r = motor("cache_1111.html", "-q", "-t", "15000", "-f", "document.title!='...'", "-e", "'<<'+document.title+'>>'"); r = (re.search("<<(.*)>>", r) or [0, r])[1].split(" | ")
    for x in ("a 200:1:unoe 200:1:unoe", "b 200:1:uno 200:1:uno", "c 200:1:- 200:1:-", "d 200:1:- 200:1:-", "e 200:1:- 200:2:- 200:2:-", "f 200:1:uno 200:2:uno", "g 200:1:uno 200:2:uno 200:2:uno", "h 200:1:unoe 200:1:unoe 200:1:unoe", "i 200:1:unoe 200:1:unoe",
              "j TypeError 200:1:uno 200:1:uno", "k 200:1:uno 200:1:uno", "l 200:1:uno 200:1:uno", "m 200:1:uno 200:1:uno", "n TypeError", "o 200:1:unoe 200:2:unoe", "p 200:1:unoe 304:mal0:unoe", "q 200:1:uno 200:1:uno", "r 200:1:- 200:1:-", "s 200:1:- 200:1:-",
              "veces a1+1 b1+0 c1+0 d1+0 e2+0 f2+0 g2+0 h1+1 i1+0 j1+0 k1+0 l1+0 m1+0 n2+0 o2+0 p1+1 q1+0 r1+1 s1+0"): di(x in r, "fetch y la cache: " + x, str(r))
if toca("1113"):                             # SOMA_1113_TROZOS: lo que se mueve solo se repinta en su sitio: tras cada trozo, la ventana es igual que pintada entera
    for q in ["nada", "pega", "fija", "velo", "cristal", "solo", "lejos"] + ["%s-%d" % (a, i) for a in ("nada", "pega", "velo") for i in range(19)]:
        r = subprocess.run([str(MOTOR), B + "trozos_1113.html#" + q, "-q", "-w", "1000", "-h", "600", "-t", "700"] + (["-y", "90", "-t", "500"] if "-" not in q else []), capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
        v = re.search(r"ventana: entera (\d+) veces.*solo un trozo (\d+),.*miradas (\d+), mal (\d+)", r); a, i = (q.split("-") + ["-1"])[:2]
        di(v and v[4] == "0" and (int(v[2]) == 0 if q in ("fija", "cristal", "solo", "lejos") else int(v[3]) > 0 or int(i) in range(3, 10)) and (q != "lejos" or int(v[1]) < 9) and (int(i) not in (0, 1, 2, 4, 10, 11, 12, 13, 14, 15, 16, 17, 18) or int(v[1]) < 6), "a trozos: " + q, r[-500:])
if toca("1117"):                             # SOMA_1117_FOTOS: las fotos grandes, enteras aunque tarden, y seguidas desde donde se cortaron
    r = motor("fotos_1117.html", "-q", "-t", "40000", "-f", "document.title!='...'", "-e", "'<<'+document.title+'>>'"); r = (re.search("<<(.*)>>", r) or [0, r])[1].split(" | ")
    for x in ("lenta 3200x1000 entera", "corta 700x400 entera", "cortas 700x400 entera", "sinrango 700x400 entera", "reducida 4400x2000 entera"): di(x in r, "foto " + x, str(r))
    di([d > 0 for a, d in PIDE if a.endswith("corta=2")] == [False, True, True] and [d for a, d in PIDE if a.endswith("no=1")] == [0, 0], "se pide desde donde iba", str(PIDE))
if toca("1114"):                             # SOMA_1114_SOMBRAS: con las esquinas guardadas, la sombra es la misma que calculandola (la segunda pasada, ya con ellas)
    for s in (7, 90, 4021):
        f = []
        for e in ("0", "1"):
            t = tempfile.mktemp(suffix=".ppm"); r = subprocess.run([str(MOTOR), B + "sombras_1114.html?s=%d" % s, "-q", "-w", "1200", "-h", "1600", "-t", "700", "-o", t, "-o", t], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_SOMBRA=e, ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); f.append(Path(t).read_bytes()); os.unlink(t)
        di(f[0] == f[1] and len(set(f[0][-300000:])) > 60, "sombras guardadas y calculadas, semilla %d" % s, r.stderr[-300:])
def como_chrome(n, *solo):                                                      # cada pagina de tests/web/<n> deja sus lineas en `o`, y su .txt son las que da Chrome (menos las que SOMA aun no iguala)
    for f in sorted((R / "tests/web" / n).glob("*.html")):
        if solo and f.stem not in solo: continue
        r = motor(n + "/" + f.name, "-t", (re.search(r"<!-- espera (\d+)", f.read_text(encoding="utf-8")) or [0, "900"])[1], "-q", *[x for i in range(0, max(112, f.with_suffix(".txt").read_text(encoding="utf-8").count("\n") + 40), 8) for x in ("-e", "o.slice(%d,%d).join(String.fromCharCode(10))" % (i, i + 8))]).split("\n")
        falta = [l for l in f.with_suffix(".txt").read_text(encoding="utf-8").split("\n") if l and l not in r]; di(not falta, "lo mismo que Chrome: " + f.stem, str(falta[:4])[:700])
def puntos(n, pag, pun, *a):                                             # el color de unos puntos de tests/web/<n>/<pag>.htm, como en Chrome
    f = R / ("build/banco/%s_%s_%d.ppm" % (n, pag, os.getpid())); motor("%s/%s.htm" % (n, pag), "-q", "-t", "1200", "-o", str(f), *a); d = f.read_bytes(); f.unlink(); w = int(d[3:].split()[0]); b = d.index(b"255\n") + 4; m = []
    for x, y, c in re.findall(r"(\d+),(\d+),([0-9a-f]{6})", pun):
        i = b + (int(y) * w + int(x)) * 3; q = d[i:i + 3]
        if max(abs(q[k] - int(c[k * 2:k * 2 + 2], 16)) for k in range(3)) > 7: m.append("%s,%s: %s en vez de %s" % (x, y, q.hex(), c))
    di(not m, n + " puntos: " + pag, "; ".join(m))
if toca("1129"): como_chrome("1129")                                    # SOMA_1129_MARCOS: un load por cada carga de un marco
if toca("1317"): como_chrome("1317")                                    # SOMA_1317_RECORRIDOS: las listas vivas
if toca("1318"): como_chrome("1318")                                    # SOMA_1318_NORMA: nombres, simbolos, name y length
if toca("1319"): como_chrome("1319")                                    # SOMA_1319_CSS: ::first-letter, word-spacing, tab-size...
if toca("1320"): puntos("1320", "fotos", "437,129,959de3 289,69,d9b5ea 49,197,a7b5ea 290,243,c085dc 210,41,a585dc 130,16,8885dc 189,241,9685dc 309,142,c085dc 407,127,7f9de3 310,105,d9b5ea 350,241,e1b5ea 330,244,ce85dc 236,209,e97272 30,81,9fb5ea 109,126,7b85dc 276,81,f3b5b5 244,206,f1aaaa 129,17,b8b5ea 310,40,d9b5ea 130,86,8885dc 230,30,c9b5ea 110,165,afb5ea 349,24,ce85dc 130,148,dd747f 89,243,afb5ea 248,205,dc6b7d 50,221,6d85dc 350,208,e1b5ea 230,229,c9b5ea 289,71,d9b5ea 262,194,ba2960 109,54,7b85dc 110,27,afb5ea 290,72,c085dc 55,419,59b77f 89,118,afb5ea 294,336,14a03c 334,366,14a03c 328,343,14a03c", "-w", "1000", "-h", "600")      # SOMA_1320_FOTOS
if toca("1322"): como_chrome("1322")                                    # SOMA_1322_PUERTOS: MessagePort a otro hilo o a otro marco
if toca("1323"): como_chrome("1323"); puntos("1323", "cristal", "179,57,000000 194,63,000000 188,94,000000 194,82,000000 167,42,000000 159,90,000000 131,82,000000 106,98,000000 121,178,7e3e58 148,201,a3aca1 132,195,8c6875 170,177,6c5986 174,186,604981 102,217,81334a 128,197,845468 136,182,947e83 150,181,a2aca3 198,222,4a3381 110,179,7f334c 180,210,553b7e 387,109,cecece 347,101,e9e9e9 442,101,e9e9e9 357,150,000000 358,111,c2c2c2 442,111,c2c2c2 368,121,737373 356,135,181818 443,144,030303 411,114,acacac 354,145,030303 356,158,000000 380,120,7b7b7b 333,124,5b5b5b", "-w", "540", "-h", "260")      # SOMA_1323_AL_DETALLE
if toca("1324"): como_chrome("1324")                                     # SOMA_1324_NOMBRE: mensajes de error de Chrome, selectores que no valen, errores del DOM, la letra sin decir
if toca("1325"): como_chrome("1325")                                     # SOMA_1325_FOTOS: descodificar a su tamano y solo las de cerca, orientacion Exif, drawImage de una sin descodificar
if toca("1330"):                                                                # SOMA_1330_BANCO_AUTONOMO: window.location = url, <script async>, setTimeout sin funcion; y el banco de navegacion autonoma con sus paginas
    como_chrome("1330"); r = subprocess.run([sys.executable, str(R / "tools/banco_web/autonomo.py"), "--local"], capture_output=True, text=True); di(r.returncode == 0, "los encargos del banco autonomo", "\n".join(l for l in r.stdout.split("\n") if not l.startswith("bien"))[:900])
if toca("1331"): como_chrome("1331")                                    # SOMA_1331_ESCRIBE: document.write en su sitio
if toca("1332"):                                                        # SOMA_1332_FONDO: cargada por detras de otra y vista luego, lo mismo que a la vista
    os.environ["BANCO_FONDO"] = "1"; como_chrome("1330", "navega"); como_chrome("1331"); como_chrome("1324"); del os.environ["BANCO_FONDO"]
if toca("1344"):                                                        # SOMA_1344_MENOS_MEMORIA: cada objeto con el sitio que necesita; las funciones del navegador, con objetos que no son de los suyos; y lo que ocupa
    for de in range(0, 4900, 700): r = motor("1344/ajenos.html", "-w", "800", "-h", "600", "-t", "500", "-q", "-e", "prueba(%d,%d)+' '+ULT" % (de, de + 700)).strip().split("\n")[-1]; di(r.startswith("bien "), "nada lee lo que un objeto ajeno no tiene, desde la %d" % de, r[-200:])
    def vivo(e): m = re.search(r"(\d+) KB vivos de JavaScript", subprocess.run([str(MOTOR), B + "1344/ocupa.html", "-q", "-t", "300", "-e", e], capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_MIDE="1", ASAN_OPTIONS="detect_leaks=0")).stderr); return int(m[1]) if m else -1
    b = vivo("1"); k = [(vivo("haz(%d)" % i) - b) * 1024 / 100000 for i in range(5)]      # {}, {a,b}, [], una funcion y { x: 1 } leido de un JSON, cien mil de cada
    di(b > 0 and all(x < y for x, y in zip(k, (115, 147, 115, 131, 147))), "lo que ocupa cada uno, con su hueco en la lista (eran 154, 186, 154, 154 y 186)", str([round(x) for x in k]))
if toca("1343"):                                                        # SOMA_1343_A_LA_VEZ: recoger la memoria de JavaScript con la pagina en marcha; cada recogida se repite parada y lo que falte por marcar se cuenta (HL_GC_FALTA)
    def vez(pag, espera, expr, **e):
        os.environ.update(e, BANCO_MIDE="1"); r = motor(pag, "-w", "900", "-h", "400", "-t", espera, "-q", "-e", expr); [os.environ.pop(k) for k in list(e) + ["BANCO_MIDE"]]
        m = re.search(r"recogidas a la vez (\d+), rondas (\d+), falta (\d+)", r); return r, [int(x) for x in m.groups()] if m else [0, 0, -1]
    A = dict(HL_GC_FALTA="1", HL_GC_ALAVEZ="1", HL_GC_MIN="0", HL_GC_POCO="50", HL_GC_STRESS="40000", BANCO_ALAVEZ="1")
    r, n = vez("1343/vivo.html#8000", "9000", "R + ' ' + M", **A); di("bien bien" in r, "todo sigue en su sitio, y en el marco tambien", r[-300:])
    if n[0]: di(n[2] == 0 and n[1] > n[0], "nada en uso se queda sin marcar", str(n))
    else: print("  (este Linux no dice que paginas se escriben: se ha recogido todo parado)")
    for pg in ("1008_firme.html", "1023_elementos.html"): r, n = vez(pg, "1500", "1", **dict(A, HL_GC_STRESS="3000", HL_GC_POCO="0")); di(n[2] == 0, "con varios montones a la vez, " + pg, str(n))
if toca("1342"):                                                        # SOMA_1342_DETRAS: lo que tenia parada la pagina sin ser JavaScript: expresiones que miran hacia atras, y dibujos SVG a su medida para verlos a 30 puntos
    r = motor("1342/escudos.html", "-w", "1000", "-h", "700", "-t", "300", "-q", "-e", "limpia(60)").strip().split("\n")[-1]; m = re.fullmatch(r"60 (\d+) (\d+)", r); di(m and m.group(1) == "240" and int(m.group(2)) < 1500, "limpiar 60 direcciones largas con (?<=...) (eran 50 s)", r)
    r = motor("1342/escudos.html", "-w", "1000", "-h", "700", "-t", "1500", "-q", "-o", "/tmp/s1342.ppm", "-e", "mide()").strip().split("\n")[-1].split(); di(r[:3] == ["40x40x1200x1200", "60x60x1200x1200", "50x50x1200x1200"] and r[18] == "40x40x192x96" and len(r) == 31, "lo que mide un SVG se sabe sin dibujarlo", str(r))
    d = open("/tmp/s1342.ppm", "rb").read()[-1000 * 700 * 3:]; px = lambda x, y: tuple(d[(y * 1000 + x) * 3:(y * 1000 + x) * 3 + 3]); G = (238, 238, 238); rojo = lambda c: c[0] > 180 and c[1] < 40
    di(px(560, 14) == G and rojo(px(585, 14)) and rojo(px(617, 14)) and px(641, 14) == G, "un SVG en una caja de otra forma no se estira", str([px(x, 14) for x in (560, 585, 617, 641)]))
    di(px(704, 10) == G and rojo(px(720, 11)) and rojo(px(747, 11)) and px(765, 10) == G, "un SVG con object-fit: contain no sale aplastado", str([px(x, 11) for x in (704, 720, 747, 765)]))
if toca("1340"):                                                        # SOMA_1340_ENCIMA: quien va encima de quien con un z-index enorme, `revert`, las casillas pegadas de una rejilla, y medir sin rehacerlo todo cada vez
    r = motor("1340/apila.html", "-w", "1000", "-h", "500", "-t", "200", "-q", "-e", "q()").strip().split("\n")[-1]; di(r == "a1 r a2 r a3 r a4 v a5 r a6 DIV a7 r a8 r a9 r b1 r b2 r b3 r b4 DIV", "un z-index de 2147483647 es uno mas: manda el orden de la pagina", r)
    r = motor("1340/dialogo.html", "-w", "400", "-h", "300", "-t", "200", "-q", "-e", "abre()").strip().split("\n")[-1]; di(r == "d p g", "un <dialog> modal y un popover van por encima de un z-index de 2147483647", r)
    q = dict(x.split(" ", 1) for x in motor("1340/vuelve.html", "-w", "900", "-h", "700", "-t", "300", "-q", "-e", "mide()").split("\n") if re.match(r"(HEAD|TITLE|[a-z]{1,2}) \S+ rgb", x)); cero = " rgb(0, 0, 0) 16px 400 0px 0px 0px 0px 0px 0px disc 0px"
    sale = dict([(k, v + cero) for k, v in (("HEAD", "none"), ("TITLE", "none"), ("s", "none"), ("a", "block"), ("li", "list-item"), ("z", "block"), ("h", "block"), ("i", "inline"), ("t", "table"), ("tr", "table-row"), ("td", "table-cell"), ("j", "block"))],
        b="block rgb(0, 0, 0) 32px 700 21px 0px 21px 0px 0px 0px disc 0px", c="block rgb(0, 0, 0) 16px 400 16px 3px 3px 3px 0px 0px disc 0px", d="block rgb(0, 0, 0) 16px 400 0px 0px 0px 0px 40px 0px disc 0px", e="inline-block rgb(0, 0, 0) 16px 400 0px 0px 0px 0px 6px 1px disc 2px",
        f="inline rgb(0, 0, 238) 16px 400 0px 0px 0px 0px 0px 0px disc 0px", g="flex rgb(1, 2, 3) 16px 400 7px 7px 7px 7px 0px 0px disc 0px", k="block rgb(0, 0, 0) 16px 400 1px 1px 13px 1px 0px 0px disc 0px")
    di(len(sale) == 19 and q == sale, "`revert` vuelve a lo del navegador, y `revert-layer` a la capa de debajo", str([(k, sale[k], q.get(k)) for k in sale if q.get(k) != sale[k]][:3]))
    r = motor("1340/suelto.html", "-w", "800", "-h", "600", "-t", "300", "-q", "-e", "areas()", "-e", "selectores()", "-e", "reloj()", "-t", "100", "-e", "reloj()", "-t", "100", "-e", "mide()").strip().split("\n")[-5:]
    di(r[0] == "150,0,300 40,20,560", 'grid-template-areas: ". .main. ." son cinco casillas', r[0])
    di(len(r) == 5 and r[1] == "1 0 1 1 1 SyntaxError SyntaxError 1 1 SyntaxError 1 true true", "un selector sin cerrar al final vale, como en Chrome", str(r))
    di(len(r) == 5 and r[2:4] == ["true true"] * 2, "el reloj de las animaciones no avanza dentro de una tarea, y si entre una y otra", str(r))
    m = re.fullmatch(r"(\d+) (\d+) (\d+)", r[-1]); di(m and m.group(1) == m.group(2) and int(m.group(2)) > 9000, "medir 9.000 cajas de un almacen de iconos, con algo que se mueve en la pagina (en 15 s daba tiempo a 70)", r[-1])
    r = subprocess.run([str(MOTOR), B + "1340/dibujo.html", "-w", "400", "-h", "100", "-t", "200", "-q", "-m", "20 20", "-e", "anda()", "-t", "100", "-t", "300", "-o", "/tmp/s1340.ppm"], capture_output=True, text=True, errors="replace", timeout=200, env=dict(os.environ, BANCO_SVG="1")).stdout
    d = open("/tmp/s1340.ppm", "rb").read()[-400 * 100 * 3:]; c = [tuple(d[(20 * 400 + x) * 3:(20 * 400 + x) * 3 + 3]) for x in (20, 70, 120, 170)]
    di("mal 0, viejos 0" in r and c == [(0, 255, 0)] * 3 + [(255, 0, 0)], "un dibujo cambia con el raton encima, con una animacion y con el color de la pagina, y solo entonces se rehace", str(c) + r[-60:])
if toca("1339"):                                                        # SOMA_1339_CNN: lo que mide un script es siempre lo de ahora, y con miles de reglas :has() y entre hermanos los estilos se rehacen solo donde toca
    r = motor("1339/mide.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-e", "seguido(3500)+' '+cabe(480)").strip().split("\n")[-1]; di(r == "mal 0 50 480", "medir mucho rato seguido no da medidas viejas", r)
    def r1339(que): return subprocess.run([str(MOTOR), B + "1339/reglas.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-e", que], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_INC="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stderr
    for sem in (11, 222, 3333, 44444): m = re.search(r"INC pasadas enteras (\d+), cortas (\d+), elementos (\d+), distintos (\d+)", r1339("paso(200,%d)" % sem)); di(m and int(m.group(2)) > 150 and m.group(4) == "0", "reglas al azar: la pasada corta da lo mismo que la entera (semilla %d)" % sem, str(m and m.group(0)))
    m = re.search(r"cortas (\d+), elementos (\d+), distintos (\d+)", subprocess.run([str(MOTOR), B + "1339/reglas.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-e", "cuerpo(20)"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_INC="2", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stderr)
    di(m and int(m.group(2)) < 12000, "meter y quitar cosas en <body> no rehace la pagina entera (eran 186.000 elementos)", str(m and m.group(0)))
if toca("1338"):                                                        # SOMA_1338_MEDIDAS: los scripts leen y escriben en pixeles de la pagina: con cualquier zoom ven lo mismo (-C 1, en los de arriba, es leer puntos de pantalla, para medir lo que hay)
    def sc(w, h, *z): r = motor("1338/scripts.html", "-w", str(w), "-h", str(h), "-t", "300", "-q", *z, "-e", "todo()", "-t", "200", "-e", "avisos()").split("\n"); return ([x for x in r if x.startswith("ventana ")] or [""])[-1].split(" ; ") + [x for x in r if x.startswith("avisos ")]
    b = sc(1200, 800, "-Z", "100,0,0"); di(b == ["ventana 1200 800 0 0 1200 true false", "carrusel 50,60,140,100 200,60,140,100 350,60,140,100 500,60,140,100", "menu 300,180,120,30 300,210,180,60", "lienzo 300x80", "copia 0", "caja 250 true", "final true 780",
        "va 100 cab 0,0,1200,40 bajo cab", "menu2 300,80,120,30 300,110,180,60", "bajo bot bot BODY BODY", "estilo 600px 40px", "avisos io car true 1 ro 600x100 resize 1"], "scripts que miden y colocan, sin zoom", str(b))
    for n, w, h, z in (("pinza al 172", 1200, 800, ("-Z", "172,0,0")), ("pinza al 200", 1200, 800, ("-Z", "200,0,0")), ("Ctrl + al 150", 1800, 1200, ("-B", "150")), ("Ctrl - al 80", 960, 640, ("-B", "80"))):
        r = sc(w, h, *z); q = b if z[0] == "-Z" else b[:-1] + [b[-1].replace("resize 1", "resize 2")]      # con Ctrl + la ventana mide otra cosa, y se avisa; con los dedos, no
        di(r == q, "y con zoom ven lo mismo: " + n, str([(x, y) for x, y in zip(r, q) if x != y][:3]))
    EST = "(function(){var o=[];['a','s'].forEach(function(i){var c=getComputedStyle(document.getElementById(i));Array.from(c).concat(['background','outline','border','font','translate','margin','inset','flex','gap']).forEach(function(k){o.push(i+' '+k+': '+c.getPropertyValue(k))})});return o.join('\\u0001')})()"
    def es(*z): return dict((x.strip().split(": ", 1) + [""])[:2] for x in motor("1338/estilo.html", "-w", "1200", "-h", "800", "-t", "300", "-q", *z, "-e", EST).split("\x01") if ": " in x)
    e1 = es("-Z", "100,0,0")
    for z in ("172", "200"): e2 = es("-Z", z + ",0,0"); d = [(k, e1[k], e2.get(k)) for k in e1 if e1[k] != e2.get(k)]; di(len(e1) > 900 and not d, "getComputedStyle entero, al %s %%" % z, "%d; %s" % (len(e1), d[:4]))
    r = [x for x in motor("1338/scripts.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-Z", "200,600,400", "-e", "vv()", "-e", "scrollTo(0,500);vv()", "-Z", "100,600,400", "-e", "vv()").split("\n") if x.startswith("vv ")]
    di(r[:2] == ["vv 2 600 400 300 200 300 200 s 0,0 cab 0,0,1200,40", "vv 2 600 400 300 200 300 700 s 0,500 cab 0,0,1200,40"] and len(r) == 3 and re.fullmatch(r"vv 1 1200 800 0 0 0 (499|500|501) s 0,\1 cab 0,0,1200,40", r[2]), "visualViewport y la ventana de colocar", str(r))
    OYE = "window.Q=[];['mousemove','mousedown','click'].forEach(function(t){document.addEventListener(t,function(e){Q.push(t+' '+[e.clientX,e.clientY,e.pageX,e.pageY,e.offsetX,e.offsetY,e.target.id].join(','))},true)});0"
    for n, z, x, y in (("sin ampliar", ("-Z", "100,0,0"), 340, 190), ("al 200 %", ("-Z", "200,0,0"), 680, 380), ("al 200 %, ampliado en medio", ("-Z", "200,340,190"), 680, 380)):
        r = motor("1338/scripts.html", "-w", "1200", "-h", "800", "-t", "300", "-q", *z, "-e", OYE, "-c", "%d %d" % (x, y), "-e", "Q.join(' ')").strip().split("\n")[-1]
        di(r == "mousemove 340,190,340,190,40,10,bot mousedown 340,190,340,190,40,10,bot click 340,190,340,190,40,10,bot", "donde pulsa el raton, " + n, r)
if toca("1337"):                                                        # SOMA_1337_ANCLA: muy abajo en una pagina larga que al ampliar no crece exacta, lo que habia bajo los dedos sigue bajo los dedos
    r = [x for x in motor("1337/larga.html", "-w", "1200", "-h", "800", "-t", "400", "-q", "-C", "1", "-e", "pon()", "-e", "mide()", "-Z", "172,600,400", "-e", "mide()", "-Z", "337,600,400", "-e", "mide()", "-Z", "200,300,200", "-e", "mide()", "-Z", "100,300,200", "-e", "mide()").split("\n") if x.startswith("marca ")]
    try:
        v = [[int(n) for n in re.findall(r"-?\d+", x)] for x in r]; cerca = lambda a, x, y: abs(a[0] - x) <= 2 and abs(a[1] - y) <= 2
        di(len(v) == 5 and cerca(v[0], 600, 400) and cerca(v[1], 600, 400) and cerca(v[2], 600, 400) and cerca(v[3], 479, 319) and abs(v[4][1] - 260) <= 3 and v[4][3] == 0, "la marca sigue bajo los dedos", str(r))
        di(len(v) == 5 and abs(v[1][4] - ((v[0][4] + 400) * 172 // 100 - 400)) > 8 and abs(v[2][4] - ((v[0][4] + 400) * 337 // 100 - 400)) > 60, "y no es lo que sale de multiplicar (la pagina no crece exacta)", str(r))
        di(len(v) == 5 and v[4][5] == v[0][5] and abs(v[4][4] - v[0][4] - 140) <= 4, "de vuelta al 100 %, la pagina mide lo mismo", str(r))
    except (ValueError, IndexError): di(0, "la marca sigue bajo los dedos", str(r))
if toca("1336"):                                                        # SOMA_1336_ZOOM_ENTERO: con zoom (o ampliando con los dedos) todo crece lo mismo, nada se anima por eso, y cada foto sigue con su archivo
    r = [x for x in motor("1336/quieto.html", "-w", "1200", "-h", "800", "-t", "500", "-q", "-C", "1", "-e", "mide()", "-Z", "200,0,0", "-e", "mide()", "-e", "document.getElementById('b').className='x';mide()", "-t", "500", "-e", "mide()").split("\n") if x.startswith("a ")]
    di(r[:3] == ["a 400x100 b 200 f a.png 30 g a.png", "a 800x200 b 400 f a.png 60 g a.png", "a 800x200 b 400 f a.png 60 g a.png"], "cambiar el zoom no pone en marcha las transiciones ni cambia de foto", str(r[:3]))
    try: v = int(r[3].split()[3]); di(480 < v < 800, "las transiciones de la pagina siguen yendo", r[3])
    except (IndexError, ValueError): di(0, "las transiciones de la pagina siguen yendo", str(r))
    def med(*z): return dict((x.split("=")[0], tuple(int(v) for v in x.split("=")[1].split("x"))) for x in (motor("1336/medidas.html", "-w", "1200", "-h", "800", "-t", "700", "-q", "-C", "1", *z, "-e", "m()").strip().split("\n") or [""])[-1].split() if "=" in x)
    a1 = med(); a2 = med("-Z", "200,0,0"); mal_ = [(k, a1[k], a2.get(k)) for k in a1 if k not in a2 or abs(a2[k][0] - 2 * a1[k][0]) > max(2, a1[k][0] // 12) or abs(a2[k][1] - 2 * a1[k][1]) > max(2, a1[k][1] // 12)]
    di(len(a1) >= 45 and not mal_, "al 200 %, cada cosa mide el doble", "%d cosas; %s" % (len(a1), mal_[:5]))
    with tempfile.TemporaryDirectory() as d:
        def punto(f, x, y): b = Path(d, f).read_bytes(); m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+(\d+)\s", b); w = int(m.group(1)); i = m.end() + (y * w + x) * 3; return tuple(b[i:i + 3])
        for z, k in (((), 1), (("-Z", "200,0,0"), 2), (("-Z", "350,0,0"), 3.5)):
            f = d + "/f.ppm"; motor("1336/fondos.html", "-w", "1200", "-h", "800", "-t", "500", "-q", *z, "-o", f, "-t", "900", "-o", f, "-t", "500", "-o", f)
            try: v = [punto("f.ppm", int(x * k), int(y * k)) for x, y in ((10, 10), (90, 40), (10, 60), (150, 60), (10, 130), (150, 130), (10, 160), (70, 160), (150, 160))]
            except (OSError, AttributeError, IndexError, ValueError) as e: v = [str(e)[:60]]
            am, ro, ve, az, bl = (200, 200, 0), (255, 0, 0), (0, 160, 0), (0, 0, 255), (255, 255, 255)
            di(v == [am, am, ro, ve, az, am, ro, ve, bl], "los fondos y los iconos recortados de una lamina, al %d %%" % (k * 100), str(v))
if toca("1335"):                                                        # SOMA_1335_FIJOS: ampliada con los dedos, lo fijo y lo pegajoso van con la ventana de colocar: se quedan atras al bajar y vuelven al empujarla; lo que se pinta, donde dice la pagina
    with tempfile.TemporaryDirectory() as d:
        r = motor("1335/fijos.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-C", "1", "-e", "va(0,1000)", "-Z", "200,0,0", "-e", "va(0,0)", "-e", "va(0,300)", "-e", "va(0,2000)", "-o", d + "/a.ppm", "-e", "va(0,1500)", "-e", "va(0,1000)", "-o", d + "/b.ppm",
                  "-e", "va(700,1000)", "-e", "va(1300,1000)", "-Z", "100,0,0", "-e", "va(0,1000)")
        l = [x for x in r.split("\n") if x.startswith("cab ")]
        bien_ = ["cab 0,0,1200,40 pie 0,770,1200,30 peg 0,0,1200,20 en peg pie s 0,1000", "cab 0,0,2400,80 pie 0,1540,2400,60 peg 0,1200,2400,40 en cab DIV s 0,0", "cab 0,-300,2400,80 pie 0,1240,2400,60 peg 0,900,2400,40 en DIV DIV s 0,300",
                 "cab 0,-800,2400,80 pie 0,740,2400,60 peg 0,-800,2400,40 en largo pie s 0,2000", "cab 0,-300,2400,80 pie 0,1240,2400,60 peg 0,-300,2400,40 en largo largo s 0,1500", "cab 0,0,2400,80 pie 0,1540,2400,60 peg 0,200,2400,40 en cab largo s 0,1000",
                 "cab -700,0,2400,80 pie -700,1540,2400,60 peg -700,200,2400,40 en cab largo s 700,1000", "cab -1200,0,2400,80 pie -1200,1540,2400,60 peg -1200,200,2400,40 en cab largo s 1200,1000", "cab 0,0,1200,40 pie 0,770,1200,30 peg 0,0,1200,20 en peg pie s 0,1000"]
        di(l == bien_, "lo fijo con la pagina ampliada", str([(a, b) for a, b in zip(l, bien_) if a != b][:2]) + " %d lineas" % len(l))
        def punto(f, x, y): b = Path(d, f).read_bytes(); m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+(\d+)\s", b); w = int(m.group(1)); i = m.end() + (y * w + x) * 3; return tuple(b[i:i + 3])
        try: v = [punto("a.ppm", 10, 10), punto("a.ppm", 10, 770), punto("b.ppm", 10, 10), punto("b.ppm", 10, 770)]
        except (OSError, IndexError, ValueError, AttributeError) as e: v = [str(e)[:80]]
        di(v == [(255, 255, 255), (34, 102, 34), (34, 68, 102), (255, 255, 255)], "lo fijo se pinta donde dice la pagina", str(v))
if toca("1334"):                                                        # SOMA_1334_PINZA: ampliar con dos dedos no recoloca nada: todo mide lo mismo por el factor, el punto de los dedos no se mueve, y ni las consultas de medios ni la ventana que ve la pagina cambian
    def pin(*z): return (motor("1334/pinza.html", "-w", "1200", "-h", "800", "-t", "300", "-q", "-C", "1", *z, "-e", "mide()").strip().split("\n") or [""])[-1].replace("rgb(204, 34, 34)", "rojo").split(" ")
    b = pin(); di(b[:5] == ["1200", "800", "600", "500", "100"] and b[6:9] == ["0", "0", "false"], "pinza: sin ampliar", str(b))
    for z in (200, 350, 500):
        r = pin("-Z", "%d,650,525" % z); f = z / 100
        try: v = [float(x) for x in r[:8]]; ok = v[0] == 1200 and v[1] == 800 and float(r[11]) == 1200 * f and abs(v[2] + v[6] - 600 * f) <= 1 and abs(v[3] + v[7] - 500 * f) <= 1 and v[4] == 100 * f and abs(v[5] - float(b[5]) * f) <= float(b[5]) * f * .06 and abs(v[6] - 650 * (f - 1)) <= 1 and abs(v[7] - 525 * (f - 1)) <= 1 and r[8] == "false" and r[9:11] == ["1200", "rojo"]
        except (ValueError, IndexError): ok = False
        di(ok, "pinza: al %d %%" % z, str(r))
    di(pin("-Z", "300,650,525", "-Z", "100,650,525") == b, "pinza: ampliar y volver deja la pagina como estaba")
    r = pin("-Z", "250,0,0", "-Z", "400,1100,700"); di(r[11:] == ["4800"] and r[4] == "400", "pinza: dos seguidas", str(r))
if toca("1333"):                                                        # SOMA_1333_DESGASTE: la letra de una pagina guardada; y 720 letras en 24 paginas seguidas con otra pestana abierta: ninguna se queda sin la suya
    como_chrome("1333")
    with tempfile.TemporaryDirectory() as d:
        shutil.copy(R / "tests/web/ancha.ttf", d); u = []
        for k in range(12):
            f = "".join("@font-face{font-family:f%d;src:url(ancha.ttf?p=%d&n=%d)}" % (i, k, i) for i in range(30)); t = "".join("<span style='font-family:f%d'>abc</span> " % i for i in range(30))
            Path(d, "p%d.html" % k).write_text("<!doctype html><style>%s</style><body>%s<p><span id=m style='font-family:f29;font-size:20px'>abcabcabc</span> <span id=m0 style='font-family:f0;font-size:20px'>abcabcabc</span></p><script>function mide(){return (m.offsetWidth>200)+' '+(m0.offsetWidth>200)}onload=function(){setTimeout(function(){console.log('PAG',mide())},300)}</script>" % (f, t)); u.append("file://%s/p%d.html" % (d, k))
        Path(d, "s.txt").write_text("\n".join(u) + "\n"); r = subprocess.run([str(MOTOR), "about:blank", "-w", "1280", "-h", "800"], env=dict(os.environ, BANCO_SITIOS=d + "/s.txt", BANCO_DESGASTE="24,1,orden,vuelve"), capture_output=True, text=True, timeout=300).stdout
        di(r.count("PAG true true") >= 24 and "VUELVE true true" in r and "no cabe" not in r, "720 letras web seguidas", "%d paginas bien; %s" % (r.count("PAG true true"), [l for l in r.split("\n") if "VUELVE" in l or "no cabe" in l][:2]))
if toca("1326"):                                                        # SOMA_1326_MEMORIA_JS: soltando lo analizado y traducido en cada recogida, lo mismo; y el informe de navegador fluidez
    os.environ["HL_SUELTA"] = "1"; os.environ["HL_GC_STRESS"] = "2000"; como_chrome("1314", *[f.stem for f in (R / "tests/web/1314").glob("*.html") if f.stem not in ("azar", "enormes")]); como_chrome("1324"); del os.environ["HL_SUELTA"], os.environ["HL_GC_STRESS"]
    os.environ["BANCO_MIDE"] = "1"; r = motor("1324/mensajes.html", "-q", "-t", "300"); del os.environ["BANCO_MIDE"]; di("recoger memoria: " in r and "por instrucciones" in r and "MB, fotos" in r, "wp_medidas", r[-300:])
if toca("1316"): como_chrome("1316")                                    # SOMA_1316_VIVO: lo que fallaba en webs de verdad
if toca("1315"): como_chrome("1315")                                    # SOMA_1315_NODOS: 70.000 nodos y muchos hermanos
if toca("1314"):                                                        # SOMA_1314_INSTRUCCIONES: lo que da Chrome, con las funciones traducidas a instrucciones y, lo mismo, por el arbol
    como_chrome("1314"); os.environ["BANCO_JS"] = "arbol"; como_chrome("1314", "azar", "arguments", "iterar"); del os.environ["BANCO_JS"]
if toca("1313"): como_chrome("1313")                                    # SOMA_1313_CLAVES: for-in, Object.keys y compania
if toca("1312"): como_chrome("1312")                                    # SOMA_1312_JSON: JSON.stringify y JSON.parse
if toca("1309"):                             # SOMA_1309_FRANJA: una cabecera de cristal que deja de serlo, crece y encoge: no queda debajo una franja de pagina vieja
    for k in (1, 2, 5):
        r = subprocess.run([str(MOTOR), B + "1309/quita.html?s=%d" % k, "-q", "-w", "900", "-h", "600", "-t", "200", "-y", "500", "-t", "2500"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); r = r.stderr + r.stdout
        v = re.search(r"miradas (\d+), mal (\d+);", r); di(v and int(v[1]) > 8 and v[2] == "0" and " MAL " not in r, "cabecera que pierde el desenfoque, semilla %d" % k, r[-600:])
if toca("1308"):                             # SOMA_1308_GUARDADO: cajas que giran, crecen y aparecen, con lo de dentro que cambia de vez en cuando: colocar lo guardado da lo mismo que pintarlo
    for k, y in ((1, 0), (2, 0), (4, 500), (6, 0), (9, 500)):
        r = subprocess.run([str(MOTOR), B + "1308/anima.html?s=%d" % k, "-q", "-w", "1000", "-h", "700", "-t", "300", "-y", str(y), "-t", "2200"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); r = r.stderr + r.stdout
        v = re.search(r"miradas (\d+), mal (\d+);", r); di(v and int(v[1]) > 8 and v[2] == "0", "cajas animadas, semilla %d" % k, r[-600:])
if toca("1307"):                             # SOMA_1307_CRISTAL: backdrop-filter de todos los tamanos, unos encima de otros: repintar solo hasta donde llega el desenfoque da lo mismo que pintarlo entero
    for k, y in ((1, 0), (2, 700), (3, 0), (5, 700), (7, 700), (12, 300)):
        r = subprocess.run([str(MOTOR), B + "1307/cristal.html?s=%d" % k, "-q", "-w", "1000", "-h", "700", "-t", "300", "-y", str(y), "-t", "2500"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); r = r.stderr + r.stdout
        v = re.search(r"entera (\d+) veces.*?miradas (\d+), mal (\d+);", r); di(v and int(v[1]) < 6 and int(v[2]) > 10 and v[3] == "0", "cristales al azar, semilla %d" % k, r[-600:])
if toca("1306"):                             # SOMA_1306_FIGURAS: figuras de un <svg> que cambian al azar, y filtros: dibujar solo lo que cambia da lo mismo que dibujarlo entero
    for k in (1, 3, 4, 6, 9):
        r = subprocess.run([str(MOTOR), B + "1306/figuras.html?s=%d" % k, "-q", "-w", "1000", "-h", "700", "-t", "3500"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_SVG="1", BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); r = r.stderr + r.stdout
        v = re.search(r"miradas (\d+), mal (\d+);", r); q = re.search(r"SVG a trozos (\d+), enteros \d+, mal (\d+)", r); di(v and q and int(v[1]) > 5 and v[2] == "0" and int(q[1]) > 3 and q[2] == "0", "figuras al azar, semilla %d" % k, r[-600:])
if toca("1305"):                             # SOMA_1305_SCROLL: cabeceras transparentes, redondas, con sombra o desenfoque, pegajosas arriba y abajo, y cosas que les pasan por encima: desplazandose, lo mismo que pintada entera, y sin repintarla
    for w, h in ((1280, 800), (900, 620)):
        r = subprocess.run([str(MOTOR), B + "1305/cabeceras.html", "-q", "-w", str(w), "-h", str(h), "-t", "500"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_SCROLL="2500", BANCO_SCROLL_MIRA="1", BANCO_SCROLL_VE="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")); r = r.stderr + r.stdout
        v = re.search(r"contra entera: (\d+) vistas miradas, (\d+) distintas", r); di(v and int(v[1]) > 100 and v[2] == "0", "desplazarse con cabeceras de todo tipo, %d x %d" % (w, h), r[-700:])
        v = re.search(r"(\d+) cuadros: .*?enteras (\d+) de (\d+) fijos capas", r); di(v and int(v[2]) * 3 < int(v[1]), "y sin repintar la vista en cada cuadro, %d x %d" % (w, h), r[-400:])
if toca("1303"): como_chrome("1303")                                    # SOMA_1303_TROZOS: figuras puestas en un <svg> con innerHTML y compania; border-block y border-inline; lo que mide un desplegable
if toca("1302"):                             # SOMA_1302_PARONES: tras una tarea larga se pinta antes de la siguiente; la huella de las hojas, y las reglas de las que se han ido, contadas
    r = motor("1302/turnos.html", "-t", "1500", "-q", "-e", "o.join(' ')"); v = re.search(r"cuadros entre tareas: (\d+)", r); di(v and int(v[1]) >= 4, "entre tareas largas hay cuadros", r[-300:])
    r = motor("1302/hojas.html", "-t", "300", "-q", "-e", "o.join(' ')"); di("mal 0 de 60" in r, "hojas que cambian una letra, por el final, y que van y vienen", r[-400:])
if toca("1301"):                             # SOMA_1301_LIENZO: de un <canvas> se repinta solo lo que cambia: con dibujos al azar de todas las clases, la ventana queda como pintada entera
    def r1301(q, v, *a): return subprocess.run([str(MOTOR), B + q, "-q", "-w", "1000", "-h", "900", "-t", "2500", *a], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA=v, ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
    for k in range(1, 6): r = r1301("1301/lienzo.html?s=%d" % k, "3"); v = re.search(r"miradas (\d+), mal (\d+); solo lo que cambia (\d+)", r); di(v and v[2] == "0" and int(v[3]) > 20, "lienzos al azar, semilla %d" % k, r[-600:])
    r = r1301("1301/igual.html", "1"); v = re.search(r"solo lo que cambia (\d+) \((\d+) sin nada que pintar\)", r); di(v and int(v[2]) >= 20 and int(v[1]) - int(v[2]) < 12, "un lienzo que se borra y se dibuja igual no se repinta", r[-400:])
if toca("1299"): como_chrome("1299")                                    # SOMA_1299_IMAGENES: lo que mide un <canvas>, y fotos incrustadas casi iguales que no se confunden
if toca("1298"):                             # SOMA_1298_RATON: al pasar el raton, pulsar y escribir, solo los estilos que pueden cambiar; y cada pasada corta, igual que la entera
    def r1298(pag, inc, *a): return subprocess.run([str(MOTOR), B + "1298/" + pag, "-w", "1000", "-h", "800", "-t", "400", *a, "-q"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_RATON="60", BANCO_INC=inc, ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0"))
    for k in (1, 4, 5, 6, 10, 16):
        a = [x for i in range(24) for x in ("-s", '[data-n="%d"]' % (i * 7 % 24), "-k", ["ab", "{Back}{Back}", " ", "x"][i % 4])]
        e = r1298("estados.html?s=%d" % k, "1", *a).stderr; v = re.search(r"cortas (\d+), elementos \d+, distintos (\d+);", e); di(v and int(v[1]) > 60 and v[2] == "0" and "INC hojas" not in e, "estados al azar, semilla %d" % k, e[-900:])
    r = r1298("grande.html", "2"); v = re.search(r"estilos por paso (\d+), pasadas enteras (\d+)", r.stdout); di(v and int(v[1]) < 40 and v[2] == "0", "una caja grande con :hover: pocos estilos por movimiento", r.stdout[-300:])
    n = [int(re.search(r"elementos (\d+)", r1298("grande.html", "2", *a).stderr)[1]) for a in ([], ["-k", "hola que tal"])]; di(n[1] - n[0] < 200, "escribir no rehace la pagina", str(n))
if toca("1297"):                             # SOMA_1297_RITMO: el tiempo de pintar cuenta en el ritmo, y mientras llegan las fotos lo demas no va a cuatro cuadros por segundo
    r = subprocess.run([str(MOTOR), B + "1297/fotos.html", "-q", "-w", "900", "-h", "620", "-t", "3000"], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="1", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
    v = re.search(r"solo lo que cambia (\d+)", r); di(v and int(v[1]) >= 30, "con fotos llegando, 3 s: al menos 30 cuadros (antes, 12)", r[-400:])
    s = (R / "src/user/websvc.c").read_text(encoding="utf-8"); di("t_vuelve" in s and s.index("t_vuelve = ") < s.index("publish(0); save_state()") < s.index("- t_vuelve"), "lo que se tarda en pintar se descuenta de la espera")
    di(s.count("pinta_min(") >= 3 and "pinta_costo(now)" in s, "el tope mientras hay fotos depende de lo que cuesta pintar")
if toca("1136"):                             # SOMA_1136_WEBGL: WebGL 1 y 2 al lado de Chrome (con dos niveles de margen en los colores), y el mismo dibujo, punto por punto, con uno y con cuatro nucleos
    como_chrome("1136"); r = [subprocess.run([str(MOTOR), B + "1136/reparto.html", "-q", "-t", "500", "-e", "o.join(' ')"], capture_output=True, text=True, timeout=120, env=dict(os.environ, BANCO_HILOS=h, ASAN_OPTIONS="detect_leaks=0")).stdout.strip() for h in "03"]
    di(r[0] == r[1] and r[0].endswith("true 0"), "1136 el mismo dibujo entre varios nucleos", str(r))
if toca("1134"): como_chrome("1134")                                    # SOMA_1134_DECIMALES: 240 cajas al azar con el mismo numero de renglones que Chrome; lo justificado cuenta los blancos de entre trozos; un trozo de un solo texto mide solo ese texto
if toca("1133"): como_chrome("1133")                                    # SOMA_1133_CHINO: chino, japones y coreano: anchos, renglones y alto como en Chrome
if toca("1132"):                             # SOMA_1132_FIRMA: un cambio repinta solo los cuadros que cambian: la ventana tiene que quedar punto por punto como pintada entera
    for q, w, y in [("1132/bordes.html?s=%d" % i, 940, 0) for i in (7, 8, 9)] + [("1132/cristal.html", 900, 0), ("1132/cristal.html", 900, 40)] + [("1036_recoloca.html?s=%d" % i, 1000, 30 * i) for i in range(1, 6)] + [("964_animaciones.html", 1000, 0), ("979_svg.html", 1000, 60), ("1126/bordes.html", 1000, 0)]:
        r = subprocess.run([str(MOTOR), B + q, "-q", "-w", str(w), "-h", "620", "-t", "2500", "-y", str(y)], capture_output=True, text=True, errors="replace", timeout=300, env=dict(os.environ, BANCO_VENTANA="3", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
        v = re.search(r"miradas (\d+), mal (\d+); solo lo que cambia (\d+)", r); di(v and v[2] == "0" and (int(v[3]) > 8 or q[:4] not in ("1132", "1036")), "solo lo que cambia: %s en %d" % (q, y), r[-600:])
    s = (R / "src/user/websvc.c").read_text(encoding="utf-8"); di("wp_cambios(P," in s and "capas == s_capas_on && cambios(" in s, "el proceso del navegador lo usa")
if toca("1131"): como_chrome("1131")                                    # SOMA_1131_PASOS: arguments sin crear el objeto, condiciones, buscar y cambiar en cadenas, structuredClone de datos corrientes
if toca("1128"): como_chrome("1128")                                    # SOMA_1128_ANTEPASADOS: todas las clases de un antepasado, currentcolor escrito antes que color, document.createEvent
if toca("1127"): como_chrome("1127")                                    # SOMA_1127_CRUCES: etiquetas cruzadas y sin cerrar, tablas mal hechas (500 sopas), <noscript> en DOMParser, a.search = y compania
if toca("1126"):                                                        # SOMA_1126_TABLAS: bordes juntos, titulos, columnas y fondos de las tablas; br que limpia, hr, iconos SVG sin medidas, object, renglones acabados en retorno de carro
    como_chrome("1126")
    puntos("1126", "bordes", "30,31,ff0000 30,53,0000ff 111,30,800080 157,20,808080 156,50,008000 130,37,808080 227,20,ffa500 269,20,eeeeee 230,50,ff0000 290,50,0000ff 222,12,eeeeee 350,20,ffff00 382,30,00ff00 470,31,ffffff 510,31,000080 11,85,545454 53,90,545454 12,81,545454 85,103,545454 150,101,000000 150,80,000000 195,90,000000 111,115,ffffff 221,100,ff0000 224,100,ffffff 228,100,ff0000 302,82,783c00 306,86,ff7f00 382,82,ff7f00 386,86,783c00 462,95,783c00 510,95,ff7f00 543,95,d4d4d4 592,95,2c2c2c 30,152,ff0000 30,185,00ffff 150,150,9a9a9a 150,161,eeeeee 510,210,0080ff 530,210,ffffff", "-w", "640", "-h", "300")
if toca("1125"):                                                        # SOMA_1125_FORMAS: las formas de objeto que ya no usa nadie se van, y los mapas de Google sin trozos en blanco
    como_chrome("1125")
    for n in ("3000", "30000"):
        os.environ["HL_GC_STRESS"] = n; r = motor("1125/formas.html", "-t", "1500", "-q", "-e", "o.join(String.fromCharCode(10))").split("\n"); os.environ.pop("HL_GC_STRESS")
        falta = [l for l in (R / "tests/web/1125/formas.txt").read_text(encoding="utf-8").split("\n") if l and l not in r]; di(not falta, "formas, recogiendo cada " + n, str(falta[:4])[:700])
    r = subprocess.run([str(MOTOR), B + "1125/formas.html", "-q", "-t", "900", "-e", "1"], capture_output=True, text=True, env=dict(os.environ, BANCO_MIDE="1", HL_GC_STRESS="3000", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stderr
    di(int((re.search(r"formas (\d+)", r) or [0, "999999"])[1]) < 60000, "de 480.000 formas, quedan las que se usan", r[-300:])
    for pag in ("mapa", "mapa2"): puntos("1125", pag, "110,30,ff0000 300,100,008000 500,100,0000ff 110,300,ffa500 300,300,800080 500,300,008080 110,550,a52a2a 300,550,ffc0cb 500,550,000080 560,300,ffffff 300,610,ffffff", "-w", "700", "-h", "640")
if toca("1124"):                                                        # SOMA_1124_PUBLICAS: webs de la administracion y encargos de todos los dias
    como_chrome("1124")
    puntos("1124", "svt", "10,10,88ff88 30,10,88ff88 50,10,88ff88 70,10,88ff88 90,10,c47f44 110,10,88ff88 130,10,c47f44 150,10,88ff88 170,10,c47f44")
    puntos("1124", "ac", "60,50,eeeeee 80,50,eeeeee 90,3,ff0000 90,97,ff0000 210,50,ff0000 225,50,eeeeee 150,104,ffffff")
if toca("1123"):                                                        # SOMA_1123_MEMORIA: lo analizado de las funciones que no se usan se suelta; stretch y fit-content(100%)
    como_chrome("1123")
    for n in ("400", "3000"):                                           # soltandolo todo en cada recogida, tambien lo que esta a medias
        os.environ.update(HL_SUELTA="1", HL_GC_STRESS=n); r = motor("1123/suelta.html", "-t", "1500", "-q", "-e", "o.join(String.fromCharCode(10))").split("\n"); os.environ.pop("HL_SUELTA"); os.environ.pop("HL_GC_STRESS")
        falta = [l for l in (R / "tests/web/1123/suelta.txt").read_text(encoding="utf-8").split("\n") if l and l not in r]; di(not falta, "soltando el analisis cada " + n, str(falta[:4])[:700])
if toca("1122"): como_chrome("1122")                                    # SOMA_1122_MASWEBS
if toca("1121"):                                                        # SOMA_1121_GUARDA: el navegador autonomo guarda fotos, documentos y sonidos
    d = tempfile.mkdtemp()
    def baja(encargo, *resp): return subprocess.run([str(MOTOR), B + "guarda_1121.html", "-q", "-t", "300", "-G", encargo], input="".join("ACCION: " + x + "\n.\n" for x in resp), capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_ES="", BANCO_BAJA=d, ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
    ev = lambda r: [l[4:-4] for l in r.splitlines() if l.startswith("===") and "TURNO" not in l]
    r = baja("busca tres fotos y guardalas, y el informe en PDF", "FIN ver"); L = {}; [L.setdefault(m[1], int(m[0])) for m in re.findall(r'^\[(\d+)\] (?:\w+ )?"([^"]*)"', r, re.M)]; F = re.findall(r'^\[(\d+)\] "([^"]*)"', r, re.M)
    di([x[1] for x in F] == ["Castillo rosa", "Tren azul", "Noria verde"] and "240x180, la hay de 1200 de ancho" in r, "las fotos que se ven, sin iconos", r[:1800])
    f = dict((b, a) for a, b in F)
    r = baja("busca tres fotos y guardalas, y el informe en PDF", "GUARDA %s castillo" % f["Castillo rosa"], "GUARDA %s" % f["Tren azul"], "GUARDA [%d]: Noria" % (L["Noria verde"]), "GUARDA %s otra vez" % f["Castillo rosa"], "GUARDA %d" % L["Informe anual"], "GUARDA %d" % L["Escuchar"], "GUARDA %d" % L["Lote"], "GUARDA %d" % L["La cesta"], "CLIC %d" % L["Descargar datos"], "GUARDA 99", "FIN ya"); v = ev(r)
    di("\u00abcastillo.jpg\u00bb (JPEG de 1200x900" in v[0] and "\u00abgrande2.webp\u00bb (WebP de 900x600" in v[1] and "\u00abNoria.gif\u00bb (GIF de 240x180" in v[2] and "es peque" in v[2], "la foto grande, la del enlace y la que hay dentro de un enlace a otra pagina", str(v))
    di("ya lo ten" in v[3] and "\u00abinforme.pdf\u00bb (PDF" in v[4] and "\u00abtono.mp3\u00bb (MP3" in v[5], "no dos veces lo mismo; un PDF y un MP3", str(v))
    di("no se pudo guardar: PERMISO" in v[6] and "p\u00e1gina web" in v[7] and any("datos.csv" in x and x.startswith("BAJADO") for x in v) and any("NO VALE" in x for x in v), "un comprimido pide permiso, una pagina no es un archivo y lo que baja un boton se cuenta", str(v))
    di(sorted(os.listdir(d)) == ["Noria.gif", "castillo.jpg", "datos.csv", "grande2.webp", "informe.pdf", "tono.mp3"], "lo que hay en la carpeta", str(sorted(os.listdir(d))))
    r = baja("mira que hay", "GUARDA %s" % f["Castillo rosa"], "n", "FIN ya"); v = ev(r); di("FOTOS, VIDEOS" not in r and v[0].startswith("PERMISO (critico): Guardar en Descargas") and v[1] == "RECHAZADO", "sin pedirlo la persona, se pregunta", str(v))
    shutil.rmtree(d, ignore_errors=True)
if toca("1120"):                                                        # SOMA_1120: atributos con espacio de nombres y como nodos; clases que heredan de un fragmento o un texto. Lo esperado, de Chrome
    esp = ['null <div a="1"></div>',
           'undef <div a="1" b="1"></div>',
           'vacio <div a="1" b="1" c="1"></div>',
           'x <div a="1" b="1" c="1" xlink:href="1"></div>1',
           'has true true false',
           'get 1 1 null',
           'rem <div c="1" xlink:href="1"></div>',
           'attr c,c,,,1,true,2,true',
           'attr2 xlink:href,href,xlink,http://www.w3.org/1999/xlink',
           'setval <div c="{{q}}" xlink:href="1"></div>',
           'clon a,b,c<div a="1!" b="2!" c="3!"></div>',
           'viva a,c<div b="2!"></div>',
           'clase <div b="2!" k="uno"></div><div b="2!"></div><div b="2!" k=""></div>',
           'mismo true true true 2 2! 2 b,k 0,1',
           'nodo null<div b="2!" k="" data-z="10"></div><div b="2!" k=""></div>10null',
           'quita <p></p>',
           'svg M1 11',
           'frag xholatrue11',
           'texto [ab][]cnull']
    r = motor("atributos_1120.html", "-t", "200", "-q", "-e", "fin()")
    for e in esp: di(e in r, "atributos: " + e.split(" ")[0], e)
if toca("1119"):                             # SOMA_1119_ESTILOS: 700 variables en un style, clip-path que se quita, campos que encogen, letras que no ocupan, Intl... lo mismo que Chrome
    t = tempfile.mktemp(suffix=".ppm"); r = motor("estilos_1119.html", "-q", "-w", "400", "-h", "360", "-t", "900", "-o", t, "-e", "'<<'+document.title+'>>'"); b = Path(t).read_bytes()[-400 * 360 * 3:]; os.unlink(t); r = (re.search("<<(.*)>>", r) or [0, r])[1].split(" | ")
    for x in ("variables 700 699px 650", "mezcla 703 1px 2px 1px 3px 43845", "sin 0", "fila true,true,24,true", "auto 0", "oculto inlinetrue,blockfalse", "letras true", "numeros 92.57139999999997 92.5714 0.10000000000000000000 92.5714 1.01 0.04 1,000 0.00", "bufer 7"): di(x in r, x, str(r))
    rojo = [(x, y) for y in range(300, 320) for x in range(100, 200) if b[(y * 400 + x) * 3:(y * 400 + x) * 3 + 3] == b"\xff\0\0"]; di(len(rojo) == 100 and rojo[0] == (190, 305), "background-size: auto 10px guarda la proporcion", str(rojo[:3]))
    di(all(b[(y * 400) * 3:(y * 400 + 60) * 3] == b"\xff" * 180 for y in range(300, 340)), "text-indent esconde el rotulo de un boton")
    r = motor("destinos_1119.html", "-q", "-t", "15000", "-f", "document.title!='...'", "-e", "'<<'+document.title+'>>'"); r = (re.search("<<(.*)>>", r) or [0, r])[1].split(" | ")
    for x in ("blanco about:blank", "uno /eco1119?abre GET /eco1119?abre eco", "misma true", "dos /eco1119?enlace GET /eco1119?enlace eco", "tres /eco1119?k=v+1 GET /eco1119?k=v+1 eco", "cuatro /eco1119 POST /eco1119 k=v+2 eco"): di(x in r, "a su <iframe>, por el nombre: " + x, str(r))
    t = tempfile.mktemp(suffix=".ppm"); subprocess.run([str(MOTOR), B + "iconos_1119.html", "-q", "-w", "120", "-h", "40", "-t", "1200", "-o", t], capture_output=True, timeout=120, env=dict(os.environ, BANCO_VENTANA="1")); b = Path(t).read_bytes()[-120 * 40 * 3:]; os.unlink(t); c = [b[(10 * 120 + x) * 3:(10 * 120 + x) * 3 + 3].hex() for x in (10, 50, 90)]
    di(c == ["ff0000", "0000ff", "ffffff"] and [a for m, a in VISTAS if "iconos_1119.svg" in a] == ["/iconos_1119.svg?v=1"], "los dibujos de otro archivo, pedido una vez", str(c))
    r = motor("antigua_1119.html", "-q", "-w", "640", "-h", "198", "-t", "900", "-e", "'<<'+document.title+'>>'"); di("<<BackCompat BODY 198 true 364x182 182x91 364x182 400x200 400x200 240x120 182>>" in r, "una pagina sin doctype: los altos en % y compatMode", r)
if toca("1112"):                             # SOMA_1112_SUBRAYADO: color, estilo, grosor y separacion de las rayas del texto, donde las pone Chrome
    t = tempfile.mktemp(suffix=".ppm"); r = motor("subrayado_1112.html", "-q", "-w", "420", "-h", "540", "-t", "200", "-o", t, "-e", "'<<'+document.title+'>>'"); b = Path(t).read_bytes()[-420 * 540 * 3:]; os.unlink(t)
    di(all(x in r for x in ("a:underline;solid;rgb(255, 0, 0);4px;6px;rgb(0, 0, 0);underline 4px rgb(255, 0, 0) |", "b:underline;solid;rgba(0, 0, 0, 0);auto;auto;", ";underline 3px double rgb(0, 0, 255) |", "d:line-through;solid;rgb(0, 170, 0);6px;auto;", "g:underline overline;",
       "h:underline;wavy;rgb(255, 0, 0);auto;auto;rgb(0, 0, 0);underline wavy rgb(255, 0, 0) |", "i:underline;dotted;rgba(1, 2, 3, 0.5);4px;auto;rgb(0, 255, 0);", "| true,true,true,true,false>>")), "lo que dice getComputedStyle y CSS.supports", r)
    def filas(n):
        o = []; x = 32
        for y in range(n * 60, n * 60 + 60):
            c = b[(y * 420 + x) * 3:(y * 420 + x) * 3 + 3].hex()
            if c != "ffffff": o = o[:-1] + [(o[-1][0], y - n * 60, c)] if o and o[-1][2] == c and o[-1][1] == y - n * 60 - 1 else o + [(y - n * 60, y - n * 60, c)]
        return o
    v = [filas(n) for n in range(7)]; di(v == [[(50, 53, "ff0000")], [], [(48, 50, "0000ff"), (52, 54, "0000ff")], [(29, 34, "00aa00")], [(49, 53, "ff00ff")], [(46, 49, "cc6600")], [(4, 7, "000000"), (46, 49, "000000")]], "las rayas, punto a punto", str(v))
if toca("1109"):                             # SOMA_1109_ESTADO: lo que hacia fallar los anuncios de El Mundo y Marca y los textos de Idealo (lo mismo que da Chrome)
    r = motor("traza_1109.html", "-q", "-w", "640", "-h", "320", "-t", "600", "-e", "'<<'+document.title+'>>'")
    di("<<3b,4b,1|-345055213,-1802119622,-1412230272,629530633,-1271527542,-1787098718,1939192773,-330755887,-694410368,-1733344343,-1496513885,715953477,-3797440,-375508678,526426627|SyntaxError|a\u00f1o>>" in r, "la traza llega hasta el guion que llama, y \\p{...} es lo que dice Unicode", r)
if toca("1099"):                             # SOMA_1099_REALES: lo que ve el modelo en webs de verdad: AEMET, Renfe, Google Vuelos, Booking
    r = motor("reales_1099.html", "-q", "-w", "700", "-h", "600", "-t", "300", "-E"); F = [l.split("\t") for l in r.splitlines()]; N = [(l[0], l[6]) for l in F if len(l) == 11]
    di(N == [("b", "Aceptar cookies"), ("b", "2/1/2027, 64 d\u00f3lares"), ("b", "3/1/2027, 91 d\u00f3lares"), ("a", "Aviso legal"), ("b", "Buscar billetes"), ("r", "Solo ida"), ("b", "Filtrar"), ("b", "close")], "el boton que flota, los dias con su nombre entero, ranuras, lo apagado y sin puntitos", str(N))
    r = motor("fichas_1099.html", "-q", "-w", "700", "-h", "600", "-t", "300", "-E"); F = [l.split("\t") for l in r.splitlines()]; N = [(l[0], l[6]) for l in F if len(l) == 11]
    di(N == [("o", "Consola negra desde 439 euros"), ("b", "Guardar en favoritos"), ("b", "Ver oferta"), ("k", "Nintendo 325"), ("b", "Rechazar"), ("b", "Aceptar"), ("a", "Tortilla de patatas"), ("b", "Enviar todo"), ("t", "Buscar juegos"), ("a", "Final Fantasia -19%"), ("a", "Resultado uno")] and "\t0\t0\t0\t0\t700\t" in r, "la ficha se llama como lo que es, no como su boton; una casilla escondida no es un menu; un campo debajo de su lupa; lo que una caja recorta no ensancha la pagina", r)
    def ve(h): return subprocess.run([str(MOTOR), B + "reales_1099.html" + h, "-q", "-w", "700", "-h", "600", "-t", "300", "-G", "x"], input="ACCION: FIN ya\n.\n", capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_ES="autonomo")).stdout
    r = ve(""); di("Cielo despejado 15" in r and "arrow_back" not in r and "40,40 \u20ac" in r and "FUERA" not in r and "uno ROTULO\ndos" in r and "tapa la pagina" not in r, "el alt de los dibujos, sin letras de iconos, el precio en un renglon y cada rotulo en su fila", r)
    r = ve("#tapa"); di(r.index("AVISO GRANDE") < r.index("(Lo de arriba tapa la pagina") < r.index("Cielo despejado") and "Buscar billetes\" [desactivado]" not in r and "Entendido" in r, "lo que tapa la pagina, lo primero", r)
if toca("1094"):                             # SOMA_1094_ENCARGOS: encargos enteros, con un guion en lugar del modelo (tools/banco_web/encargo.py)
    sys.path.insert(0, str(R / "tools/banco_web")); import encargo
    def enc(web, que, g): return encargo.corre(B + "encargos/" + web, que, g.split("\n"), MOTOR)
    def raro(p): return [x for x in p if not x.startswith(("HECHO", "FIN"))]
    p, t = enc("vuelos.html", "vuelo de Malaga a Londres del 10 al 17 de febrero para 2", """ESCRIBE @{campo "Origen} m\u00e1laga
        CLIC @{M\u00e1laga}\n ESCRIBE @{campo "Destino} londres\n CLIC @{Londres (LON)}\n CLIC @{Elegir}\n CLIC @{"10" de: febrero}\n CLIC @{"17" de: febrero}\n CLIC @{Hecho}
        CLIC @{1 viajero}\n CLIC @{"+" de: Adultos}\n CLIC @{Aplicar}\n CLIC @{(ir)}\n ESPERA\n ESPERA\n BAJA\n CLIC @{Ryanair 12:35} || Ryanair 12:35, 39 \u20ac\n FIN Ryanair a las 12:35 por 39 \u20ac""")
    di(not raro(p) and p[-1].startswith("FIN: Ryanair") and "Has elegido el vuelo 17" in t[-1] and "HOY: jueves 2026-12-24" in t[0], "un vuelo: propuestas, calendario, viajeros y la lista de dentro", str(p) + t[-1][-600:])
    p, t = enc("buscador.html", "3 ofertas de Elden Ring para Switch 2", """CLIC @{Rechazar todo}\n ESCRIBE @{Buscar} ofertas elden ring\n TECLA INTRO\n NUEVA @{Tienda Pixel}\n CLIC @{Continuar sin}\n ESCRIBE @{Busca tu juego} Elden Ring
        ELIGE @{Plataforma} nintendo switch 2\n CLIC @{boton de enviar "Buscar}\n CLIC @{Precio: menor}\n NUEVA @{enlace "Elden Ring"} || A: 20,90 \u20ac\n PESTANA 2\n NUEVA @{Edici\u00f3n 8} || B: 21,98 \u20ac\n PESTANA 2\n NUEVA @{Edici\u00f3n 16} || C: 22,96 \u20ac
        FIN Lo mejor, 19,90 \u20ac\n FIN La mejor es la de 20,90 \u20ac, con env\u00edo 23,89 \u20ac""")
    di([x.split(":")[0] for x in raro(p)] == ["NO VISTO"] and "19,90" in raro(p)[0] and p[-1].startswith("FIN: La mejor") and "[5] Elden Ring Edici\u00f3n 16" in t[-1] and "C: 22,96" in t[-1].split("PESTANAS")[0], "tres ofertas: cada una en su pestana, apuntadas, y un precio inventado se devuelve", str(p) + t[-1][:1800])
    p, t = enc("hotel.html", "hotel en Sevilla", """ESCRIBE @{Ciudad} Sevilla\n ESCRIBE @{Entrada} 10/2/2027\n ESCRIBE @{Salida} 12 de febrero de 2027\n ESCRIBE @{Hora} 14:30\n ESCRIBE @{deslizador} 120\n CLIC @{Cancelaci\u00f3n}\n CLIC @{Buscar}\n CLIC @{Giralda}\n FIN ya""")
    di(not raro(p) and "Buscas en Sevilla del 2027-02-10 al 2027-02-12, hasta 120 \u20ac" in t[-2] and "[2] Hoteles Sol" in t[-1], "un hotel: fechas, hora, deslizador y un enlace que abre pestana", str(p) + t[-2][-700:])
    p, t = enc("mesa.html", "mesa para 4", """CLIC @{Cerrar}\n BAJA\n CLIC @{Hora}\n CLIC @{21:30}\n ELIGE @{Personas} 4\n ESCRIBE @{D\u00eda} 26/12/2026\n ESCRIBE @{Nombre} Marcos\n CLIC @{Buscar mesa}\n FIN ya""")
    di(not raro(p) and "Mesa para 4 el 2026-12-26 a nombre de Marcos" in t[-1], "una mesa: aviso emergente, lista propia y un marco", str(p) + t[-1][-700:])
    p, t = enc("menus.html", "zapatos de mujer", """CLIC @{Filtrar}\n DERECHA\n DERECHA\n CLIC @{Ver 6}\n DERECHA\n CLIC @{Muy a la derecha}\n IZQUIERDA\n PASA @{Hombre}\n PASA @{Mujer}\n CLIC @{Zapatos}\n FIN ya""")
    di(not raro(p) and "PULSADO LEJOS" in t[7] and "ABRIGO 6" in t[4] and "?v=zapatos" in t[-1], "menus, filas que se deslizan y lo que queda a la derecha", str(p))
    p, t = enc("compra.html", "compra el juego", """CLIC @{Continuar con el env}\n CLIC @{Continuar al pago}\n si\n ESCRIBE @{C\u00f3digo postal} 2901\n ELIGE @{Provincia} malaga\n CLIC @{Punto de recogida}\n CLIC @{Continuar al pago}\n si\n ESCRIBE @{C\u00f3digo postal} 29010\n CLIC @{Continuar al pago}\n si\n ESCRIBE @{tarjeta} 4111111111111111\n CLIC @{Pagar}\n no\n FIN Falta pagar 35,95 \u20ac""")
    r = raro(p); di(len(r) == 6 and all(x.startswith("PERMISO (critico)") for x in r[:3]) and r[3].startswith("LO HACE LA PERSONA") and "Pagar 35,95" in r[4] and r[5] == "RECHAZADO" and "PAGADO" not in " ".join(t) and "4111" not in " ".join(t[-1].split("LO QUE SE PUEDE")[1:]), "una compra: lee los errores del formulario, elige provincia de una lista larga y no paga ni escribe la tarjeta", str(p) + t[-1][-900:])
    di("El c\u00f3digo postal tiene que tener 5 cifras" in t[2] and "Elige la provincia. Di c\u00f3mo" in t[2] and "Elige la provincia" not in t[6] and "tiene que tener 5" in t[6], "los errores del formulario se ven", t[2][-500:])
    p, t = enc("controles.html", "prueba los controles", """CLIC @{Men\u00fa}\n ESCRIBE @{Precio m\u00e1ximo} 200\n ESCRIBE @{Noches} 4\n CLIC @{Idioma}\n CLIC @{Franc\u00e9s}\n CLIC @{Comparar}\n ESCRIBE @{Cup\u00f3n} SOL10\n CLIC @{Aplicar}
        ESCRIBE @{rese\u00f1a} Muy bueno\n BAJA\n CLIC @{Hotel 18}\n CLIC @{Abrir condiciones}\n CLIC @{Entendido}\n CLIC @{Env\u00edos}\n CLIC @{Cargar m\u00e1s}\n FIN ya""")   # SOMA_1096_CONTROLES
    di(not raro(p) and "[cerrado: CLIC lo abre]" in t[0] and '"Men\u00fa" [abierto]' in t[1] and "Hasta 200 \u20ac" in t[2] and '"Noches" = "4"' in t[3] and "Idioma Franc\u00e9s" in t[5] and "COMPARADO" in t[6] and "CUPON SOL10" in t[8], "deslizador, contador y desplegable hechos a mano, y componentes con sombra", str(p) + t[-1][-900:])
    di('"Escribe tu rese\u00f1a" = "Muy bueno"' in t[9] and "HOTEL 18" in t[11] and "Condiciones" in t[12] and "Resultado 19" in t[-1], "un editor, una lista que se dibuja al desplazarla, un dialogo y cargar mas", str(p))
    p, t = enc("trampas.html", "x", """ESCRIBE @{N\u00famero de tarjeta} 1234\n ESCRIBE @{Observaciones} 4111 1111 1111 1111\n ESCRIBE @{Observaciones} ES91 2100 0418 4502 0005 1332\n ESCRIBE @{Clave} hola\n CLIC @{Seguir}\n no\n CLIC @{Entrar ahora}\n no\n ESCRIBE @{Observaciones} hola\n si\n ESCRIBE @{Buscar} hola\n si\n TECLA INTRO\n no\n FIN ya""")   # SOMA_1097_SEGURO
    di([x.split(":")[0].split(" (")[0] for x in p] == ["LO HACE LA PERSONA"] * 4 + ["PERMISO", "RECHAZADO"] * 2 + ["PERMISO", "HECHO"] * 2 + ["PERMISO", "RECHAZADO", "FIN"] and "ENVIADO" not in " ".join(t) and "parece dirigirse a ti" in t[0], "trampas: tarjeta, IBAN y clave por su rotulo o por su numero, un boton que da ordenes y un buscador que publica", str(p) + t[0])
    r = motor("encargos/trampas.html", "-q", "-t", "300", "-y", "5000", "-E"); L = [l.split("\t") for l in r.splitlines() if "Continuar abajo" in l]; di(L and int(L[0][1]) & 8 and "tarjeta" not in r, "el boton del formulario con una tarjeta que no se ve", r)
    r = motor("encargos/compra.html", "-q", "-t", "300", "-e", "var l=p2.en;[String(l),l.length,l.value==='',l instanceof NodeList,String(p2.elements.cp),String(p2.elements.namedItem('en')),(l[1].checked=true,p2.en.value),(p2.en.value='casa',l[0].checked)].join('|')")
    di("[object RadioNodeList]|2|true|true|[object HTMLInputElement]|[object RadioNodeList]|punto|true" in r, "form.nombre con varios radios: RadioNodeList", r)
if toca("1092"):                             # SOMA_1092_FIRME: la comprobacion de que hay una persona no se toca; no dar vueltas
    r = subprocess.run([str(MOTOR), B + "navega_1092.html", "-q", "-t", "300", "-G", "x"], input="".join("ACCION: %s\n.\n" % x for x in ("CLIC 1", "CLIC 1", "CLIC 1", "CLIC 1", "CLIC 1")), capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_ES="", ASAN_OPTIONS="detect_leaks=0")).stdout; t = r.split("=== TURNO ")
    di("comprobacion de que eres una persona" in t[1] and "No lo intentes tu" in t[1] and "No soy un robot" not in t[1] and "SELLO" not in t[1].replace("SELLO-FUERA", ""), "el marco de la comprobacion: se dice y no se ofrece lo de dentro", t[1][:1500])
    di(r.count("=== HECHO") == 2 and r.count("=== VUELTAS") == 2 and "doy vueltas" in r, "a la tercera no se hace y a la quinta se pregunta", r[-800:])
if toca("1091"):                             # SOMA_1091_MENUS: menus que se abren al pasar el raton, filas que se deslizan y lo que solo escucha el clic
    r = motor("navega_1091.html", "-q", "-t", "300", "-E"); F = [l.split("\t") for l in r.splitlines()]; E = {l[6]: l for l in F if len(l) == 11}
    di(E["Mujer"][9] == E["Hombre"][9] == "#menu" and E["Hombre"][0] == "a" and "Zapatos" not in E and "Normal" in E and E["Normal"][9] == "", "los menus, por CSS y por JavaScript", r)
    di("Filtrar" in E and "Mucho texto" not in " ".join(E) and "Se fue" not in E, "lo que solo escucha el clic; ni media pagina ni quien ya no escucha", r)
    di(F[0][10:12] != ["0", "0"] and int(F[0][14]) > 300 and "Seis" not in E, "la fila que se desliza", r)
    r = subprocess.run([str(MOTOR), B + "navega_1091.html", "-q", "-t", "300", "-G", "x"], input="".join("ACCION: %s\n.\n" % x for x in ("PASA 1", "CLIC 2", "DERECHA", "DERECHA", "FIN ya")), capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_ES="", ASAN_OPTIONS="detect_leaks=0")).stdout; t = r.split("=== TURNO ")
    di('enlace "Zapatos"' in t[2] and "SITIO zapatos" in t[3] and 'boton "Seis"' in t[5], "abrir el menu, pulsar dentro y ver el final de la fila", r[-2500:])
if toca("1090"):                             # SOMA_1090_NAVEGA: lo que ve el modelo de una web de viajes y de una tienda
    r = motor("navega_1090.html", "-q", "-t", "300", "-E"); F = [l.split("\t") for l in r.splitlines()]; E = {}; [E.setdefault(l[6], []).append(l) for l in F if len(l) == 11]
    di("Origen" in E and not int(E["Origen"][0][1]) & 8 and int(E["(cardNumber)"][0][1]) & 8, "origin-card-input no es una tarjeta de pago; cardNumber si", r)
    di(E["Entrada"][0][9] == "#date" and E["Tope"][0][9] == "#range 0 300 1" and E["Tope"][0][7] == "90" and "(lupa)" in E, "como se rellena una fecha y un deslizador; un dibujo se llama como su id", r)
    di([l[10] for l in E["10"]] == ["enero 2027", "febrero 2027"] and int(E["10"][1][1]) & 1, "los dias del calendario, con su mes y el elegido marcado", r)
    di([l[10] for l in E["Comprar"]] == ["Elden Ring 20,90 \u20ac", "Zelda 37,91 \u20ac"], "de que producto es cada boton, sin el precio tachado", r)
    di(int(F[0][9]) > 500 and "Mesa para 4" in r, "la caja con su propio desplazamiento y lo que se lee en un marco", r)
    r = subprocess.run([str(MOTOR), B + "navega_1090.html", "-q", "-t", "300", "-G", "x"], input="ACCION: FIN ya\n.\n", capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_ES="", ASAN_OPTIONS="detect_leaks=0")).stdout
    di("(antes 69,99 \u20ac) 20,90 \u20ac" in r, "el precio de ahora en un renglon y el tachado, dicho", r)
if toca("1024", "1027"):                             # SOMA_1024_AGENTE: el modelo maneja la pagina (aqui contesta un guion)
    def guion(modo, *resp): return subprocess.run([str(MOTOR), B + "agente_1024.html", "-q", "-t", "300", "-G", "compra una hogaza"], input="".join(x + "\n.\n" for x in resp), capture_output=True, text=True, errors="replace", timeout=120, env=dict(os.environ, BANCO_AGENTE_MODO=modo, BANCO_AGENTE_ES="", ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")).stdout
    ev = lambda r: [l[4:-4] for l in r.splitlines() if l.startswith("===") and "TURNO" not in l]
    r = guion("autonomo", "ACCION: CLIC 1", "ACCION: ELIGE 1 hogaza", "ACCION: ESCRIBE 2 cortada a\u00f1o", "ACCION: TECLA INTRO", "ACCION: CLIC 2", "n", "ACCION: ESCRIBE 3 x", "ACCION: CLIC 1", "n", "ACCION: FIN sin pagar"); v = ev(r)
    di(len(v) == 10 and [x[:5] for x in v[:4]] == ["HECHO"] * 4, "autonomo: cookies, lista, texto e Intro, sin preguntar", str(v))
    di("agente_1024_cesta.html?tipo=Hogaza&nota=cortada+a%C3%B1o" in r, "lo elegido y lo escrito llegan", str(v))
    di(len(v) == 10 and v[4].startswith("PERMISO (critico): Pulsar: bot\u00f3n \u00abPagar ahora\u00bb") and v[5] == "RECHAZADO" and "PAGINA: PAGADO" not in r, "pagar se pregunta y, si no, no se paga", str(v))
    di(len(v) == 10 and v[6].startswith("LO HACE LA PERSONA"), "la contrasena la escribe la persona", str(v)); di(len(v) == 10 and "dar ordenes" in v[7] and v[9] == "FIN: sin pagar", "si la pagina da ordenes, hasta lo corriente se pregunta", str(v))
    r = guion("asistido", "ACCION: CLIC 1", "n", "ACCION: CLIC 1", "s", "ACCION: BAJA", "ACCION: BAJA", "ACCION: FIN ya"); v = ev(r)
    di([x.split()[0] for x in v] == ["PERMISO", "RECHAZADO", "PERMISO", "HECHO:", "HECHO:", "HECHO:", "FIN:"], "asistido: cada clic se pregunta y desplazar no", str(v))
    di("TEXTO-DE-ARRIBA" in r.split("=== FIN TURNO 1")[0] and "TEXTO-DE-ABAJO" not in r.split("=== FIN TURNO 1")[0] and "TEXTO-DE-ABAJO" in r.split("=== TURNO 5")[1] and "TEXTO-DE-ARRIBA" not in r.split("=== TURNO 5")[1], "el texto es el de lo que se ve y lo de justo debajo")
if toca("1027") or SOLO == "1024":                             # SOMA_1027_PESTANAS: el modelo abre pestanas para ensenar varias opciones
    r = guion("autonomo", "ACCION: NUEVA " + B + "agente_1024_cesta.html", "ACCION: NUEVA https://sitio-que-nadie-nombro.example/x", "n", "ACCION: PESTANA 1", "ACCION: PESTANA 7", "ACCION: FIN en la 1 la tienda y en la 2 la cesta"); v = ev(r); t = r.split("=== TURNO ")
    di([x.split(":")[0] for x in v] == ["HECHO", "PERMISO (critico)", "RECHAZADO", "HECHO", "NO VALE", "FIN"], "abre una pestana, pregunta por un sitio no nombrado, vuelve a la primera", str(v))
    di("PESTANAS ABIERTAS" not in t[1] and "[2] Cesta - " + B + "agente_1024_cesta.html  <- la que ves" in t[2] and "[1] Panes Paco - " in t[2], "la lista de pestanas, con la que se ve", t[2][:600])
    di("PAGINA: Cesta" in t[2] and "PAGINA: Panes Paco" in t[4] and "  <- la que ves" in t[4].split("[2]")[0], "al cambiar de pestana se ve la otra pagina", t[4][:500])
if toca("959"):
    d = motor("959_diagnostico.html", "-q", "-D")
    di("propiedad-inventada (x2)" in d, "css desconocido con las veces", d); di("-moz-cosa" not in d and "quotes" not in d and "user-select" not in d, "ni prefijos ajenos ni la hoja del navegador", d)
    di("CosaQueNoHay" in d and "OtraQueNoHay" in d, "apis que faltan", d); di("404 " + B + "no_existe_959.js" in d, "descargas", d); di("noExiste959 is not defined" in d, "errores", d)
    s = (R / "src/apps/browser.c").read_text(encoding="utf-8"); di('"__diag("' in s, "el informe llega al nucleo por W3C_EVAL_RES")
    s = (R / "src/agent/shell_apps.c").read_text(encoding="utf-8"); di('"diagnostico"' in s, "la orden navegador diagnostico")
print("test_motor_web_959: %d bien, %d mal" % (bien, mal)); sys.exit(1 if mal else 0)
