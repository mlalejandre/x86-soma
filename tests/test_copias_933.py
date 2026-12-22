#!/usr/bin/env python3
# SOMA_933_COPIAS_QUIETAS: tools/github_check.py compila cada compilador en una copia del arbol (/tmp/soma-ghc/<nombre>) que se
# pone al dia con sincroniza(). Un archivo con el mismo contenido y otra fecha (un clon nuevo, un cambio de rama) no debe cambiar
# la fecha de la copia: si la cambiaba, quedaba mas nueva que sus objetos y make lo recompilaba todo.
# Se prueba en un repositorio git de usar y tirar: lo igual no se toca, lo cambiado se copia (y queda mas nuevo que su objeto),
# lo nuevo se copia y lo borrado se borra (sin tocar build/). Y todos los pasos de make van con WERROR=1: el Makefile
# reescribe build/<arch>/.cflags al leerse, y un paso sin WERROR=1 hacia que el siguiente recompilara todo.
import importlib.util, os, subprocess, sys, tempfile, time

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0
def ck(c, m):
    global ok, fallos
    if c: ok += 1
    else: fallos += 1; print("FALLO: " + m)

spec = importlib.util.spec_from_file_location("github_check", os.path.join(R, "tools", "github_check.py"))
gh = importlib.util.module_from_spec(spec); spec.loader.exec_module(gh)

with tempfile.TemporaryDirectory() as t:
    arbol, copia = os.path.join(t, "arbol"), os.path.join(t, "copia")
    os.makedirs(os.path.join(arbol, "src")); os.makedirs(copia)
    def esc(r, txt):
        with open(os.path.join(arbol, r), "w") as f: f.write(txt)
    esc("src/igual.c", "int a;\n"); esc("src/cambia.c", "int b;\n"); esc("src/sobra.c", "int c;\n")
    subprocess.run(["git", "init", "-q"], cwd=arbol, check=True)
    gh.RAIZ = arbol
    gh.sincroniza(copia)
    ck(open(os.path.join(copia, "src/igual.c")).read() == "int a;\n", "la primera vez se copia todo")
    os.makedirs(os.path.join(copia, "build")); open(os.path.join(copia, "build", "igual.o"), "w").write("o")
    viejo = time.time() - 3600
    for f in ("src/igual.c", "src/cambia.c"): os.utime(os.path.join(copia, f), (viejo, viejo))
    os.utime(os.path.join(copia, "build", "igual.o"), (viejo + 10, viejo + 10))   # el objeto, compilado despues de la copia
    # el arbol "se clona de nuevo": todo con fecha de ahora; uno cambia, otro se borra y llega uno nuevo
    ahora = time.time()
    esc("src/cambia.c", "int bb;\n"); os.remove(os.path.join(arbol, "src/sobra.c")); esc("src/nuevo.c", "int d;\n")
    for f in ("src/igual.c", "src/cambia.c", "src/nuevo.c"): os.utime(os.path.join(arbol, f), (ahora, ahora))
    gh.sincroniza(copia)
    m = os.stat(os.path.join(copia, "src/igual.c")).st_mtime
    ck(abs(m - viejo) < 2, "mismo contenido y otra fecha: la copia conserva su fecha (no queda mas nueva que su objeto)")
    ck(m < os.stat(os.path.join(copia, "build", "igual.o")).st_mtime, "make no lo recompilaria")
    ck(open(os.path.join(copia, "src/cambia.c")).read() == "int bb;\n", "lo cambiado se copia")
    ck(os.stat(os.path.join(copia, "src/cambia.c")).st_mtime > viejo + 10, "y queda mas nuevo que los objetos (se recompila)")
    ck(os.path.exists(os.path.join(copia, "src/nuevo.c")), "lo nuevo se copia")
    ck(not os.path.exists(os.path.join(copia, "src/sobra.c")), "lo borrado se borra")
    ck(os.path.exists(os.path.join(copia, "build", "igual.o")), "build/ de la copia no se toca")
    gh.sincroniza(copia)
    ck(abs(os.stat(os.path.join(copia, "src/igual.c")).st_mtime - viejo) < 2, "otra pasada: sigue igual")

src = open(os.path.join(R, "tools", "github_check.py")).read()
ck("os.utime(d, (so.st_atime, so.st_mtime))" not in src, "ya no se copia la fecha del arbol")
ck("SOMA_933_COPIAS_QUIETAS" in src, "marca del parche")
import re
pasos = re.findall(r'I\.paso\(comp, "[^"]*", f?"((?:\{mk\}|make) [^"]*)"', src)
ck(len(pasos) >= 6, "se encuentran los pasos con make (%d)" % len(pasos))
for c in pasos: ck("WERROR=1" in c, "todos con WERROR=1 (si no, cambia build/<arch>/.cflags y se recompila todo): " + c)

# las pruebas del anfitrion no tocan las opciones guardadas del nucleo (ni sus make de dentro), y ci-nucleo va entero con WERROR=1
mk = open(os.path.join(R, "Makefile")).read()
ck(re.search(r"^SOMA_SIN_NUCLEO := test test-rapido (?:comprueba )?ci$", mk, re.M), "test, test-rapido, comprueba y ci: solo pruebas del anfitrion")   # SOMA_956
ck("ifeq ($(MAKELEVEL),0)" in mk and "export SOMA_SOLO_ANFITRION := 1" in mk, "lo heredan los make de dentro (pruebas-lcm, pruebas-discos...)")
i_w = mk.find("ifeq ($(SOMA_SOLO_ANFITRION),)"); i_f = mk.find("$(file > $(BUILD)/.cflags,$(SOMA_KFLAGS))")
ck(0 < i_w < i_f, "las opciones solo se apuntan si no es solo del anfitrion")
cn = mk[mk.find("\nci-nucleo:"):]; cn = cn[:cn.find("\n\n")]
pasos_cn = [l for l in cn.splitlines() if "$(MAKE)" in l]
ck(len(pasos_cn) >= 8 and all("WERROR=1" in l for l in pasos_cn), "ci-nucleo: todos los pasos con WERROR=1 (%d)" % len(pasos_cn))
print("test_copias_933: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
