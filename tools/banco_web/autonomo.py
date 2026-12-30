#!/usr/bin/env python3
"""SOMA_1330_BANCO_AUTONOMO: encargos para el navegador autonomo, de uno o dos pasos a muchos, en webs de verdad y en paginas de prueba con todo lo que suele fallar. En lugar del modelo contesta un
guion (autonomo.txt): asi se mide el NAVEGADOR (que se ve, que se puede pulsar, cuanto tarda, que imagenes faltan, que errores dan los scripts), no lo listo que sea el modelo.

    sh tools/banco_web/motor.sh && python3 tools/banco_web/autonomo.py [--nivel 1-3] [--solo texto] [--local] [--real] [--hilos 4] [--informe salida.md] [-v]
    python3 tools/banco_web/autonomo.py --ver nombre          lo que ve el modelo en el ultimo turno (para escribir o arreglar un guion)
    python3 tools/banco_web/autonomo.py --sistema             los encargos locales, en SOMA de verdad (QEMU) con el modelo de mentira por la red

Las webs que piden demostrar que hay una persona, o que no dejan pasar, se apuntan y se dejan: no se intenta nada. Las webs de verdad cambian: un guion que ya no encuentra su boton no es un fallo del
navegador hasta que se mira (--ver).

autonomo.txt:   ## nivel nombre | direccion | encargo      (local:... = tests/web/autonomo/ servida por este programa)
                un renglon por accion, como en encargo.py: @{texto} es la primera cosa de la lista cuyo renglon lo contiene, @{texto#3} la tercera; @p{titulo} es el numero de esa pestana; "* " delante: solo si esta; "|| dato" detras: lo que apunta; "si" / "no" contestan a un permiso
                = expresion     tiene que verse en lo que recibe el modelo en el ultimo turno (o en lo que ha pasado); != no tiene que verse"""
import argparse, concurrent.futures, http.server, json, os, re, socketserver, subprocess, sys, threading, time
from pathlib import Path
AQUI = Path(__file__).resolve().parent; R = AQUI.parents[1]; WEB = R / "tests/web/autonomo"


def lee(f=AQUI / "autonomo.txt"):
    r = []
    for l in open(f, encoding="utf-8"):
        l = l.rstrip("\n")
        if l.startswith("## "):
            a, u, e = [x.strip() for x in l[3:].split("|", 2)]; n, nom = a.split(None, 1); r.append(dict(nivel=int(n), nombre=nom, url=u, encargo=e, guion=[], ve=[], no=[]))
        elif not l.strip() or l.startswith("#"): continue
        elif l.startswith("!= "): r[-1]["no"].append(l[3:].strip())
        elif l.startswith("= "): r[-1]["ve"].append(l[2:].strip())
        else: r[-1]["guion"].append(l.strip())
    return r


# ---- las paginas de prueba: tests/web/autonomo, y lo que hace falta de un servidor: tardar, fallar, contestar datos
class Sitio(http.server.SimpleHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def __init__(self, *a, **k): super().__init__(*a, directory=str(WEB), **k)
    def log_message(self, *a): pass
    def _echa(self, cod, tipo, b, *cab):
        b = b if isinstance(b, bytes) else b.encode(); self.send_response(cod); self.send_header("Content-Type", tipo); self.send_header("Content-Length", str(len(b)))
        for c in cab: self.send_header(*c)
        self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        b = self.rfile.read(int(self.headers.get("Content-Length") or 0)); self._echa(200, "text/html; charset=utf-8", "<!doctype html><meta charset=utf-8><title>Recibido</title><h1>Recibido</h1><p id=r>" + re.sub("[<>&]", " ", b.decode("utf-8", "replace")))
    def do_GET(self):
        u, _, q = self.path.partition("?"); p = dict(re.findall(r"([^&=]+)=([^&]*)", q))
        if p.get("tarda"): time.sleep(min(60, float(p["tarda"])))
        if u.startswith("/api/"):
            if u == "/api/productos":
                import urllib.parse
                t = urllib.parse.unquote_plus(p.get("q", "")).lower(); d = int(p.get("desde", 0)); L = [x for x in PROD if t in x["n"].lower()]; return self._echa(200, "application/json", json.dumps(dict(total=len(L), l=L[d:d + 12])))
            if u == "/api/falla": return self._echa(500, "application/json", "{}")
        if u.startswith("/estado/"): return self._echa(int(u[8:11]), "text/html; charset=utf-8", "<!doctype html><title>Error</title><h1>Error %s</h1>" % u[8:11])
        if u.startswith("/va/"): return self._echa(302, "text/plain", "", ("Location", "/" + u[4:] + ("?" + q if q else "")))
        if u.startswith("/corta/"): self.send_response(200); self.send_header("Content-Type", "image/png"); self.send_header("Content-Length", "50000"); self.end_headers(); self.wfile.write(b"\x89PNG\r\n\x1a\n"); self.close_connection = True; return
        if u.startswith("/foto/"):                                      # /foto/123.svg: una foto distinta para cada numero
            n = int(re.sub(r"\D", "", u) or 0); return self._echa(200, "image/svg+xml", '<svg xmlns="http://www.w3.org/2000/svg" width="200" height="140"><rect width="200" height="140" fill="hsl(%d,60%%,60%%)"/><text x="20" y="80" font-size="40">%d</text></svg>' % (n * 47 % 360, n))
        self.path = u; return super().do_GET()


PROD = [dict(id=i, n="%s %s %d" % (("Taza", "Plato", "Jarra", "Cuenco", "Vaso")[i % 5], ("azul", "roja", "verde", "blanca")[i % 4], i), p=round(3 + (i * 37 % 91) / 4, 2)) for i in range(1, 97)]


class Serv(socketserver.ThreadingTCPServer): allow_reuse_address = True; daemon_threads = True


def sirve(puerto=0, h="127.0.0.1"):
    s = Serv((h, puerto), Sitio); threading.Thread(target=s.serve_forever, daemon=True).start(); return s.server_address[1]


def cosa(x, turno):
    """el numero de lo que se nombra en el guion, en la lista que ha recibido el modelo"""
    q, k = x[2], 1
    if x[1]: c = re.findall(r"^\[?(\d+)\]?[.:]? (.*)$", turno.split("PESTANAS ABIERTAS:")[-1].split("\nPAGINA:")[0], re.M); return next((n for n, z in c if q.lower() in z.lower()), None)
    if re.search(r"#\d+$", q): q, k = q.rsplit("#", 1)
    c = [n for n, z in re.findall(r"^\[(\d+)\] (.*)$", turno.split("LO QUE SE PUEDE PULSAR")[-1].split("\nTEXTO DE")[0], re.M) if q.lower() in z.lower()]
    return c[int(k) - 1] if len(c) >= int(k) else None


# ---- un encargo en el banco
def corre(e, base, tope=300):
    url = e["url"].replace("local:", base + "/"); env = dict(os.environ, BANCO_AGENTE_ES="", BANCO_HOY="2026-12-30", BANCO_AG_CONSOLA="1", BANCO_AG_MEDIDA="1", BANCO_RED="1", BANCO_BAJA="/tmp/banco_baja_%d" % os.getpid(), ASAN_OPTIONS="detect_leaks=0")
    m = subprocess.Popen([str(R / ("build/banco_san/motor" if os.environ.get("SAN") else "build/banco/motor")), url, "-q", "-G", e["encargo"].replace("local:", base + "/")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace", env=env)
    err = []; threading.Thread(target=lambda: err.extend(m.stderr), daemon=True).start(); vig = threading.Timer(tope, m.kill); vig.start()
    g = [x for x in e["guion"]]; r = dict(e, pasa=[], turnos=[], quieta=[], ima=[0, 0], problemas=[], muro=0); t = None; t0 = time.time(); acaba = False
    def di(x):
        try: m.stdin.write(x + "\n.\n"); m.stdin.flush()
        except OSError: pass
    for l in m.stdout:
        if re.match(r"=== TURNO \d+ ===", l): t = []
        elif l.startswith("=== FIN TURNO"):
            tx = "".join(t); r["turnos"].append(tx); t = None
            if "quiere comprobar que hay una persona" in tx or "esta web no deja pasar" in tx: r["muro"] = 1
            while g and g[0] in ("si", "no"): g.pop(0)                        # no ha pedido permiso
            if not g: acaba = True; di("ACCION: FIN hecho"); break
            falta = []
            def pon(x): n = cosa(x, tx); falta.append(x[2]) if n is None else None; return n or "999"
            a = re.sub(r"@(p?)\{(.*?)\}", pon, g[0].removeprefix("* ")).replace("local:", base + "/")
            if falta:                                                    # aun no esta: se espera un par de veces, como haria el modelo
                r["espera"] = r.get("espera", 0) + 1
                if r["espera"] <= 2: di("ACCION: ESPERA"); continue
                if g[0].startswith("* "): g.pop(0); r["espera"] = 0; di("ACCION: ESPERA"); continue
                r["problemas"].append("no aparece «%s»" % falta[0]); break
            r["espera"] = 0; g.pop(0); a, _, ap = a.partition("||"); di(("APUNTA: " + ap.strip() + "\n" if ap else "") + "ACCION: " + a.strip())
        elif t is not None: t.append(l)
        elif l.startswith("=== MEDIDA"):
            z = re.search(r"quieta en (\d+) ms; fase (\d+); imagenes (\d+) bien, (\d+) mal", l); r["quieta"].append(int(z[1])); r["ima"] = [max(r["ima"][0], int(z[3])), max(r["ima"][1], int(z[4]))]
            if z[2] != "0" and int(z[1]) > 14000: r["problemas"].append("no acaba de cargar: " + l.split("; ")[-1].strip(" =\n")[:90])
        elif l.startswith("=== "):
            r["pasa"].append(l.strip()[4:].removesuffix(" ===")); u = r["pasa"][-1]
            if u.startswith("PERMISO"): x = g.pop(0) if g and g[0] in ("si", "no") else "no"; di("s" if x == "si" else "n")
            elif u.startswith(("NO VALE", "VUELTAS")): r["problemas"].append(u[:140])
    try: m.stdin.close()
    except OSError: pass
    try: cod = m.wait(8)
    except subprocess.TimeoutExpired: m.kill(); cod = 0
    vig.cancel(); r["seg"] = round(time.time() - t0, 1); r["err"] = err
    if not acaba and cod < 0: r["problemas"].append("tarda más de %d s" % tope if cod == -9 else "SE CAE (señal %d)" % -cod)
    elif not acaba and g and not r["problemas"]: r["problemas"].append("se para antes de acabar: " + (r["pasa"][-1:] or ["sin turnos"])[0][:120])
    for x in r["pasa"]:
        if x.startswith("HECHO") and " -> no se pudo" in x: r["problemas"].append(x[:140])
    todo = "\n".join([x.split("\nMODO:", 1)[-1] for x in r["turnos"][-1:]] + r["pasa"])      # sin el encargo, que ya dice las mismas palabras
    for v in e["ve"]:
        if not re.search(v, todo, re.I | re.S): r["problemas"].append("no se ve /%s/" % v)
    for v in e["no"]:
        if re.search(v, todo, re.I | re.S): r["problemas"].append("se ve /%s/" % v)
    r["js"] = sorted({re.sub(r"\s+", " ", x[6:])[:190] for x in err if re.match(r"CON [2]\t", x) and "img KO" not in x})
    r["red"] = [z.groups() for z in (re.match(r"RED +\d+ \+ *(\d+) ms +(-?\d+) +(\d+) (\S+) (\S+) ?(.*)", x) for x in err) if z]; r["red_mal"] = sorted({("%s %s %s" % (z[1], z[4][:110], z[5]))[:170] for z in r["red"] if not re.match(r"[23]\d\d$", z[1])})
    r["ima_mal"] = sorted({x.split("img KO:")[1].strip()[:150] for x in err if "img KO:" in x}); r["bien"] = not r["problemas"]; return r


def fila(r):
    q = r["quieta"] or [0]
    return "%s %d %-24s %2d turnos %5.1f s; quieta %4d de media, %5d la peor; fotos %d bien, %d mal; js %d; red %d%s%s" % ("MURO " if r["muro"] else "bien " if r["bien"] else "FALLO", r["nivel"], r["nombre"], len(r["turnos"]), r["seg"], sum(q) / len(q), max(q), *r["ima"], len(r["js"]), len(r["red_mal"]), "", "" if r["bien"] else "\n        " + "\n        ".join(r["problemas"]))


class Modelo(Sitio):
    """el mismo sitio, y ademas un modelo de mentira (como el de OpenAI): contesta con el guion del encargo que venga en la peticion"""
    L = []; est = {}; candado = threading.Lock()
    def do_GET(self):
        if self.path == "/health" or self.path.startswith("/v1/models"): return self._echa(200, "application/json", '{"status":"ok","object":"list","data":[{"id":"guion","object":"model"}]}')
        if self.path == "/lista.txt": return self._echa(200, "text/plain; charset=utf-8", "".join("%d en %s%s: %s\n" % (e["nivel"], self.server.base, e["url"][6:], e["encargo"]) for e in Modelo.L))
        return super().do_GET()
    def do_POST(self):
        if "/chat/completions" not in self.path: return super().do_POST()
        q = json.loads(self.rfile.read(int(self.headers["Content-Length"]))); tx = q["messages"][-1]["content"]; tx = tx if isinstance(tx, str) else "".join(x.get("text", "") for x in tx); t = "hola"; e = next((e for e in Modelo.L if e["encargo"] in tx.split("\nMODO:")[0]), None)
        if "ACCION: una sola accion" in json.dumps(q) and e:
            with Modelo.candado:
                s = Modelo.est.setdefault(e["nombre"], dict(g=["IR http://" + self.server.base + "/" + e["url"][6:]] + list(e["guion"]), esp=0, turnos=[], falta="")); s["turnos"].append(tx); g = s["g"]
                while g and g[0] in ("si", "no"): g.pop(0)
                if not g: t = "ACCION: FIN hecho"
                else:
                    n = [cosa(x, tx) for x in re.finditer(r"@(p?)\{(.*?)\}", g[0])]
                    if None in n:
                        s["esp"] += 1; t = "ACCION: ESPERA"
                        if s["esp"] > 3 and g[0].startswith("* "): g.pop(0); s["esp"] = 0
                        elif s["esp"] > 6: s["falta"] = g[0]; g.clear(); t = "ACCION: FIN no aparece"
                    else: a = re.sub(r"@(p?)\{(.*?)\}", lambda x: cosa(x, tx), g.pop(0).removeprefix("* ")); s["esp"] = 0; a, _, ap = a.partition("||"); t = ("APUNTA: " + ap.strip() + "\n" if ap else "") + "ACCION: " + a.strip()
        if not q.get("stream"): return self._echa(200, "application/json", json.dumps({"choices": [{"index": 0, "finish_reason": "stop", "message": {"role": "assistant", "content": t}}]}))
        b = "".join("data: " + json.dumps(d) + "\n\n" for d in ({"choices": [{"index": 0, "delta": {"role": "assistant", "content": t}}]}, {"choices": [{"index": 0, "delta": {}, "finish_reason": "stop"}]})) + "data: [DONE]\n\n"; self._echa(200, "text/event-stream", b)


def sistema(L):
    """los encargos locales en SOMA de verdad: QEMU, 'navegador banco', y el modelo de mentira por la red. No los que necesitan un permiso: no hay nadie para darlo"""
    sys.path.insert(0, str(R / "tests")); import nav_qemu
    Modelo.L = [e for e in L if e["url"].startswith("local:") and "si" not in e["guion"]]; s = Serv(("0.0.0.0", 0), Modelo); s.base = "10.0.2.2:%d" % s.server_address[1]; threading.Thread(target=s.serve_forever, daemon=True).start()
    n = nav_qemu.Nav(lambda r, b: None, ordenes=["@8000", "llm-config servidor " + s.base, "navegador banco http://" + s.base + "/lista.txt"]); t0 = time.time(); visto = 0; mal = 0
    while time.time() - t0 < 200 + 60 * len(Modelo.L) and "navegador banco: %d encargos" % len(Modelo.L) not in n.consola() and "PANIC" not in n.consola() and n.q.poll() is None: time.sleep(1)
    n.foto("/tmp/banco_sistema.ppm"); c = n.consola(); n.fin()
    for e in Modelo.L:
        s = Modelo.est.get(e["nombre"]); p = []
        if not s: p.append("no ha llegado al modelo")
        else:
            if s["falta"]: p.append("no aparece: " + s["falta"])
            elif s["g"]: p.append("se para antes de: " + s["g"][0])
            p += ["no se ve /%s/" % v for v in e["ve"] if not re.search(v, s["turnos"][-1].split("\nMODO:", 1)[-1], re.I | re.S) and v != "GUARDA"]
        mal += bool(p); print("%s %d %-20s %2d turnos  %s" % ("FALLO" if p else "bien ", e["nivel"], e["nombre"], len(s["turnos"]) if s else 0, "; ".join(p)))
    if "-v" in sys.argv: json.dump({k: v["turnos"] for k, v in Modelo.est.items()}, open("/tmp/banco_sistema.json", "w"), ensure_ascii=False)      # lo que ha visto el modelo en cada turno
    for x in re.findall(r"[^\n]*(?:PANIC|ha terminado \(codigo|no suelta el navegador|se cierra la pagina)[^\n]*", c, re.I): print("   ", x[:160])
    i = c.find("== Nivel"); print(c[i:] if "-v" in sys.argv and i > 0 else "", end=""); print("en el sistema: %d encargos, %d con problemas, %.0f s" % (len(Modelo.L), mal, time.time() - t0)); return 1 if mal else 0


def informe(L, f):
    o = ["# Banco de navegación autónoma", "", "%s. %d encargos: %d bien, %d en webs que no dejan pasar, %d con problemas." % (time.strftime("%d-%m-%Y %H:%M"), len(L), sum(r["bien"] and not r["muro"] for r in L), sum(r["muro"] for r in L), sum(not r["bien"] and not r["muro"] for r in L)), "",
         "| Nivel | Encargo | Resultado | Turnos | Segundos | La espera más larga (ms) | Fotos que faltan | Errores de scripts |", "|---|---|---|---|---|---|---|---|"]
    for r in L: o.append("| %d | %s | %s | %d | %.0f | %d | %d de %d | %d |" % (r["nivel"], r["nombre"], "no deja pasar" if r["muro"] else "bien" if r["bien"] else "; ".join(r["problemas"])[:150].replace("|", "/"), len(r["turnos"]), r["seg"], max(r["quieta"] or [0]), r["ima"][1], sum(r["ima"]), len(r["js"])))
    o += ["", "## Detalle", ""]
    for r in L:
        if r["js"] or r["ima_mal"] or r["red_mal"] or not r["bien"]:
            o += ["### %s" % r["nombre"], ""] + ["- " + x for x in r["problemas"]] + ["- script: `%s`" % x for x in r["js"][:8]] + ["- foto: %s" % x for x in r["ima_mal"][:6]] + ["- red: %s" % x for x in r["red_mal"][:6]] + [""]
    Path(f).write_text("\n".join(o) + "\n", encoding="utf-8")


def main():
    a = argparse.ArgumentParser(); a.add_argument("--nivel", default="1-9"); a.add_argument("--solo"); a.add_argument("--local", action="store_true"); a.add_argument("--real", action="store_true"); a.add_argument("--hilos", type=int, default=3); a.add_argument("--informe"); a.add_argument("--ver"); a.add_argument("--sistema", action="store_true"); a.add_argument("-v", action="store_true"); a = a.parse_args()
    n0, n1 = (a.nivel.split("-") + [a.nivel])[:2]; L = [e for e in lee() if int(n0) <= e["nivel"] <= int(n1) and (not a.solo or re.search(a.solo, e["nombre"])) and (not a.ver or a.ver == e["nombre"]) and (not a.local or e["url"].startswith("local:")) and (not a.real or not e["url"].startswith("local:"))]
    if a.sistema: return sistema(L)
    base = "http://127.0.0.1:%d" % sirve()
    if a.ver:
        r = corre(L[0], base); print(r["turnos"][-1] if r["turnos"] else "sin turnos"); print(fila(r)); print("\n".join(r["pasa"])); return 0
    S = []
    with concurrent.futures.ThreadPoolExecutor(a.hilos) as x:
        for r in x.map(lambda e: corre(e, base), L):
            S.append(r); print(fila(r), flush=True)
            if a.v: print("".join("        %s\n" % z for z in r["pasa"] + r["js"][:6] + r["ima_mal"][:6] + r["red_mal"][:6]), end="", flush=True)
    if a.informe: informe(S, a.informe)
    print("%d encargos: %d bien, %d en webs que no dejan pasar, %d con problemas" % (len(S), sum(r["bien"] and not r["muro"] for r in S), sum(r["muro"] for r in S), sum(not r["bien"] and not r["muro"] for r in S)))
    return 1 if any(not r["bien"] and r["url"].startswith("local:") for r in S) else 0


if __name__ == "__main__": sys.exit(main())
