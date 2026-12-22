#!/usr/bin/env python3
"""SOMA_939_CI_RAPIDA: GitHub pasa las pruebas del anfitrion en paralelo (make ci-rapido) y dice que falla.
  - ci.yml: el trabajo de las pruebas (y el aviso) pasan make ci-rapido; el Makefile lo define con STRICT=1, la auditoria y, si la
    herramienta no puede ir (salida 3), make ci en serie;
  - pruebas_rapidas lee la misma receta que make test STRICT=1 (las mismas pruebas, ninguna de menos);
  - la primera linea mala de un registro: la del fallo, no la orden del compilador con -Werror;
  - una excepcion de la herramienta sale con 3 (no es una prueba que falla); y una prueba que falla de verdad da la anotacion.
    python3 tests/test_ci_rapida_939.py"""
import io, os, re, subprocess, sys, contextlib

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import pruebas_rapidas as pr

fallos = n = 0
def ck(c, d):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("  FALLO", d)

y = open(os.path.join(RAIZ, ".github", "workflows", "ci.yml"), encoding="utf-8").read()
host = y.split("\n  host-tests:", 1)[1].split("\n  kernel-boot:", 1)[0]
aviso = y.split("\n  aviso-compilador-nuevo:", 1)[1]
ck(re.search(r"(?m)^\s+run: make ci-rapido\s*$", host), "las pruebas del anfitrion pasan make ci-rapido")
ck(re.search(r"(?m)^\s+run: make ci-rapido\b", aviso), "el aviso del compilador nuevo tambien")
ck("run: make ci\n" not in host, "ya no make ci en serie en el trabajo de las pruebas")
mk = open(os.path.join(RAIZ, "Makefile"), encoding="utf-8").read()
regla = mk.split("\nci-rapido:\n", 1)[1].split("\n.PHONY: ci-rapido", 1)[0] if "\nci-rapido:\n" in mk else ""
ck("tools/pruebas_rapidas.py STRICT=1" in regla, "ci-rapido: pruebas_rapidas con STRICT=1")
ck("tools/audit.py --strict" in regla, "ci-rapido: y la auditoria")
ck("-ge 3" in regla and "$(MAKE) ci" in regla, "ci-rapido: si la herramienta no puede ir, make ci en serie")

# las mismas pruebas que make test STRICT=1
pr.VARS[:] = ["STRICT=1"]
lineas = pr.receta()
crudo = subprocess.run(["make", "-n", "test", "STRICT=1", "MAKE=true"], cwd=RAIZ, capture_output=True, text=True).stdout
pr_n = sum(l.count("[prueba]") for l in lineas)
mk_n = crudo.count("[prueba]")
ck(pr_n == mk_n and mk_n > 300, "las mismas pruebas que make test (%d y %d)" % (pr_n, mk_n))
ck(any("-Werror" in l and "tests/test_hz_geom_471.c" in l for l in lineas), "con STRICT=1 las pruebas compilan con -Werror")

# la primera linea mala
reg = ["$ cc -std=gnu11 -Werror tests/a.c -o build/tests/a", "cc -Wall -Werror -c x.c", "test_a: 10 comprobaciones",
       "  FALLO: la ventana no vuelve", "test_a: 11 comprobaciones, 1 fallos"]
ck(pr.primera_linea_mala(reg) == "FALLO: la ventana no vuelve", "la primera linea mala es la del fallo: %r" % pr.primera_linea_mala(reg))
ck(pr.primera_linea_mala(["tests/b.c:3:5: error: implicit declaration of function 'f'"]).startswith("tests/b.c:3:5: error"), "un error del compilador")
ck(pr.primera_linea_mala(["==123==ERROR: AddressSanitizer: heap-buffer-overflow"]).startswith("==123==ERROR"), "ASan")
ck(pr.primera_linea_mala(["todo bien", "fin"]) == "fin", "sin linea mala: la ultima")
ck(pr.primera_linea_mala([]) == "sin salida", "sin salida")

# una excepcion de la herramienta: 3
orig = pr.main
pr.main = lambda: (_ for _ in ()).throw(RuntimeError("prueba"))
buf = io.StringIO()
with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(io.StringIO()):
    r = pr.principal()
pr.main = orig
ck(r == 3 and "sale con 3" in buf.getvalue(), "una excepcion de la herramienta sale con 3")

# SOMA_958_CI_MAKE: cada $(MAKE) de la receta conserva su objetivo y sus variables (uno sin objetivo compilaba el nucleo y la ISO en GitHub),
# y en un Mac sin compilador cruzado el Makefile deja pasar ci-rapido y test-rapido
pr.VARS = ["STRICT=1"]
ck(pr.orden_make("true --no-print-directory fuzz-archivos FUZZ_DISCOS=1500   # nota") == "make --no-print-directory fuzz-archivos FUZZ_DISCOS=1500 STRICT=1", "un $(MAKE) con opciones delante")
ck(pr.orden_make("true pruebas-lcm") == "make pruebas-lcm STRICT=1", "y uno sencillo")
try: pr.orden_make("true --no-print-directory X=1"); ck(False, "un $(MAKE) sin objetivo se rechaza")
except SystemExit as e: ck(e.code == 3, "un $(MAKE) sin objetivo se rechaza (salida 3)")
pr.VARS = []
mks = [l for l in pr.receta() if l.startswith("make ")]
ck(len(mks) >= 7 and all(any(not q.startswith("-") and "=" not in q for q in l.split()[1:]) for l in mks), "todos los make de la receta llevan objetivo: %s" % mks)
mkf = open(os.path.join(RAIZ, "Makefile"), encoding="utf-8").read()
guarda = [l for l in mkf.split("\n") if l.startswith("ifneq ($(filter-out clean test ")][0].split(",")[0].split()
ck("ci-rapido" in guarda and "test-rapido" in guarda, "el Mac sin compilador cruzado deja pasar ci-rapido y test-rapido")
for obj in ["fuzz-archivos"] + [l.split()[-1] for l in mks if l.split()[-1].startswith("pruebas-")]:
    ck(obj in guarda or any(g.endswith("%") and obj.startswith(g[:-1]) for g in guarda), "y lo que llama por dentro: " + obj)

# de punta a punta, con una prueba que falla de verdad: el final de su registro y la anotacion de GitHub
d = os.path.join(RAIZ, "build", "tests", "ci939")
os.makedirs(d, exist_ok=True)
mkf = os.path.join(d, "Makefile")
with open(mkf, "w") as f:
    f.write("test:\n\t@echo \"[prueba] buena\"; echo bien\n\t@echo \"[prueba] mala\"; echo \"  FALLO: siempre falla\"; false\n")
env = dict(os.environ, GITHUB_ACTIONS="true")
codigo = ("import sys; sys.path.insert(0, %r); import pruebas_rapidas as pr; pr.RAIZ = %r; sys.argv = ['x', '--sin-cache', '-j', '2']; "
          "sys.exit(pr.principal())") % (os.path.join(RAIZ, "tools"), d)
p = subprocess.run([sys.executable, "-c", codigo], cwd=d, capture_output=True, text=True, env=env)
ck(p.returncode == 1, "una prueba que falla de verdad: salida 1 (%d)" % p.returncode)
ck("::error title=prueba " in p.stdout and "FALLO: siempre falla" in p.stdout, "la anotacion de GitHub con su linea: %s" % p.stdout[-400:])
ck("final de su registro" in p.stdout, "y el final de su registro")
print("test_ci_rapida_939: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
