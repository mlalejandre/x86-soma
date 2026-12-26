#!/usr/bin/env python3
"""SOMA_1136_WEBGL: las pruebas oficiales de WebGL (Khronos) en el motor de SOMA. No van en el repositorio (son 200 MB): se bajan aparte.

    git clone --depth 1 https://github.com/KhronosGroup/WebGL /tmp/WebGL
    sh tools/banco_web/motor.sh
    python3 tools/banco_web/webgl.py /tmp/WebGL 1 'conformance/(glsl|rendering)'     # WebGL 1, solo esos grupos
    python3 tools/banco_web/webgl.py /tmp/WebGL 2 conformance2                       # WebGL 2
    python3 tools/banco_web/webgl.py /tmp/WebGL 2 -v conformance2/rendering/draw-buffers.html      # los fallos de una

Casi todo lo que queda mal son comprobaciones de que lo incorrecto da error: a una pagina bien hecha no le afecta (docs/PARCHE_1136_WEBGL.md)."""
import functools, http.server, os, re, subprocess, sys, threading
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); M = os.environ.get("SOMA_MOTOR", os.path.join(R, "build/banco/motor"))
JS = r"""(function(){var d=document,f=[].slice.call(d.querySelectorAll('.fail')).map(function(x){return x.parentNode.textContent}),t=d.body?d.body.textContent:'',n=d.querySelectorAll('.pass').length;if(!n){n=(t.match(/PASS/g)||[]).length;f=t.split(/(?=FAIL|PASS)/).filter(function(x){return /^FAIL/.test(x)})}return 'R '+n+' '+f.length+' '+(/TEST COMPLETE/.test(t)||n?1:0)+' '+f.map(function(x){return x.slice(0,200).replace(/\s+/g,' ')}).join('\x01')})()"""


def lista(base, f, mn, mx, o):
    for l in open(os.path.join(base, f), encoding="utf-8"):
        w = l.split("//")[0].split()
        if not w or w[0][0] == "#":
            continue
        a, b = mn, mx
        for i, x in enumerate(w):
            a = w[i + 1] if x == "--min-version" else a; b = w[i + 1] if x == "--max-version" else b
        p = os.path.normpath(os.path.join(os.path.dirname(f), w[-1]))
        if os.path.exists(os.path.join(base, p)):
            lista(base, p, a, b, o) if p.endswith(".txt") else o.append((p, a, b))


class Callado(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass


def main():
    a = [x for x in sys.argv[1:] if x != "-v"]
    if len(a) < 2 or a[1] not in "12":
        sys.exit(__doc__)
    base = os.path.join(a[0], "sdk/tests"); v = a[1]; pat = re.compile(a[2] if len(a) > 2 else "."); T = []; lista(base, "00_test_list.txt", None, None, T)
    T = [p for p, mn, mx in T if pat.search(p) and not (v == "2" and mx and mx[0] == "1") and not (v == "1" and mn and mn[0] == "2")]
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Callado, directory=base)); threading.Thread(target=s.serve_forever, daemon=True).start()

    def corre(p):
        for ms in ("1800", "15000"):                       # casi todas acaban enseguida; las que no, otra vez con tiempo
            try: r = subprocess.run([M, "http://127.0.0.1:%d/%s?webglVersion=%s&quiet=0" % (s.server_port, p, v), "-t", ms, "-q", "-e", JS], capture_output=True, text=True, errors="replace", timeout=60)
            except subprocess.TimeoutExpired: return p, "LENTA", 0, []
            m = re.search(r"^R (\d+) (\d+) (\d) ?(.*)", r.stdout, re.M)
            if not m: return p, "SE CAE", 0, [r.stderr[-300:]]
            if int(m[2]) or (m[3] == "1" and int(m[1])): return p, "MAL" if int(m[2]) else "bien", int(m[1]), m[4].split("\x01") if int(m[2]) else []
        return p, "NO ACABA", int(m[1]), []
    c = {}
    with ThreadPoolExecutor(os.cpu_count() or 1) as ex:
        for p, e, n, f in ex.map(corre, T):
            c[e] = c.get(e, 0) + 1
            if e != "bien": print("%-8s %s (%d bien, %d mal)" % (e, p, n, len(f)) + "".join("\n    " + x for x in (f if "-v" in sys.argv else f[:1])))
    print("%d pruebas: " % len(T) + ", ".join("%d %s" % (n, e) for e, n in sorted(c.items())))


if __name__ == "__main__":
    main()
