#!/usr/bin/env python3
"""SOMA_937_GITHUB_VERDE: lo que tenia en rojo las pruebas del anfitrion de GitHub no vuelve.
  - tools/pruebas_sintaxis.py encuentra las ordenes de compilacion de make test (mas de 300), con los comodines expandidos, y
    github_check.py la pasa con gcc 15;
  - una llamada sin declarar en un .c que una prueba incluye se detecta (lo que gcc 15 no perdona aunque la prueba use -w);
  - test_ayuda_maquina_294 declara fb_damage (gui_ayuda.c la llama);
  - test_arc_460 pide a 7z una clave ASCII siempre y la de la "n" con tilde en UTF-8 (solo el Mac puede quedarse en aviso);
  - test_stubs_fb_916 dice por que falla cuando no llega a sus minimos.
    python3 tests/test_github_verde_937.py"""
import os, subprocess, sys, tempfile

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
fallos = n = 0


def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)


def lee(p):
    return open(os.path.join(RAIZ, p), encoding="utf-8").read()


import pruebas_sintaxis as ps                              # noqa: E402
lista = ps.ordenes()
ck(len(lista) >= 300, "pruebas_sintaxis encuentra las ordenes de make test (%d)" % len(lista))
ck(not any("*" in x for b in lista for x in b), "los comodines (src/apps/web_js_*.c) se expanden")
ck(any("tests/test_ayuda_maquina_294.c" in b for b in lista), "la prueba de la ayuda esta en la lista")
ck(all(any(x.endswith(".c") for x in b) for b in lista), "cada orden compila al menos un .c")
ck(not any("-o" in b for b in lista), "sin -o: solo se compila hasta los errores")
gh = lee("tools/github_check.py")
ck("tools/pruebas_sintaxis.py" in gh and 'comp == "gcc15"' in gh, "github_check pasa pruebas_sintaxis con gcc 15")

# lo que detecta: con -std=gnu11 -w, gcc 13 solo avisa de una llamada sin declarar y gcc 15 da error. Aqui se fuerza el error
# con -Werror=implicit-function-declaration para que la prueba no dependa del gcc que haya.
d = tempfile.mkdtemp(prefix="g937_")
with open(os.path.join(d, "a.c"), "w") as f:
    f.write("int main(void) { return sin_declarar(1); }\n")
r = subprocess.run(["cc", "-std=gnu11", "-fsyntax-only", "-Werror=implicit-function-declaration", os.path.join(d, "a.c")],
                   capture_output=True, text=True)
ck(r.returncode != 0 and "implicit" in r.stderr, "una llamada sin declarar es un error como en gcc 15")

t294 = lee("tests/test_ayuda_maquina_294.c")
ck("void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h);" in t294, "test_ayuda_maquina_294 declara fb_damage")
ck(t294.index("void fb_damage(") < t294.index('#include "../src/ui/gui_ayuda.c"'), "y lo hace antes de incluir gui_ayuda.c")

a460 = lee("tests/test_arc_460.py")
ck('"-pClave n 123"' in a460 and "7z prueba nuestro AES (clave ASCII)" in a460, "7z prueba siempre una clave ASCII")
ck("C.UTF-8" in a460 and "en_US.UTF-8" in a460, "la clave con tilde va a 7z en un entorno UTF-8")
ck('sys.platform == "darwin"' in a460.split("clave ASCII")[1], "solo el Mac puede dejar la clave con tilde en aviso")

r = subprocess.run([sys.executable, os.path.join(RAIZ, "tests", "test_stubs_fb_916.py")], capture_output=True, text=True)
ck(r.returncode == 0, "test_stubs_fb_916 pasa: " + r.stdout[-300:])
s916 = lee("tests/test_stubs_fb_916.py")
ck("minimo 28" in s916 and "minimo 8" in s916, "test_stubs_fb_916 dice que minimo no alcanza")
ck("sys.exit(1 if fallos else 0)" in s916, "y solo sale con error si ha contado un fallo")

print("test_github_verde_937: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
