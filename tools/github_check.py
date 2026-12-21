#!/usr/bin/env python3
"""SOMA_645_GITHUB_ESTABLE: comprueba aqui, antes de subir, lo mismo que comprueba GitHub Actions (.github/workflows/ci.yml), y
ademas con los compiladores que GitHub usara despues. Asi un parche no llega a GitHub con errores.

    python3 tools/github_check.py            rapida: lo que mas se rompe al cambiar de compilador (10-20 min). En CADA parche.
    python3 tools/github_check.py --completo todo lo de GitHub, con su compilador y con gcc 15 (2-3 horas). ANTES DE PUBLICAR.
    opciones: --clang (make ci tambien con clang, lo mas parecido a macOS), --solo mac,sistema,gcc15,gcc12, --sin-copiar

SOMA_757_CI_MAC_ENLAZA: el primer paso ("mac") compila y enlaza todas las pruebas del anfitrion como en el Mac de GitHub
(tools/mac_check.py, con zig): lo que alli no compilaria o no enlazaria sale aqui, antes de subir.

Compiladores (los instala sin tocar el del sistema: sh tools/compiladores_github.sh):
    sistema  gcc 13 de Ubuntu 24.04 = el de las comprobaciones de GitHub que cuentan (ci.yml fija ubuntu-24.04)
    gcc15    gcc 15 + binutils 2.46 de Ubuntu 26.04 = la comprobacion «aviso» de GitHub (ubuntu-latest)
    gcc12    gcc 12 = el del contenedor Debian del Dockerfile (o el propio contenedor, si hay docker)
Cada uno compila en su propia copia del arbol (/tmp/soma-ghc/<nombre>), que se actualiza solo con lo que cambia: la segunda vez
compila solo lo necesario (SOMA_933: se compara el contenido, no la fecha: un clon nuevo o un cambio de rama no lo recompila
todo). El arbol de trabajo no se toca. Devuelve 0 solo si todo pasa; un compilador que falta NO cuenta como
pasado (se dice, y la salida es 2). Informe: build/github_check.txt."""
import argparse, filecmp, os, re, shutil, subprocess, sys, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COPIAS = os.environ.get("SOMA_GHC_DIR", "/tmp/soma-ghc")
CC_DIR = os.environ.get("SOMA_CC_DIR", "/opt/soma-cc")
# lo que en una salida de compilacion es un fallo aunque make siga (enlazador, ensamblador, lote_cc con -k)
MALO = re.compile(r"(error:|\bError( \d|:)|undefined reference|multiple definition|invade|ERROR al compilar|Assembler messages|"
                  r"cannot find|No rule to make target|Static_assert|static assertion failed)")
# las ordenes que make repite (llevan -Werror en las opciones, no son errores)
ECO = re.compile(r"^\s*(\S*/)?(\S+-)?(gcc|g\+\+|cc|c\+\+|clang|clang\+\+|ld|as)(-\d+)?\s+-")
JOBS = str(max(2, (os.cpu_count() or 2)))


def compiladores(solo):
    c = [("sistema", None)]
    for n in ("gcc15", "gcc12"):
        b = os.path.join(CC_DIR, n, "bin")
        if n == "gcc15" and not os.path.isdir(b) and os.path.isdir("/opt/g15/bin"):
            b = "/opt/g15/bin"
        c.append((n, b if os.path.isfile(os.path.join(b, "gcc")) else ""))
    return [x for x in c if not solo or x[0] in solo]


def sincroniza(dest):
    """copia el arbol (lo que sigue git: versionado y nuevo no ignorado) en dest, solo lo que cambia; borra lo que ya no esta"""
    l = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=RAIZ, capture_output=True, check=True).stdout
    archivos = [f for f in l.decode().split("\0") if f and os.path.isfile(os.path.join(RAIZ, f))]
    vistos = set()
    for f in archivos:
        o, d = os.path.join(RAIZ, f), os.path.join(dest, f)
        vistos.add(os.path.normpath(d))
        so = os.stat(o)
        try:
            sd = os.stat(d)
            if sd.st_size == so.st_size and int(sd.st_mtime) == int(so.st_mtime):
                continue
            if sd.st_size == so.st_size and filecmp.cmp(o, d, shallow=False):   # lo mismo: solo la fecha
                # SOMA_933_COPIAS_QUIETAS: la fecha de la copia NO se cambia. Antes se le ponia la del arbol: tras clonar, cambiar
                # de rama o deshacer un rebase todo el arbol tiene fecha nueva, la copia quedaba mas nueva que sus objetos y make
                # recompilaba entero cada compilador (~6,5 min cada uno) sin que hubiera cambiado nada. El objeto se hizo con este
                # mismo contenido: dejar la fecha vieja es correcto (y la proxima vez se vuelve a comparar el contenido).
                continue
        except FileNotFoundError:
            pass
        os.makedirs(os.path.dirname(d), exist_ok=True)
        # SOMA_774: con la fecha de ahora, no la del original. Con copy2, un archivo que vuelve a una version anterior (otra copia del
        # arbol, otro parche) quedaba mas viejo que su .o y make no lo recompilaba: "undefined reference" a algo que si estaba.
        shutil.copyfile(o, d)
        shutil.copymode(o, d)
    for base, dirs, fs in os.walk(dest):
        dirs[:] = [x for x in dirs if not (base == dest and x == "build")]
        for f in fs:
            p = os.path.normpath(os.path.join(base, f))
            if p not in vistos:
                os.remove(p)


class Informe:
    def __init__(self):
        self.filas, self.t0 = [], time.time()
        os.makedirs(os.path.join(RAIZ, "build"), exist_ok=True)
        self.f = open(os.path.join(RAIZ, "build", "github_check.txt"), "w")

    def paso(self, comp, nombre, cmd, cwd, path=None, tiempo=None, escanear=True):
        env = dict(os.environ)
        if path:
            env["PATH"] = path + ":" + env["PATH"]
            rt = [os.path.join(os.path.dirname(path), "raiz/usr/lib/x86_64-linux-gnu")]
            env["LD_LIBRARY_PATH"] = ":".join([x for x in rt if os.path.isdir(x)] + ([env["LD_LIBRARY_PATH"]] if env.get("LD_LIBRARY_PATH") else []))
        t = time.time()
        print(f"[{comp}] {nombre} ...", flush=True)
        try:
            r = subprocess.run(cmd, cwd=cwd, env=env, shell=True, capture_output=True, text=True, errors="replace", timeout=tiempo)
            sal, rc = r.stdout + r.stderr, r.returncode
        except subprocess.TimeoutExpired as e:
            sal, rc = (e.stdout or "") if isinstance(e.stdout, str) else "", -1
        malas = [l for l in sal.splitlines() if escanear and MALO.search(l) and not ECO.match(l) and not re.search(r"^\s+ok\s|0 errores|sin errores", l)]
        bien = rc == 0 and not malas
        seg = int(time.time() - t)
        self.filas.append((comp, nombre, "bien" if bien else "FALLA", seg))
        self.f.write(f"==== [{comp}] {nombre}: {'bien' if bien else 'FALLA'} ({seg} s, salida {rc})\n$ {cmd}\n")
        if not bien:
            self.f.write("\n".join(malas[:40] or sal.splitlines()[-40:]) + "\n")
        self.f.flush()
        print(f"[{comp}] {nombre}: {'bien' if bien else 'FALLA'} ({seg} s)" + ("" if bien else "  -> " + (malas[0] if malas else sal.strip().splitlines()[-1] if sal.strip() else f"salida {rc}")[:160]), flush=True)
        return bien

    def falta(self, comp, motivo):
        self.filas.append((comp, "compilador", "FALTA", 0))
        self.f.write(f"==== [{comp}] FALTA: {motivo}\n")
        print(f"[{comp}] FALTA: {motivo}", flush=True)

    def cierra(self):
        print("\n== github_check: resumen")
        for c, n, e, s in self.filas:
            print(f"  {e:6} [{c}] {n} ({s} s)")
        fallos = sum(1 for x in self.filas if x[2] == "FALLA")
        faltas = sum(1 for x in self.filas if x[2] == "FALTA")
        msg = ("TODO BIEN: GitHub no deberia dar errores" if not fallos and not faltas else
               f"{fallos} FALLOS" if fallos else f"incompleto: faltan {faltas} compiladores (sh tools/prepara_sesion.sh)")
        print(f"github_check: {msg} ({int(time.time() - self.t0) // 60} min). Detalle: build/github_check.txt")
        self.f.write(msg + "\n"); self.f.close()
        return 1 if fallos else (2 if faltas else 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--completo", action="store_true"); ap.add_argument("--clang", action="store_true")
    ap.add_argument("--solo", default=""); ap.add_argument("--sin-copiar", action="store_true", help="usa las copias como estan")
    a = ap.parse_args()
    I = Informe()
    # SOMA_757_CI_MAC_ENLAZA: lo primero, las pruebas del anfitrion compiladas Y ENLAZADAS como en el Mac de GitHub (zig cc para
    # aarch64-macos). Es rapido (solo repite lo que cambia) y es donde mas se ha roto GitHub. Sin zig no hay aprobado (salida 2).
    if not a.solo or "mac" in a.solo.split(","):
        if subprocess.run([sys.executable, "-c", "import ziglang"], capture_output=True).returncode != 0:
            I.falta("mac", "falta zig para comprobar las pruebas como en macOS: pip install ziglang (o sh tools/prepara_sesion.sh)")
        else:
            I.paso("mac", "pruebas del anfitrion compiladas y enlazadas para macOS (tools/mac_check.py)",
                   f"{sys.executable} tools/mac_check.py" + (" --guiones" if a.completo else ""), RAIZ, tiempo=3 * 3600, escanear=False)
    for comp, path in compiladores([x for x in a.solo.split(",") if x]):
        if path == "":
            I.falta(comp, f"no esta en {CC_DIR}/{comp}/bin"); continue
        d = os.path.join(COPIAS, comp)
        if not a.sin_copiar:
            os.makedirs(d, exist_ok=True); sincroniza(d)
        mk = f"make -k -j{JOBS}"
        if comp == "gcc12":                                   # el contenedor Debian solo compila x86_64
            if shutil.which("docker") and subprocess.run("docker info", shell=True, capture_output=True).returncode == 0:
                I.paso("docker", "contenedor del Dockerfile: make ARCH=x86_64 WERROR=1",
                       f'docker build -q --platform linux/amd64 -t soma-toolchain . && docker run --rm --platform linux/amd64 -u "$(id -u):$(id -g)" -v "$PWD:/soma" -w /soma soma-toolchain {mk} ARCH=x86_64 WERROR=1', d)
            else:
                I.paso(comp, "x86_64 WERROR=1 (como el contenedor Debian)", f"{mk} ARCH=x86_64 WERROR=1", d, path)
            continue
        # SOMA_933_COPIAS_QUIETAS: todos los pasos con WERROR=1. El Makefile reescribe build/<arch>/.cflags al leerse, sea cual sea
        # el objetivo; size-check y boot-smoke sin WERROR=1 lo cambiaban y la vez siguiente cada compilador recompilaba x86_64 y
        # aarch64 enteros (unos 26 de los ~40 min).
        if comp == "gcc15":                                   # SOMA_937_GITHUB_VERDE: lo que gcc 15 no perdona en las pruebas (< 1 min)
            I.paso(comp, "pruebas del anfitrion compiladas con gcc 15 (tools/pruebas_sintaxis.py)",
                   f"{sys.executable} tools/pruebas_sintaxis.py", d, path, 1800, escanear=False)
        okx = I.paso(comp, "x86_64 WERROR=1", f"{mk} ARCH=x86_64 WERROR=1", d, path)
        oka = I.paso(comp, "aarch64 WERROR=1", f"{mk} ARCH=aarch64 WERROR=1", d, path)
        if okx:
            I.paso(comp, "size-check (falla desde el 90 %)", "make ARCH=x86_64 WERROR=1 size-check SIZE_FALLAR=90", d, path, escanear=False)
            I.paso(comp, "boot-smoke x86_64", "make ARCH=x86_64 WERROR=1 boot-smoke BOOT_MAX_S=30", d, path, 600, escanear=False)
        if oka:
            I.paso(comp, "boot-smoke aarch64", "make ARCH=aarch64 WERROR=1 boot-smoke BOOT_MAX_S=30", d, path, 600, escanear=False)
        if not a.completo:
            continue
        I.paso(comp, "make ci (pruebas con ASan/UBSan, -Werror, auditoria)", "make ci WERROR=1", d, path, 4 * 3600, escanear=False)
        if comp == "sistema":                                 # las pruebas en QEMU de GitHub, con la imagen del compilador de GitHub
            if oka:
                I.paso(comp, "prueba_aarch64 (ordenes por la consola serie)", "python3 tools/prueba_aarch64.py --sin-compilar", d, path, 1800, escanear=False)
            if okx:
                for t in ("cpu-matrix", "sbx-check", "sbx-check-np", "idle-check",   # SOMA_880_CI_NUCLEOS: sbx-check-np
                           "fault-check", "soak-check"):
                    I.paso(comp, t, f"make ARCH=x86_64 {t}", d, path, 3600, escanear=False)
            if a.clang:
                I.paso("clang", "make ci con clang (lo mas parecido a macOS)", "make ci WERROR=1 HOST_CC=clang HOST_CXX=clang++", d, None, 4 * 3600, escanear=False)
    return I.cierra()


if __name__ == "__main__":
    sys.exit(main())
