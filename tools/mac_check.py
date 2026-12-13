#!/usr/bin/env python3
"""SOMA_757_CI_MAC_ENLAZA: que la CI del Mac no vuelva a fallar por sorpresa.

    python3 tools/mac_check.py            # EN CADA PARCHE (lo llama github_check.py): la primera vez 20-40 min, luego 1-2
    python3 tools/mac_check.py --nativo   # en un Mac: lo mismo con el cc del equipo (lo llama publicar.py)

Saca de `make -n test STRICT=1` (como si fuera el Mac de GitHub: Darwin arm64) todas las ordenes del compilador de las pruebas
del anfitrion y las COMPILA Y ENLAZA para macOS (zig cc -target aarch64-macos; en un Mac, el cc de verdad). No ejecuta las pruebas.
Una orden que no valdria en el Mac cuenta como fallo salvo que su linea del Makefile la omita diciendolo ("SE OMITE").

Guarda lo ya comprobado en build/mac_check/ (por orden y por contenido de cada archivo que incluye): solo repite lo que cambia.
Salida: 0 = `mac_check: TODO BIEN`; 1 = hay ordenes que harian fallar la CI del Mac; 2 = no se ha podido comprobar (falta zig:
pip install ziglang). No cubre lo que compilan los guiones de Python de las pruebas: eso, `make comprueba-mac` (1 hora)."""
import argparse, hashlib, json, os, platform, shlex, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RAIZ / "tools" / "ci_mac"))
import zigmac

MARCA = "SOMA__CC__MARCA"
MARCAXX = "SOMA__CXX__MARCA"
CORTES = {";", "&&", "||", "|", "&", "(", ")", ";;", "|&"}
VERSION = "3"                                  # SOMA_758_MAC_NATIVO: lo guardado con el 757 en un Mac no vale (todo "falla")


def lineas_de_make(texto):
    """Las lineas de la receta, juntando las partidas con barra invertida."""
    out, acum = [], ""
    for l in texto.split("\n"):
        if l.endswith("\\"):
            acum += l[:-1] + " "
        else:
            out.append(acum + l); acum = ""
    if acum:
        out.append(acum)
    return out


def condicion(c):
    """El valor de una condicion de sh hecha solo de [ a = b ] unidos por || o por &&; None si no se sabe."""
    if "||" in c and "&&" in c:
        return None
    union = "||" if "||" in c else "&&"
    vals, parte = [], []
    for f in c + [union]:
        if f == union:
            if len(parte) == 5 and parte[0] == "[" and parte[4] == "]" and parte[2] in ("=", "!="):
                vals.append((parte[1] == parte[3]) == (parte[2] == "="))
            elif len(parte) == 4 and parte[0] == "[" and parte[3] == "]" and parte[1] in ("-n", "-z"):
                vals.append(bool(parte[2]) == (parte[1] == "-n"))
            else:
                return None
            parte = []
        elif f != ";":
            parte.append(f)
    return any(vals) if union == "||" else all(vals)


def sin_ramas_muertas(fichas):
    """Quita la rama `then` de los `if [ "arm64" = x86_64 ] ...; then` que en el Mac no se ejecuta (make ya ha puesto la maquina)."""
    out, i = [], 0
    while i < len(fichas):
        if fichas[i] == "if" and "then" in fichas[i + 1:]:
            j = fichas.index("then", i + 1)
            if condicion(fichas[i + 1:j]) is False:
                k, hondo = j + 1, 0
                while k < len(fichas):
                    if fichas[k] == "if":
                        hondo += 1
                    elif fichas[k] == "fi":
                        if hondo == 0:
                            break
                        hondo -= 1
                    elif fichas[k] in ("else", "elif") and hondo == 0:
                        break
                    k += 1
                out += fichas[i:j + 1]; i = k
                continue
        out.append(fichas[i]); i += 1
    return out


def ordenes_de(linea):
    """[(cxx, [args])] de cada llamada al compilador en una linea de receta (puede llevar if/then/else, &&, ;)."""
    if MARCA not in linea and MARCAXX not in linea:
        return []
    lex = shlex.shlex(linea, posix=True, punctuation_chars=True)
    lex.whitespace_split = True
    try:
        fichas = list(lex)
    except ValueError:
        return None
    fichas = sin_ramas_muertas(fichas)
    out, i = [], 0
    while i < len(fichas):
        if fichas[i] in (MARCA, MARCAXX):
            j = i + 1
            while j < len(fichas) and fichas[j] not in CORTES and fichas[j] not in ("then", "else", "fi", "do", "done"):
                j += 1
            # quitar redirecciones del tipo 2>/dev/null o >archivo (shlex las deja como ">" "archivo")
            limpio, salta = [], False
            for k, f in enumerate(fichas[i + 1:j]):
                if salta:
                    salta = False; continue
                if f in (">", ">>", "<", "2>", "2>>", ">&", "&>"):
                    salta = True
                    if limpio and limpio[-1] in ("1", "2"):
                        limpio.pop()
                    continue
                limpio.append(f)
            out.append((fichas[i] == MARCAXX, limpio))
            i = j
        else:
            i += 1
    return out


def saca_ordenes(make="make"):
    r = subprocess.run([make, "-n", "test", "STRICT=1", "HOST_CC=" + MARCA, "HOST_CXX=" + MARCAXX, "HOST_SO=Darwin",
                        "HOST_MACHINE=arm64", "HOST_REF="], cwd=RAIZ, capture_output=True, text=True)
    if r.returncode != 0 and MARCA not in r.stdout:
        print("mac_check: make -n test ha fallado:\n" + r.stderr[-1500:]); sys.exit(2)
    lista, raras = [], []
    for l in lineas_de_make(r.stdout):
        o = ordenes_de(l)
        if o is None:
            raras.append(l); continue
        tolera = "SE OMITE" in l
        for cxx, args in o:
            if zigmac.fuentes(args):
                lista.append({"cxx": cxx, "args": args, "tolera": tolera})
    return lista, raras


def guiones(make="make"):
    """--guiones: lo que compilan los guiones de las pruebas (HOST_CC=... python3 tests/x.py). Se ejecutan de verdad con el
    compilador espia (tools/ci_mac/maccc.py), que repite cada orden para macOS. Devuelve [(guion, orden, errores)] sin tolerar."""
    import re, tempfile
    r = subprocess.run([make, "-n", "test", "STRICT=1", "HOST_CC=" + MARCA, "HOST_CXX=" + MARCAXX, "HOST_SO=Darwin",
                        "HOST_MACHINE=arm64", "HOST_REF="], cwd=RAIZ, capture_output=True, text=True)
    espia = str(RAIZ / "tools" / "ci_mac" / "mac" / "cc")
    lineas = [l for l in lineas_de_make(r.stdout) if '"' + MARCA + '"' in l and not ordenes_de(l)]
    (RAIZ / "build" / "tests").mkdir(parents=True, exist_ok=True)
    claves = ("SE OMITE", "se omite", "HOST_REF", "HOST_MACHINE", "uname", "platform.", "sys.platform")
    malos, nbloques, vistos = [], 0, set()
    for n, l in enumerate(lineas, 1):
        guion = re.findall(r"tests/[\w/.-]+\.(?:py|sh)", l)
        quien = ", ".join(guion) or (re.search(r"fuzz-\w+", l) or re.search(r"\S+", l)).group(0)
        print(f"  [{n}/{len(lineas)}] {quien}", flush=True)
        log = tempfile.mktemp(prefix="soma_mac_guiones_", suffix=".txt")
        try:
            subprocess.run(l.replace(MARCA, espia), shell=True, cwd=RAIZ, env=dict(os.environ, SOMA_CI_MAC_LOG=log),
                           capture_output=True, timeout=3600)
        except subprocess.TimeoutExpired:
            pass
        try:
            bloques = open(log).read().split("=== ")[1:]
            os.unlink(log)
        except OSError:
            continue
        nbloques += len(bloques)
        # el guion (o su linea del Makefile) preve que en otra maquina no compile: en el Mac se omite diciendolo
        texto = l + " ".join(Path(RAIZ, g).read_text(errors="replace") for g in guion if Path(RAIZ, g).is_file())
        if any(c in texto for c in claves):
            continue
        for b in bloques:
            ls = b.split("\n")
            orden = ls[1][2:] if len(ls) > 1 else ""
            if orden in vistos or {"-ffreestanding", "-nostdlib"} & set(orden.split()):
                continue                                 # codigo para SOMA (no una prueba del anfitrion)
            vistos.add(orden)
            malos.append((quien, orden, [x for x in ls[2:] if x.strip() and "note:" not in x]))
    return len(lineas), nbloques, malos


def huella_archivo(p, memo={}):
    if p not in memo:
        try:
            memo[p] = hashlib.sha1(Path(RAIZ, p).read_bytes()).hexdigest()
        except OSError:
            memo[p] = "-"
    return memo[p]


def saca_deps(o):
    """Los archivos del repositorio de los que depende la orden (cc -MM: los .c y lo que incluyen). None si no se sabe."""
    args, salta = [], False
    for x in o["args"]:
        if salta:
            salta = False; continue
        if x in ("-o", "-MF", "-MT", "-MQ"):
            salta = True; continue
        if x == "-c" or x.startswith(("-Wl,", "-l", "-L", "-fsanitize", "-fno-sanitize", "-MD", "-MMD", "-W")):
            continue
        args.append(x)
    r = subprocess.run(["c++" if o["cxx"] else "cc", "-MM", "-w"] + args, cwd=RAIZ, capture_output=True, text=True)
    if r.returncode != 0:
        return None
    deps = set()
    for l in r.stdout.replace("\\\n", " ").split("\n"):
        for d in l.split(":", 1)[-1].split():
            d = os.path.normpath(os.path.join(RAIZ, d))
            if d.startswith(str(RAIZ) + os.sep):
                deps.add(os.path.relpath(d, RAIZ))
    return sorted(deps | set(zigmac.fuentes(o["args"])))


def comprueba(o, cache, nativo):
    clave = hashlib.sha1((VERSION + ("N" if nativo else "Z") + " ".join(o["args"]) + str(o["cxx"])).encode()).hexdigest()
    ant = cache.get(clave)
    if ant and ant["estado"] != "nose" and all(huella_archivo(d) == h for d, h in ant["deps"].items()):   # SOMA_758: lo no mirado, otra vez
        return clave, ant, True
    if nativo:
        estado, texto = nativa(o)
    else:
        estado, texto = zigmac.prueba(o["args"], o["cxx"], cwd=RAIZ)
    deps = saca_deps(o)
    huellas = {d: huella_archivo(d) for d in deps} if deps is not None else {"(sin dependencias: se repite siempre)": ""}
    res = {"estado": estado, "texto": texto, "deps": huellas}
    return clave, res, False


def nativa(o):
    """En un Mac: la orden tal cual con el cc del equipo, dejando la salida en una carpeta temporal propia.
    SOMA_758_MAC_NATIVO: en el 757 la salida iba a una carpeta fija de /tmp que nadie creaba en el Mac: fallaban todas."""
    import shutil, tempfile
    args, salta = [], False
    for a in o["args"]:
        if salta:
            salta = False; continue
        if a == "-o":
            salta = True; continue
        args.append(a)
    d = tempfile.mkdtemp(prefix="soma_mac_check_")
    try:
        r = subprocess.run(["c++" if o["cxx"] else "cc"] + args + ["-o", os.path.join(d, "salida")], cwd=RAIZ, capture_output=True, text=True)
    except OSError as e:                                     # no hay cc: no se ha podido mirar
        return "nose", str(e)
    finally:
        shutil.rmtree(d, ignore_errors=True)
    if r.returncode == 0:
        return "bien", ""
    if d in r.stderr:                                        # no pudo escribir su salida: la herramienta, no la prueba
        return "nose", r.stderr[-2000:]
    return "falla", "\n".join(l for l in r.stderr.splitlines() if l.strip())[:4000]


def sospechoso(fallos, ordenes):
    """SOMA_758_MAC_NATIVO: si falla casi todo a la vez, lo roto es la comprobacion (o el compilador del equipo), no las pruebas:
    se dice y se sale con 2 (no comprobado), sin bloquear la subida por algo que no es."""
    return fallos >= 20 and fallos * 2 >= ordenes


def nombre(o):
    f = zigmac.fuentes(o["args"])
    t = [x for x in f if x.startswith("tests/")]
    return (t or f or ["?"])[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nativo", action="store_true", help="usar el cc de este Mac en vez de zig")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--sin-cache", action="store_true")
    ap.add_argument("--solo", help="solo las ordenes que nombren este texto (p. ej. test_tcp_reap)")
    ap.add_argument("--lista", action="store_true", help="decir las ordenes y salir")
    ap.add_argument("--guiones", action="store_true", help="ademas, lo que compilan los guiones de Python de las pruebas (los ejecuta)")
    a = ap.parse_args()
    if a.nativo and platform.system() != "Darwin" and not os.environ.get("SOMA_MAC_CHECK_FORZAR"):
        print("mac_check: --nativo es para un Mac"); return 2
    if not a.nativo and not zigmac.hay_zig():
        print("mac_check: falta zig (pip install ziglang): NO SE HA COMPROBADO. Esto no es un aprobado."); return 2
    t0 = time.time()
    ordenes, raras = saca_ordenes()
    if a.solo:
        ordenes = [o for o in ordenes if a.solo in " ".join(o["args"])]
    if a.lista:
        for o in ordenes:
            print(("omite " if o["tolera"] else "exige ") + " ".join(o["args"])[:230])
        print(f"{len(ordenes)} ordenes; {len(raras)} lineas que no se entienden"); return 0
    if len(ordenes) < (1 if a.solo else 200):
        print(f"mac_check: solo {len(ordenes)} ordenes del compilador en make -n test: algo va mal, NO SE HA COMPROBADO"); return 2
    dcache = RAIZ / "build" / "mac_check"
    dcache.mkdir(parents=True, exist_ok=True)
    fcache = dcache / ("nativo.json" if a.nativo else "zig.json")
    cache = {}
    if fcache.is_file() and not a.sin_cache:
        try:
            cache = json.loads(fcache.read_text())
        except ValueError:
            cache = {}
    nuevo, fallos, omitidas, nose, hechas, de_cache = {}, [], 0, 0, 0, 0

    def uno(o):
        return o, comprueba(o, cache, a.nativo)
    with ThreadPoolExecutor(max_workers=max(1, a.j)) as ex:
        for o, (clave, res, estaba) in ex.map(uno, ordenes):
            nuevo[clave] = res; hechas += 1; de_cache += estaba
            if res["estado"] == "nose":
                nose += 1
            elif res["estado"] == "falla":
                if o["tolera"]:
                    omitidas += 1
                else:
                    fallos.append((o, res))
            if not estaba and hechas % 20 == 0:
                print(f"  [{hechas}/{len(ordenes)}] {time.time() - t0:.0f} s", flush=True)
                fcache.write_text(json.dumps({**cache, **nuevo}))
    if not a.solo:
        fcache.write_text(json.dumps(nuevo))
    else:
        fcache.write_text(json.dumps({**cache, **nuevo}))
    print(f"mac_check: {len(ordenes)} ordenes del compilador ({de_cache} ya comprobadas), {omitidas} que el Mac omite diciendolo, "
          f"{nose} sin mirar, {len(raras)} lineas raras; {time.time() - t0:.0f} s")
    for l in raras[:5]:
        print("  no se entiende: " + l[:160])
    if a.guiones and not a.nativo:
        ng, nb, malos = guiones()
        print(f"mac_check: {ng} guiones de pruebas ejecutados con el compilador espia; {nb} ordenes no valdrian en macOS, "
              f"{len(malos)} sin que el guion lo prevea")
        for quien, orden, errs in malos:
            fallos.append(({"args": shlex.split(orden), "cxx": False}, {"texto": f"(lo compila {quien})\n" + "\n".join(errs)}))
    if fallos and sospechoso(len(fallos), len(ordenes)):
        print(f"\nmac_check: fallan {len(fallos)} de {len(ordenes)} ordenes a la vez: eso no son las pruebas, es la comprobacion o el "
              "compilador de este equipo. NO SE HA COMPROBADO. El primer error:")
        for l in [x for x in fallos[0][1]["texto"].splitlines() if x.strip()][:8]:
            print("   " + l[:200])
        fcache.unlink(missing_ok=True)                        # que no se quede guardado
        return 2
    if fallos:
        print(f"\nHARIAN FALLAR LA CI DEL MAC: {len(fallos)}")
        for o, res in fallos:
            print(f"\n== {nombre(o)}\n   $ cc " + " ".join(o["args"])[:300])
            for l in [x for x in res["texto"].splitlines() if "note: referenced" not in x][:14]:
                print("   " + l[:200])
        print("\nArreglo: ver «Lo que rompe la CI de macOS» en CLAUDE.md (simbolos debiles sin definir: stub en la prueba o puntero a "
              "funcion; ensamblador ELF o x86: la prueba dentro de if ...; else ... SE OMITE).")
        return 1
    print("mac_check: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
