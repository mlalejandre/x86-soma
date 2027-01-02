#!/usr/bin/env python3
# SOMA_1644_BANCO_DICTADO: banco de pruebas del dictado (voz a texto). Mide en Linux el mismo programa que usa SOMA (make voz-host).
#
#   python3 tools/banco_dictado.py audios  --piper DIR            voz sintetica (Piper) limpia y con ruido, eco, pausas...
#   python3 tools/banco_dictado.py reales  --mls DIR --fleurs DIR voz de personas, de dos corpus abiertos con su texto
#   python3 tools/banco_dictado.py propias --dir DIR              grabaciones propias: x.wav y x.txt con lo que se dijo
#   python3 tools/banco_dictado.py mide NOMBRE [--op "-C -b 1"]   reconoce todos los audios con esas opciones
#   python3 tools/banco_dictado.py compara BASE OTRA...           tabla de errores por grupo y por tipo de audio
#   python3 tools/banco_dictado.py fallos NOMBRE [-n 20]          lo que se dijo y lo que salio, de peor a mejor
#
# Todo queda en --banco (por defecto ../banco_dictado, fuera del repositorio): ni los audios ni los modelos se guardan en git.
# Instrucciones y de donde sale cada cosa: docs/DICTADO_MEDIDAS.md. numpy, piper-tts y ffmpeg solo hacen falta para crear los audios.
import argparse, collections, json, os, random, re, subprocess, sys, tempfile, unicodedata, wave

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORPUS = os.path.join(RAIZ, "tools", "banco_dictado", "corpus.txt")
TASA = 16000
GRUPOS = ["corta", "media", "larga", "muylarga"]
VARIANTES = ["pausas", "bajo", "ruido20", "ruido10", "eco", "banda", "portatil", "cortado"]
TEXTOS_VARIANTES = ["c10", "m01", "m04", "m12", "l01", "l02", "l09"]

# ---------------------------------------------------------------- texto: normalizar y comparar
UNI = "cero uno dos tres cuatro cinco seis siete ocho nueve diez once doce trece catorce quince dieciseis diecisiete dieciocho diecinueve veinte " \
      "veintiuno veintidos veintitres veinticuatro veinticinco veintiseis veintisiete veintiocho veintinueve".split()
DEC = {3: "treinta", 4: "cuarenta", 5: "cincuenta", 6: "sesenta", 7: "setenta", 8: "ochenta", 9: "noventa"}
CEN = {1: "ciento", 2: "doscientos", 3: "trescientos", 4: "cuatrocientos", 5: "quinientos", 6: "seiscientos", 7: "setecientos", 8: "ochocientos", 9: "novecientos"}


def numero(n):
    if n < 30:
        return UNI[n]
    if n < 100:
        return DEC[n // 10] + (" y " + UNI[n % 10] if n % 10 else "")
    if n == 100:
        return "cien"
    if n < 1000:
        return CEN[n // 100] + (" " + numero(n % 100) if n % 100 else "")
    if n < 1000000:
        m = "mil" if n // 1000 == 1 else numero(n // 1000) + " mil"
        return m + (" " + numero(n % 1000) if n % 1000 else "")
    if n < 10**12:
        m = "un millon" if n // 10**6 == 1 else numero(n // 10**6) + " millones"
        return m + (" " + numero(n % 10**6) if n % 10**6 else "")
    return " ".join(UNI[int(c)] for c in str(n))


def normaliza(t):
    """minusculas, sin signos ni acentos (la enie se queda) y con los numeros en letra: "10:30" y "diez y media" no se pueden igualar
    sin inventar, pero "42 euros" y "cuarenta y dos euros" si."""
    t = t.lower().replace("\u00f1", "\x01")
    t = "".join(c for c in unicodedata.normalize("NFD", t) if unicodedata.category(c) != "Mn").replace("\x01", "\u00f1")
    t = re.sub(r"(\d)[.\u202f ](?=\d{3}(\D|$))", r"\1", t)
    t = t.replace("%", " por ciento ").replace("\u20ac", " euros ").replace("$", " dolares ").replace("km/h", " kilometros por hora ")
    t = re.sub(r"(\d+),(\d+)", lambda m: m.group(1) + " con " + m.group(2), t)
    t = re.sub(r"(\d{1,2}):(\d\d)", lambda m: m.group(1) + (" y cuarto" if m.group(2) == "15" else " y media" if m.group(2) == "30" else "" if m.group(2) == "00" else " y " + m.group(2)), t)
    t = re.sub(r"\d+", lambda m: " " + numero(int(m.group(0))) + " ", t)
    t = re.sub(r"[^a-z\u00f1 ]+", " ", t)
    # genero y apocope de los numeros: al pasar cifras a letra no se sabe cual se dijo
    cambia = {"una": "uno", "un": "uno", "ciento": "cien", "veintiun": "veintiuno", "veintiuna": "veintiuno", "primer": "primero"}
    return [cambia.get(re.sub(r"^(\w+)cientas$", r"\1cientos", w), re.sub(r"^(\w+)cientas$", r"\1cientos", w)) for w in t.split()]


def alinea(ref, hip):
    """(cambiadas, omitidas, inventadas) con la distancia de edicion minima."""
    n, m = len(ref), len(hip)
    ant = [(j, 0, 0, j) for j in range(m + 1)]
    for i in range(1, n + 1):
        act = [(i, 0, i, 0)] + [None] * m
        for j in range(1, m + 1):
            a = ant[j - 1]
            if ref[i - 1] == hip[j - 1]:
                act[j] = a
                continue
            b, c = ant[j], act[j - 1]
            k = min(a[0], b[0], c[0])
            if a[0] == k:
                act[j] = (k + 1, a[1] + 1, a[2], a[3])
            elif b[0] == k:
                act[j] = (k + 1, b[1], b[2] + 1, b[3])
            else:
                act[j] = (k + 1, c[1], c[2], c[3] + 1)
        ant = act
    return ant[m][1:]


def error(ref, hip):
    r, h = normaliza(ref), normaliza(hip)
    s, d, i = alinea(r, h)
    a, b = "".join(r), "".join(h)
    cs, cd, ci = alinea(a, b)
    return {"pal": len(r), "camb": s, "omit": d, "inv": i, "car": len(a), "ecar": cs + cd + ci}


# ---------------------------------------------------------------- audios
def lee_corpus():
    v = []
    for l in open(CORPUS, encoding="utf-8"):
        l = l.strip()
        if l and l[0] != "#":
            v.append(l.split("|", 3))
    return v


def guarda(ruta, x):
    import numpy as np
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    with wave.open(ruta, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(TASA)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())


def ffmpeg(ent, filtro=None):
    import numpy as np
    o = ["ffmpeg", "-v", "error", "-i", ent, "-ac", "1", "-ar", str(TASA)] + (["-af", filtro] if filtro else []) + ["-f", "s16le", "-"]
    return np.frombuffer(subprocess.check_output(o), dtype="<i2").astype("float32") / 32768


def ruido_rosa(n, rng):
    import numpy as np
    f = np.fft.rfft(rng.standard_normal(n + 1024))
    k = np.arange(len(f)); k[0] = 1
    x = np.fft.irfft(f / np.sqrt(k))[:n]
    return (x / (np.sqrt(np.mean(x * x)) + 1e-9)).astype("float32")


def nivel_voz(x):
    import numpy as np
    f = x[:len(x) // 320 * 320].reshape(-1, 320)
    e = np.sqrt((f * f).mean(1)); e = e[e > e.max() * 0.1]
    return float(np.sqrt((e * e).mean()))


def eco(x, rt, rng):
    import numpy as np
    n = int(rt * TASA)
    h = rng.standard_normal(n).astype("float32") * np.exp(-6.9 * np.arange(n) / n) * 0.06
    h[0] = 1
    y = np.fft.irfft(np.fft.rfft(x, len(x) + n) * np.fft.rfft(h, len(x) + n), len(x) + n)
    return (y * (np.abs(x).max() / (np.abs(y).max() + 1e-9))).astype("float32")


def variante(nombre, x, frases, rng):
    import numpy as np
    fondo = lambda n: ruido_rosa(n, rng) * 0.0008
    if nombre == "pausas":                       # silencios de 1 a 3 s entre las frases y las comas
        t = []
        for f in frases:
            t += [f, fondo(int(TASA * rng.uniform(1.0, 3.0)))]
        return np.concatenate(t[:-1])
    if nombre == "bajo":
        return x * (0.012 / nivel_voz(x))        # -38 dBFS: un microfono que llega muy bajo
    if nombre in ("ruido20", "ruido10"):
        return x + ruido_rosa(len(x), rng) * nivel_voz(x) * 10 ** (-int(nombre[5:]) / 20)
    if nombre == "eco":
        return eco(x, 0.6, rng)
    if nombre == "banda":                        # como por telefono: de 300 a 3400 Hz
        f = np.fft.rfft(x); k = np.fft.rfftfreq(len(x), 1 / TASA); f[(k < 300) | (k > 3400)] = 0
        return np.fft.irfft(f, len(x)).astype("float32")
    if nombre == "portatil":                     # microfono de portatil a medio metro: algo de eco, ventilador y nivel bajo
        y = eco(x, 0.35, rng); y *= 0.03 / nivel_voz(y)
        return y + ruido_rosa(len(y), rng) * 0.03 * 10 ** (-15 / 20)
    if nombre == "cortado":                      # se suelta Alt antes de acabar: faltan los ultimos 120 ms de voz
        e = np.abs(x) > 0.02 * np.abs(x).max()
        fin = int(np.nonzero(e)[0][-1])
        return x[:max(TASA // 2, fin - TASA * 120 // 1000)]
    raise SystemExit("variante desconocida: " + nombre)


def cmd_audios(a):
    import numpy as np
    try:
        from piper_tts import PiperVoice, SynthesisConfig
    except ImportError:
        from piper import PiperVoice, SynthesisConfig
    voces = []
    for f in sorted(os.listdir(a.piper)):
        if f.endswith(".onnx"):
            v = PiperVoice.load(os.path.join(a.piper, f))
            for h in range(min(2, v.config.num_speakers or 1)):
                voces.append((f[:-5].rsplit("-", 1)[0] + (f"_{h}" if (v.config.num_speakers or 1) > 1 else ""), v, h if (v.config.num_speakers or 1) > 1 else None))
    print("voces:", ", ".join(v[0] for v in voces))
    ritmos = [1.0, 0.85, 1.15]
    rng = np.random.default_rng(1644)
    man = []

    def di(voz, texto, ritmo):
        t = []
        for c in voz[1].synthesize(texto, SynthesisConfig(speaker_id=voz[2], length_scale=ritmo)):
            t.append(c.audio_float_array); tasa = c.sample_rate
        x = np.concatenate(t)
        with tempfile.NamedTemporaryFile(suffix=".wav") as tf:
            with wave.open(tf.name, "wb") as w:
                w.setnchannels(1); w.setsampwidth(2); w.setframerate(tasa)
                w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
            return ffmpeg(tf.name)

    def pon(clave, grupo, tipo, voz, x, ref):
        # como en una grabacion de verdad: algo de silencio con fondo al principio y al final
        if tipo != "cortado":
            x = np.concatenate([ruido_rosa(TASA * 3 // 10, rng) * 0.0008, x, ruido_rosa(TASA * 2 // 10, rng) * 0.0008]) if tipo in ("limpio", "pausas") else x
        r = f"/a/{clave}.wav"
        guarda(os.path.join(a.banco, "voz_raiz" + r), x)
        man.append({"clave": clave, "ruta": r, "grupo": grupo, "origen": "sintetica", "tipo": tipo, "voz": voz, "dur": round(len(x) / TASA, 2), "ref": ref})

    for k, (cl, gr, tema, tx) in enumerate(lee_corpus()):
        v = voces[k % len(voces)]; rt = ritmos[k // len(voces) % 3]
        x = di(v, tx, rt)
        pon(cl, gr, "limpio", v[0], x, tx)
        if cl in TEXTOS_VARIANTES:
            fr = [di(v, f, rt) for f in re.findall(r"[^.,;:?!]+[.,;:?!]*", tx) if f.strip()]
            for va in VARIANTES:
                pon(f"{cl}_{va}", gr, va, v[0], variante(va, x, fr, rng), tx)
    # sin voz: no tiene que salir nada. Silencio, ventilador, zumbido de la red, teclado y golpes
    n = TASA * 6; t = np.arange(n) / TASA
    tecl = ruido_rosa(n, rng) * 0.001
    for k in range(25):
        p = int(rng.uniform(0, n - 800)); tecl[p:p + 800] += rng.standard_normal(800) * np.exp(-np.arange(800) / 90) * rng.uniform(0.05, 0.3)
    for cl, x in (("silencio", ruido_rosa(n, rng) * 0.0005), ("ventilador", ruido_rosa(n, rng) * 0.02), ("ventilador2", ruido_rosa(n, rng) * 0.02 * (1 + 0.3 * np.sin(2 * np.pi * 0.7 * t))),
                  ("zumbido", 0.02 * np.sin(2 * np.pi * 100 * t) + ruido_rosa(n, rng) * 0.002), ("teclado", tecl)):
        pon("z_" + cl, "media", "sinvoz", "-", x, "")
    escribe_manifiesto(a, man, "sintetica")


def cmd_reales(a):
    import numpy as np
    man = []
    rnd = random.Random(1644)
    if a.fleurs:
        vistos = {}
        for l in open(os.path.join(a.fleurs, "..", "test.tsv"), encoding="utf-8"):
            c = l.rstrip("\n").split("\t")
            vistos.setdefault(c[0], []).append(c)
        for fid in rnd.sample(sorted(vistos), a.n_fleurs):
            c = rnd.choice(vistos[fid])
            x = ffmpeg(os.path.join(a.fleurs, "test", c[1])); d = len(x) / TASA
            clave = "fl" + fid; guarda(os.path.join(a.banco, "voz_raiz/a", clave + ".wav"), x)
            man.append({"clave": clave, "ruta": f"/a/{clave}.wav", "grupo": "media" if d < 12 else "larga", "origen": "real", "tipo": "fleurs", "voz": c[6].lower(), "dur": round(d, 2), "ref": c[2]})
    if a.mls:
        tx = dict(l.rstrip("\n").split("\t") for l in open(os.path.join(a.mls, "transcripts.txt"), encoding="utf-8"))
        seg = collections.defaultdict(list)
        for l in open(os.path.join(a.mls, "segments.txt"), encoding="utf-8"):
            i, u, t0, t1 = l.split("\t"); seg[(i.split("_")[0], u)].append((float(t0), float(t1), i))
        hab = collections.defaultdict(list)                # tiradas seguidas de una misma grabacion, por hablante
        for (h, u), v in sorted(seg.items()):
            v.sort(); r = [v[0]]
            for x in v[1:]:
                if abs(x[0] - r[-1][1]) < 1.0:
                    r.append(x)
                else:
                    hab[h].append(r); r = [x]
            hab[h].append(r)
        for k, h in enumerate(sorted(hab)):
            sueltos = [s for r in hab[h] for s in r if s[1] - s[0] >= 12]
            s = rnd.choice(sueltos or [s for r in hab[h] for s in r])
            lotes = [("mls" + h, [s])]
            largas = [r for r in hab[h] if len(r) >= 3]
            if largas and k % 5 < 3:
                r = rnd.choice(largas); q = rnd.randrange(0, len(r) - 2); n = 3 + k % 3; lotes.append(("mll" + h, r[q:q + n]))
            for clave, ss in lotes:
                # cada tramo del corpus viene de una grabacion seguida; entre tramos van 250 ms, lo que se recorto al partirla
                t = []
                for _, _, i in ss:
                    t += [ffmpeg(os.path.join(a.mls, i + ".flac")), np.zeros(TASA // 4, "float32")]
                x = np.concatenate(t[:-1]); d = len(x) / TASA
                guarda(os.path.join(a.banco, "voz_raiz/a", clave + ".wav"), x)
                man.append({"clave": clave, "ruta": f"/a/{clave}.wav", "grupo": "media" if d < 12 else "larga" if d < 31 else "muylarga", "origen": "real", "tipo": "mls", "voz": h,
                            "dur": round(d, 2), "ref": " ".join(tx[i] for _, _, i in ss)})
    escribe_manifiesto(a, man, "real")


def cmd_propias(a):
    man = []
    for f in sorted(os.listdir(a.dir)):
        b, e = os.path.splitext(f); t = os.path.join(a.dir, b + ".txt")
        if e.lower() != ".wav" or not os.path.exists(t):
            continue
        x = ffmpeg(os.path.join(a.dir, f)); d = len(x) / TASA; clave = "yo_" + re.sub(r"\W", "_", b)
        guarda(os.path.join(a.banco, "voz_raiz/a", clave + ".wav"), x)
        man.append({"clave": clave, "ruta": f"/a/{clave}.wav", "grupo": "corta" if d < 5 else "media" if d < 12 else "larga" if d < 31 else "muylarga", "origen": "propia",
                    "tipo": "propia", "voz": "autor", "dur": round(d, 2), "ref": open(t, encoding="utf-8").read().strip()})
    escribe_manifiesto(a, man, "propia")


def escribe_manifiesto(a, man, origen):
    p = os.path.join(a.banco, "audios.json")
    v = [x for x in (json.load(open(p, encoding="utf-8")) if os.path.exists(p) else []) if x["origen"] != origen] + man
    json.dump(v, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    for o in ("sintetica", "real", "propia"):
        q = [x for x in v if x["origen"] == o]
        if q:
            print(f"{o}: {len(q)} audios, {sum(x['dur'] for x in q):.0f} s")


# ---------------------------------------------------------------- medir
def elige(a, v):
    if a.solo:
        r = re.compile(a.solo); v = [x for x in v if r.search("/".join([x["clave"], x["grupo"], x["origen"], x["tipo"]]))]
    return v


def cmd_mide(a):
    v = elige(a, json.load(open(os.path.join(a.banco, "audios.json"), encoding="utf-8")))
    os.makedirs(os.path.join(a.banco, "medidas"), exist_ok=True)
    partes = [[] for _ in range(a.procesos)]                # repartidos por duracion: acaban a la vez
    for x in sorted(v, key=lambda x: -x["dur"]):
        min(partes, key=lambda p: sum(y["dur"] for y in p)).append(x)
    ps = []
    for k, p in enumerate(partes):
        l = f"/lista_{a.nombre}_{k}.txt"
        open(os.path.join(a.banco, "voz_raiz" + l), "w").write("".join(x["ruta"] + "\n" for x in p))
        o = [os.path.abspath(a.programa), "-H", "3072", "-m", "/modelos/" + a.modelo, "-t", "1", "-D"] + a.op.split() + ["-L", l]
        ps.append(subprocess.Popen(o, cwd=a.banco, stdout=subprocess.PIPE, stderr=subprocess.STDOUT))
    sal = {}
    import threading
    def lee(p):
        act = None
        for l in p.stdout:
            l = l.decode("utf-8", "replace").rstrip("\n")
            if l.startswith("[voz] == "):
                act = l[9:]; sal[act] = {"texto": "", "info": []}
            elif act is None:
                print(l)
            elif l.startswith("[voz] # "):
                c = l[8:].split(); sal[act]["t"] = {c[i]: float(c[i + 1]) for i in range(0, len(c) - 1, 2)}
            elif l.startswith("[voz]"):
                sal[act]["info"].append(l)
            elif l:
                sal[act]["texto"] = (sal[act]["texto"] + " " + l).strip()
    hs = [threading.Thread(target=lee, args=(p,)) for p in ps]
    [h.start() for h in hs]; [h.join() for h in hs]
    if any(p.wait() for p in ps):
        print("AVISO: el programa acabo con error", [p.returncode for p in ps])
    res = []
    for x in v:
        s = sal.get(x["ruta"], {"texto": "", "info": ["sin salida"]})
        res.append({**x, "hip": s["texto"], "info": s["info"], "t": s.get("t", {}), **error(x["ref"], s["texto"])})
    json.dump({"op": a.op, "modelo": a.modelo, "res": res}, open(os.path.join(a.banco, "medidas", a.nombre + ".json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(linea(a.nombre, res))


def resumen(r):
    p = sum(x["pal"] for x in r) or 1; c = sum(x["car"] for x in r) or 1
    er = [x["camb"] + x["omit"] + x["inv"] for x in r]
    return {"n": len(r), "wer": 100 * sum(er) / p, "cer": 100 * sum(x["ecar"] for x in r) / c, "omit": 100 * sum(x["omit"] for x in r) / p, "inv": 100 * sum(x["inv"] for x in r) / p,
            "graves": sum(1 for x, e in zip(r, er) if e > 0.3 * max(1, x["pal"])), "t": sum(x["t"].get("total", 0) for x in r) / 1000 / max(1, len(r)), "pal": p, "er": sum(er)}


def linea(n, r):
    s = resumen(r)
    return f"{n:22s} {s['n']:4d} {s['wer']:7.2f} {s['cer']:7.2f} {s['omit']:7.2f} {s['inv']:7.2f} {s['graves']:6d} {s['t']:8.2f}"


CAB = f"{'':22s} {'n':>4s} {'pal%':>7s} {'car%':>7s} {'omit%':>7s} {'inv%':>7s} {'graves':>6s} {'s/audio':>8s}"


def cmd_compara(a):
    m = {n: {x["clave"]: x for x in json.load(open(os.path.join(a.banco, "medidas", n + ".json"), encoding="utf-8"))["res"]} for n in a.nombres}
    com = set.intersection(*[set(x) for x in m.values()])
    base = m[a.nombres[0]]
    claves = [x["clave"] for x in elige(a, list(base.values())) if x["clave"] in com]
    cortes = [("TODO", lambda x: True)]
    for o in ("propia", "real", "sintetica"):
        for g in GRUPOS:
            cortes.append((f"{o} {g}", lambda x, o=o, g=g: x["origen"] == o and x["grupo"] == g and x["tipo"] in ("limpio", "fleurs", "mls", "propia")))
    cortes += [("con " + t, lambda x, t=t: x["tipo"] == t) for t in VARIANTES + ["sinvoz"]]
    for t, f in cortes:
        q = [c for c in claves if f(base[c])]
        if not q:
            continue
        print(f"\n-- {t}\n{CAB}")
        for n in a.nombres:
            r = [m[n][c] for c in q]
            e0 = [base[c]["camb"] + base[c]["omit"] + base[c]["inv"] for c in q]; e1 = [x["camb"] + x["omit"] + x["inv"] for x in r]
            dif = sum(1 for c in q if base[c]["hip"] != m[n][c]["hip"])
            print(linea(n, r) + (f"   mejor {sum(x < y for x, y in zip(e1, e0))}, peor {sum(x > y for x, y in zip(e1, e0))}, texto distinto {dif}" if n != a.nombres[0] else ""))


def cmd_fallos(a):
    r = elige(a, json.load(open(os.path.join(a.banco, "medidas", a.nombre + ".json"), encoding="utf-8"))["res"])
    r.sort(key=lambda x: -(x["camb"] + x["omit"] + x["inv"]) / max(1, x["pal"]))
    for x in r[:a.n]:
        print(f"{x['clave']} ({x['origen']}, {x['tipo']}, {x['voz']}, {x['dur']} s): {x['camb']} cambiadas, {x['omit']} omitidas, {x['inv']} inventadas de {x['pal']}; lp {x['t'].get('lp')}\n  dijo:  {x['ref']}\n  salio: {x['hip']} {' '.join(x['info'])}")


def main():
    ap = argparse.ArgumentParser(description="Banco de pruebas del dictado de SOMA")
    ap.add_argument("--banco", default=os.path.join(os.path.dirname(RAIZ), "banco_dictado"))
    ap.add_argument("--solo", default="", help="expresion regular sobre clave/grupo/origen/tipo")
    s = ap.add_subparsers(dest="c", required=True)
    p = s.add_parser("audios"); p.add_argument("--piper", required=True); p.set_defaults(f=cmd_audios)
    p = s.add_parser("reales"); p.add_argument("--mls"); p.add_argument("--fleurs"); p.add_argument("--n-fleurs", type=int, default=30); p.set_defaults(f=cmd_reales)
    p = s.add_parser("propias"); p.add_argument("--dir", required=True); p.set_defaults(f=cmd_propias)
    p = s.add_parser("mide"); p.add_argument("nombre"); p.add_argument("--op", default=""); p.add_argument("--modelo", default="ggml-small-q5_1.bin"); p.add_argument("--procesos", type=int, default=os.cpu_count() or 1)
    p.add_argument("--programa", default=os.path.join(RAIZ, "build", "x86_64", "voz_host")); p.set_defaults(f=cmd_mide)
    p = s.add_parser("compara"); p.add_argument("nombres", nargs="+"); p.set_defaults(f=cmd_compara)
    p = s.add_parser("fallos"); p.add_argument("nombre"); p.add_argument("-n", type=int, default=20); p.set_defaults(f=cmd_fallos)
    a = ap.parse_args(); a.banco = os.path.abspath(a.banco)
    a.f(a)


if __name__ == "__main__":
    main()
