#!/usr/bin/env python3
"""SOMA_645_GITHUB_ESTABLE: .github/workflows/ci.yml usa maquinas fijas en todo lo que cuenta (solo el aviso sigue a la mas nueva,
y no bloquea), y el detector de fallos de tools/github_check.py distingue un error de verdad de una orden con -Werror.
Sin dependencias (sin PyYAML: en macOS no esta)."""
import os, re, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import github_check as g

fallos = n = 0
def ck(c, d):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("  FALLO", d)

y = open(os.path.join(RAIZ, ".github", "workflows", "ci.yml"), encoding="utf-8").read()
trabajos = re.split(r"(?m)^  (?=[a-z][a-z0-9-]*:\s*$)", y.split("\njobs:\n", 1)[1])[1:]
nombres = [t.split(":", 1)[0] for t in trabajos]
ck({"host-tests", "kernel-boot", "docker-build", "aviso-compilador-nuevo"} <= set(nombres), "trabajos esperados: %s" % nombres)
for t in trabajos:
    nom = t.split(":", 1)[0]
    latest = re.search(r"(ubuntu|macos|windows)-latest", t)
    aviso = re.search(r"(?m)^    continue-on-error:\s*true\s*$", t)
    if nom == "aviso-compilador-nuevo":
        ck(latest and aviso, "el aviso sigue a la maquina mas nueva y no bloquea")
    else:
        ck(not latest, "%s usa una maquina fija (no *-latest)" % nom)
        ck(not aviso, "%s cuenta (sin continue-on-error)" % nom)
ck("ubuntu-24.04" in y and "macos-26" in y, "maquinas fijas: ubuntu-24.04 y macos-26")
for l in y.splitlines():                                   # SOMA_298_CI: un name con «: » sin comillas rompe el YAML
    m = re.match(r"^\s*(- )?name:\s*(.*)$", l)
    if m and ": " in m.group(2) and m.group(2)[:1] not in "'\"":
        ck(0, "name con ': ' sin comillas: " + l.strip())

def malo(l):
    return bool(g.MALO.search(l) and not g.ECO.match(l) and not re.search(r"^\s+ok\s|0 errores|sin errores", l))
for l in ["src/apps/red.c:27:112: error: writing 1 byte into a region of size 0 [-Werror=stringop-overflow=]",
          "/usr/bin/ld: x.o: undefined reference to `f'", "ld: build/a.o: multiple definition of `g'", "[lote] ERROR al compilar a.c",
          "/tmp/cc1.s:12: Error: unknown pseudo-op: `.base64'", "make: *** [Makefile:1: a.o] Error 1",
          "x.c:3: error: static assertion failed: \"una categoria\""]:
    ck(malo(l), "detecta: " + l[:60])
for l in ["gcc -DPLATFORM_x -O2 -Wall -Werror -c src/a.c -o a.o", "aarch64-linux-gnu-gcc -Werror -c x.c", "g++-15 -Werror -c a.cpp",
          "  ok    error de compilacion: archivo:linea: error: y sin ejecutable", "test_x: 20 comprobaciones, 0 errores"]:
    ck(not malo(l), "no confunde: " + l[:60])
print("test_github_ci_645: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
