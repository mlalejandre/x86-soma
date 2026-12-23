#!/usr/bin/env python3
"""SOMA_946_COMPRUEBA_CAMBIOS: tools/prueba_cambios.py elige las pruebas que un cambio puede romper (casos conocidos del arbol) y
`make comprueba` la usa. Sobre todo, que no se deje ninguna: por sus ordenes, por #include a traves de otros y por el nombre."""
import sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / "tools"))
import prueba_cambios as c
fallos = n = 0
def ck(x, m):
    global fallos, n
    n += 1
    if not x: fallos += 1; print("  FALLO: " + m)
# grupos de mentira con archivos de verdad
fop = ["cc -Isrc/apps tests/test_fop_762.c src/apps/fop.c -o build/tests/test_fop_762 && ./build/tests/test_fop_762"]
hz = ["cc tests/test_barra_escondida_938.c -o build/tests/t && ./build/tests/t"]
py = ["python3 tests/test_dock_772.py"]
vmm = ["cc -DVMM_HOST_TEST tests/test_vmm.c src/arch/x86_64/vmm.c -o build/tests/test_vmm"]
com = ["cc src/apps/fo*.c -o build/tests/x"]
arb = ["python3 tests/test_srcfs_pack.py"]
todos = [fop, hz, py, vmm, com, arb]
def el(*a, **k): return [g for g, _ in c.elige(todos, list(a), **k)]
ck(el("src/apps/fop.c") == [fop, com], "por la ruta de la orden y por un comodin")
ck(fop in el("src/apps/fop.h"), "por un #include")
ck(hz in el("src/ui/horizonte_geom.h"), "por un #include con ruta relativa")
ck(vmm in el("src/arch/x86_64/kpti.h"), "por un #include de la fuente que se compila")
ck(py in el("src/ui/gui_dock.c"), "una prueba de Python que lee la fuente (el fallo real del 945)")
ck(el("README.md") == [], "la documentacion suelta no elige nada")
ck(arb not in el("src/apps/fop.c"), "las que recorren el arbol, no")
ck(arb in el("src/apps/fop.c", recorren=True), "y si se piden, si")
ck(el("tests/test_vmm.c") == [vmm], "la propia prueba")
ck(c.motivo(["python3 tests/test_vmm.py"], ["Makefile"], ["tests/test_vmm"]) == "Makefile", "una linea nueva del Makefile elige su prueba")
js = ["make --no-print-directory pruebas-js"]; fz = ["make --no-print-directory fuzz-js FUZZ_ITERS=400"]                 # SOMA_1020
ck([g for g, _ in c.elige([js, fz, py], ["src/apps/web_js_dom.c"])] == [js, fz], "por lo que ejecuta un `make objetivo`")
mk = (R / "Makefile").read_text(encoding="utf-8")
ck(c.motivo(["python3 tests/test_copias_933.py"], ["Makefile"], [c.SUELTO]) == "Makefile", "una linea suelta del Makefile elige las pruebas que lo leen (956)")
ck(c.motivo(["python3 tests/test_copias_933.py"], ["Makefile"], ["tests/test_otra"]) is None, "y una receta de prueba nueva, no")
ck("--cambios $(DESDE)" in mk and "env -u SOMA_SOLO_ANFITRION $(MAKE) ARCH=x86_64 WERROR=1" in mk, "make comprueba: compila y pasa las elegidas")
ck("prueba_cambios.elige(" in (R / "tools/pruebas_rapidas.py").read_text(encoding="utf-8"), "pruebas_rapidas --cambios")
print(f"test_comprueba_cambios_946: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
