#!/usr/bin/env python3
"""SOMA_1310_MEDIDORES: webs de verdad en el motor de SOMA y en Chrome sin ventana, una al lado de otra: errores de JavaScript, elementos, texto, imagenes, tiempo de procesador y una foto doble.
  python3 tools/banco_web/en_vivo.py https://una.web https://otra.web       deja /tmp/vivo/res.jsonl y /tmp/vivo/*_dos.png (SOMA a la izquierda)
  python3 tools/banco_web/en_vivo.py --resumen [/tmp/vivo/res.jsonl]        en que se parecen y los errores agrupados
Las webs que piden demostrar que se es una persona no se comparan ni se rodean. Para tiempos, de una en una y con la maquina libre."""
import collections, json, os, re, resource, subprocess, sys, time
from pathlib import Path
D = os.environ.get("VIVO", "/tmp/vivo") + "/"; M = os.environ.get("SOMA_MOTOR", str(Path(__file__).resolve().parent.parent.parent / "build/banco/motor"))
E = """JSON.stringify({t:document.title.slice(0,80),h:document.documentElement.scrollHeight,n:document.getElementsByTagName('*').length,tx:(document.body?document.body.innerText:'').length,
im:Array.prototype.filter.call(document.images,function(i){return i.complete&&i.naturalWidth>0}).length,imt:document.images.length,sc:document.scripts.length,fr:document.getElementsByTagName('iframe').length,
vis:Array.prototype.filter.call(document.body?document.body.getElementsByTagName('*'):[],function(e){var r=e.getBoundingClientRect();return r.width>0&&r.height>0&&r.top<800&&r.bottom>0}).length})""".replace("\n", "")
def una(u):
    n = re.sub(r"[^a-z0-9]+", "_", u.split("://")[1].lower()).strip("_")[:40]; r = {"u": u, "n": n}; os.makedirs(D, exist_ok=True); a = resource.getrusage(resource.RUSAGE_CHILDREN); t0 = time.time()
    try: p = subprocess.run([M, u, "-w", "1280", "-h", "800", "-t", "7000", "-o", D + n + "_soma.ppm", "-e", E], capture_output=True, timeout=60); s = (p.stdout + p.stderr).decode("utf8", "replace"); r["soma_rc"] = p.returncode
    except subprocess.TimeoutExpired as e: s = ((e.stdout or b"") + (e.stderr or b"")).decode("utf8", "replace"); r["soma_rc"] = "plazo"
    b = resource.getrusage(resource.RUSAGE_CHILDREN); r["soma_cpu"] = round(b.ru_utime + b.ru_stime - a.ru_utime - a.ru_stime, 2); r["soma_s"] = round(time.time() - t0, 1)
    m = re.findall(r'^(\{"t":.*\})$', s, re.M); r["soma"] = json.loads(m[-1]) if m else None; er = [l[2:200] for l in s.split("\n") if l.startswith("2\t")]; r["soma_err"] = sorted(set(er), key=er.index)[:25]
    try:
        from playwright.sync_api import sync_playwright
        with sync_playwright() as p:
            px = os.environ.get("HTTPS_PROXY"); b = p.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox", "--hide-scrollbars", "--lang=es-ES"], proxy={"server": px} if px else None)
            c = b.new_context(viewport={"width": 1280, "height": 800}, ignore_https_errors=bool(px), locale="es-ES"); g = c.new_page(); er = []; g.on("pageerror", lambda x: er.append(str(x)[:200])); cd = c.new_cdp_session(g); cd.send("Performance.enable")
            try: g.goto(u, wait_until="load", timeout=30000)
            except Exception as x: r["chrome_goto"] = str(x)[:120]
            g.wait_for_timeout(6000); P = {x["name"]: x["value"] for x in cd.send("Performance.getMetrics")["metrics"]}; r["chrome_perf"] = {k: round(P.get(k, 0), 3) for k in ("ScriptDuration", "TaskDuration", "JSHeapUsedSize")}
            try: r["chrome"] = json.loads(g.evaluate(E))
            except Exception as x: r["chrome"] = None
            r["chrome_err"] = sorted(set(er), key=er.index)[:15]; g.screenshot(path=D + n + "_chrome.png"); b.close()
        from PIL import Image
        A = Image.open(D + n + "_soma.ppm").convert("RGB").crop((0, 0, 1280, 800)); B = Image.open(D + n + "_chrome.png").convert("RGB").crop((0, 0, 1280, 800)); o = Image.new("RGB", (2570, 800), "red"); o.paste(A, (0, 0)); o.paste(B, (1290, 0))
        o.resize((1285, 400)).save(D + n + "_dos.png"); os.remove(D + n + "_soma.ppm"); os.remove(D + n + "_chrome.png")
    except Exception as x: r["fallo"] = str(x)[:200]
    open(D + "res.jsonl", "a").write(json.dumps(r, ensure_ascii=False) + "\n"); s, c = r.get("soma") or {}, r.get("chrome") or {}
    print("%-40s elementos %s / %s   texto %s / %s   procesador %.1f s / %.1f   errores %d / %d" % (n, s.get("n"), c.get("n"), s.get("tx"), c.get("tx"), r["soma_cpu"], r.get("chrome_perf", {}).get("TaskDuration", 0), len(r["soma_err"]), len(r.get("chrome_err", []))), flush=True)
    for e in r["soma_err"][:6]: print("     " + e[:180])
def resumen(f):
    L = [json.loads(l) for l in open(f)]; print(len(L), "webs"); bot = re.compile(r"just a moment|access denied|captcha|human|verif|robot|blocked|attention required|un momento|403|forbidden", re.I); K = collections.defaultdict(list)
    for r in L:
        s, c = r.get("soma") or {}, r.get("chrome") or {}
        if not s: k = "SOMA: sin datos"
        elif bot.search(s.get("t") or "") or bot.search(c.get("t") or "") or (s.get("n", 0) < 60 and c.get("n", 0) < 60): k = "piden demostrar que se es una persona (no se comparan)"
        elif c.get("n", 0) < 30: k = "Chrome no la cargo"
        else: q = s["n"] / c["n"]; k = "SOMA con menos elementos" if q < .7 else "SOMA con mas elementos" if q > 1.3 else "parecidas"
        K[k].append("%s (%s / %s)" % (r["n"], s.get("n"), c.get("n")))
    for k, v in K.items(): print("\n== %s: %d\n%s" % (k, len(v), " ; ".join(v)))
    W = collections.defaultdict(set)
    for r in L:
        for e in r["soma_err"]: W[re.sub(r"\d+", "N", re.sub(r"'[^']{0,60}'", "'...'", re.sub(r"https?://\S+", "URL", e)))[:110]].add(r["n"][:18])
    print("\n== errores de JavaScript en SOMA (en cuantas webs)")
    for k, v in sorted(W.items(), key=lambda x: -len(x[1]))[:60]: print("%3d  %s   [%s]" % (len(v), k, ", ".join(sorted(v)[:4])))
    print("\nwebs con algun error: SOMA %d, Chrome %d" % (sum(1 for r in L if r["soma_err"]), sum(1 for r in L if r.get("chrome_err"))))
if __name__ == "__main__":
    a = sys.argv[1:]
    if not a: print(__doc__)
    elif a[0] == "--resumen": resumen(a[1] if len(a) > 1 else D + "res.jsonl")
    else: [una(u) for u in a]
