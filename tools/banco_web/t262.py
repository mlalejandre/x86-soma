#!/usr/bin/env python3
"""SOMA_1310_MEDIDORES: test262 (las pruebas oficiales de JavaScript) contra el motor de SOMA, con la lista de las que se sabe que fallan (tests/t262_fallan.txt).
La primera vez baja test262 de GitHub (unos 300 MB, no va en el repositorio) y compila build/t262/jsh, el programa de la orden js para Linux.

  python3 tools/banco_web/t262.py                 una de cada veinte: 1 o 2 minutos. Tras cada parche de JavaScript
  python3 tools/banco_web/t262.py --de 1          todas: un cuarto de hora con dos nucleos. Una vez por tanda
  python3 tools/banco_web/t262.py --de 1 --carpeta language/statements/class      solo una carpeta
  python3 tools/banco_web/t262.py --de 1 --apunta la lista de las que fallan se rehace con lo de hoy
  python3 tools/banco_web/t262.py ... --resumen   que carpetas y que novedades del lenguaje fallan mas

Sale con 1 si falla alguna que no este en la lista. Se quedan fuera: Temporal, intl402, los modulos y las que necesitan $262."""
import argparse, collections, json, os, re, shutil, subprocess, sys, threading, time
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent; T = Path(os.environ.get("TEST262", "/tmp/test262")); LISTA = R / "tests/t262_fallan.txt"
VERSION = "3bdf15a6e251c469fea90cc613486b84272785a7"      # la lista es de esta version: si se cambia, hay que rehacerla (--apunta)
def trae():
    if (T / "harness/assert.js").exists(): return
    print("bajando test262 a %s..." % T, flush=True); T.mkdir(parents=True, exist_ok=True)
    for o in (["init", "-q"], ["fetch", "-q", "--depth", "1", "https://github.com/tc39/test262", VERSION], ["checkout", "-q", "FETCH_HEAD"]): subprocess.run(["git", "-C", str(T)] + o, check=True)
def compila(D):
    """El programa de tests/jsrun_host_274, con los numeros del procesador, como el navegador."""
    fs = [R / x for x in ("src/apps/jsrun_core.c", "src/apps/web_html.c", "src/apps/web_css.c", "src/apps/web_f64.c", "src/apps/web_regex.c")] + sorted(R.glob("src/apps/web_js_*.c")) + [R / "tests/jsrun_host_274/harness.c"]
    inc = ["-I%s/src%s" % (R, x) for x in ("/core", "/apps", "/net", "/arch/x86_64", "/drivers", "/ui", "/fs", "/fonts", "/icons", "/lang", "/agent", "", "/user")] + ["-I%s/tests/jsrun_host_274" % R]
    fl = "-m64 -O2 -g -w -fno-stack-protector -fno-strict-aliasing -fwrapv -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_WEBSVC=1 -DSOMA_F64_HW=1 -MMD -MP".split(); D.mkdir(parents=True, exist_ok=True); cc = os.environ.get("HOST_CC", "gcc")
    mk = "O := %s\n%s/jsh: $(O)\n\t%s -no-pie $^ -Wl,--allow-multiple-definition -lm -o $@\n" % (" ".join("%s/%s.o" % (D, f.stem) for f in fs), D, cc)
    for f in fs: mk += "%s/%s.o: %s\n\t%s %s %s -c $< -o $@\n" % (D, f.stem, f, cc, " ".join(fl), " ".join(inc))
    (D / "mk").write_text(mk + "-include $(O:.o=.d)\n"); subprocess.run(["make", "-s", "--no-print-directory", "-j%d" % (os.cpu_count() or 1), "-f", str(D / "mk"), str(D / "jsh")], check=True); return D / "jsh"
def busca(carpeta):
    L = []
    for b in ("language", "built-ins", "annexB"):
        for d, _, fs in os.walk(T / "test" / b):
            if "/Temporal" in d or "/intl402" in d: continue
            L += [os.path.relpath(os.path.join(d, f), T / "test") for f in fs if f.endswith(".js") and "_FIXTURE" not in f]
    return sorted(x for x in L if not carpeta or x.startswith(carpeta.strip("/")))
H = {}
def arnes(n):
    if n not in H: H[n] = (T / "harness" / n).read_text(encoding="utf8")
    return H[n]
def lista(y, k):
    m = re.search(k + r":\s*\[(.*?)\]", y, re.S)
    if m: return [x.strip() for x in m[1].split(",") if x.strip()]
    m = re.search(k + r":\s*\n((?:\s+-\s*\S+\n)+)", y); return re.findall(r"-\s*(\S+)", m[1]) if m else []
def una(p, ws, jsh, plazo):
    s = (T / "test" / p).read_text(encoding="utf8", errors="replace"); m = re.search(r"/\*---(.*?)---\*/", s, re.S); y = m[1] if m else ""
    fl = lista(y, "flags"); neg = re.search(r"negative:\s*\n\s+phase:\s*(\w+)\s*\n\s+type:\s*(\w+)", y); r = {"p": p, "fe": lista(y, "features")}
    if "module" in fl or "$262" in s or "CanBlockIsFalse" in fl or "CanBlockIsTrue" in fl: r["r"] = "omitida"; return r
    a = "" if "raw" in fl else ('"use strict";\n' if "onlyStrict" in fl else "") + arnes("assert.js") + "\n" + arnes("sta.js") + "\n" + (arnes("doneprintHandle.js") + "\n" if "async" in fl else "") + "".join(arnes(x) + "\n" for x in lista(y, "includes"))
    (ws / "t.js").write_text(a + s, encoding="utf8")
    try: q = subprocess.run([str(jsh), "t.js"], capture_output=True, timeout=plazo, env=dict(os.environ, JSR_WS=str(ws))); o = (q.stdout + q.stderr).decode("utf8", "replace"); rc = q.returncode
    except subprocess.TimeoutExpired: o = "PLAZO"; rc = -9
    if neg: ok = rc != 0 and neg[2] in o
    else: ok = rc == 0 and "[error]" not in o and "Test262:AsyncTestFailure" not in o and ("async" not in fl or "Test262:AsyncTestComplete" in o)
    r["r"] = "bien" if ok else "mal"
    if not ok: r["rc"] = rc; r["e"] = ("se esperaba %s y: " % neg[2] if neg else "") + " ".join(l for l in o.split("\n") if l and not l.startswith("[codigo"))[:200]
    return r
def lee_lista():
    """Agrupadas por carpeta: "carpeta/: una dos tres"."""
    S = set()
    for l in LISTA.read_text().split("\n") if LISTA.exists() else []:
        if ":" in l and not l.startswith("#"): d, n = l.split(":", 1); S |= {d + x + ".js" for x in n.split()}
    return S
def escribe_lista(S):
    D = collections.defaultdict(list)
    for p in sorted(S): d, n = p.rsplit("/", 1); D[d + "/"].append(n[:-3])
    LISTA.write_text("# Pruebas de test262 (%s) que el motor de JavaScript no pasa. La escribe tools/banco_web/t262.py --de 1 --apunta\n" % VERSION[:12] + "".join("%s: %s\n" % (d, " ".join(n)) for d, n in sorted(D.items())))
def main():
    a = argparse.ArgumentParser(); a.add_argument("--de", type=int, default=20); a.add_argument("--desde", type=int, default=0); a.add_argument("--carpeta", default=""); a.add_argument("--hilos", type=int, default=os.cpu_count() or 1)
    a.add_argument("--apunta", action="store_true"); a.add_argument("--resumen", action="store_true"); a.add_argument("--plazo", type=int, default=20); a.add_argument("--jsh", default=""); a.add_argument("--salida", default=""); a = a.parse_args()
    trae(); D = R / "build/t262"; jsh = Path(a.jsh) if a.jsh else compila(D); L = busca(a.carpeta)[a.desde::a.de]; F = lee_lista(); res = []; it = iter(L); lk = threading.Lock(); t0 = time.time()
    def hilo(k):
        ws = D / ("ws%d_%d" % (os.getpid(), k)); ws.mkdir(parents=True, exist_ok=True)
        while True:
            with lk: p = next(it, None)
            if p is None: break
            r = una(p, ws, jsh, min(5, a.plazo) if p in F and not a.apunta else a.plazo)
            with lk:
                res.append(r)
                if len(res) % 2000 == 0: print("  %d de %d, %d s" % (len(res), len(L), time.time() - t0), flush=True)
        shutil.rmtree(ws, ignore_errors=True)
    hs = [threading.Thread(target=hilo, args=(k,)) for k in range(a.hilos)]; [h.start() for h in hs]; [h.join() for h in hs]
    ws = D / ("ws%d" % os.getpid()); ws.mkdir(exist_ok=True)
    for i, r in enumerate(res):      # las que no estaban en la lista, otra vez y solas: que no sea la maquina
        if r["r"] == "mal" and not a.apunta and r["p"] not in F: res[i] = una(r["p"], ws, jsh, a.plazo * 2)
    shutil.rmtree(ws, ignore_errors=True); c = collections.Counter(r["r"] for r in res); n = c["bien"] + c["mal"]
    print("test262: %d de %d pasan (%.1f %%); %d omitidas; %d s" % (c["bien"], n, 100 * c["bien"] / max(1, n), c["omitida"], time.time() - t0))
    if a.salida: Path(a.salida).write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in sorted(res, key=lambda r: r["p"])))
    if a.resumen:
        for t, cl in (("carpetas", lambda r: ["/".join(r["p"].split("/")[:2])]), ("novedades del lenguaje", lambda r: r["fe"] or ["(sin etiqueta)"])):
            C = collections.defaultdict(collections.Counter)
            for r in res:
                if r["r"] != "omitida":
                    for k in cl(r): C[k][r["r"]] += 1
            print("\n-- %s con mas fallos (fallan / total, %% que pasa)" % t)
            for k, v in sorted(C.items(), key=lambda x: -x[1]["mal"])[:40]: print("%-52s %4d / %4d   %3.0f %%" % (k, v["mal"], v["mal"] + v["bien"], 100 * v["bien"] / (v["bien"] + v["mal"])))
    mal = {r["p"]: r for r in res if r["r"] == "mal"}; ya = {r["p"] for r in res if r["r"] == "bien"} & F
    if a.apunta: escribe_lista((F - {r["p"] for r in res}) | set(mal)); print("apuntadas en %s: %d que fallan" % (LISTA.relative_to(R), len(lee_lista()))); return 0
    rotas = sorted(set(mal) - F)
    if ya: print("pasan y estan en la lista de las que fallan: %d (con --apunta se quitan)" % len(ya))
    for p in rotas[:60]: print("MAL  %s\n     %s" % (p, mal[p].get("e", "")))
    print("test262: TODO BIEN" if not rotas else "test262: %d QUE PASABAN YA NO PASAN" % len(rotas)); return 1 if rotas else 0
if __name__ == "__main__": sys.exit(main())
