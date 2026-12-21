#!/usr/bin/env python3
# SOMA_936_CACHE_ATOMICA: tools/cc_cache.py (la cache de compilacion de make test-rapido) no puede guardar ni servir un ejecutable
# vacio. Las cuatro pruebas de video hacen el mismo build/tests/vplay252/vplay_host; en paralelo, una copiaba a la cache el archivo
# que la otra acababa de vaciar al enlazar, y ese vacio se servia desde entonces ("Exec format error" en cada ejecucion).
# Aqui, en un directorio de usar y tirar: compilar, una entrada vacia de la cache (la de antes) que no se sirve, y varias
# compilaciones a la vez de la misma salida que dejan un ejecutable entero y ningun temporal.
import os, subprocess, sys, tempfile, glob, shutil

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC_CACHE = os.path.join(R, "tools", "cc_cache.py")
ok = fallos = 0
def ck(c, m):
    global ok, fallos
    if c: ok += 1
    else: fallos += 1; print("FALLO: " + m)

cc = shutil.which(os.environ.get("HOST_CC", "cc")) or shutil.which("gcc")
if not cc:
    print("test_cc_atomica_936: sin compilador, nada que probar"); sys.exit(0)
src = open(CC_CACHE).read()
ck("SOMA_936_CACHE_ATOMICA" in src, "marca del parche")

with tempfile.TemporaryDirectory() as d:
    os.makedirs(os.path.join(d, "build", "tests"))
    with open(os.path.join(d, "hola.c"), "w") as f: f.write('#include <stdio.h>\n#include "hola.h"\nint main(void) { printf("%d\\n", HOLA); return 0; }\n')
    with open(os.path.join(d, "hola.h"), "w") as f: f.write("#define HOLA 936\n")
    env = dict(os.environ, SOMA_CC_NOMBRE=os.path.basename(cc), PATH=os.path.dirname(cc) + os.pathsep + os.environ.get("PATH", ""))
    out = os.path.join("build", "tests", "hola")
    orden = [sys.executable, CC_CACHE, "-O1", "hola.c", "-o", out]
    def compila():
        return subprocess.run(orden, cwd=d, env=env).returncode
    def corre():
        try: return subprocess.run([os.path.join(d, out)], capture_output=True, text=True, timeout=20).stdout.strip()
        except OSError: return "no arranca"
    ck(compila() == 0 and corre() == "936", "compila y funciona")
    bins = glob.glob(os.path.join(d, "build", "tests", ".cc_cache", "*.bin"))
    ck(len(bins) == 1 and os.path.getsize(bins[0]) > 0, "se guarda en la cache, entero")
    # la de antes: una entrada vacia en la cache
    if bins:
        open(bins[0], "wb").close()
        os.remove(os.path.join(d, out))
        ck(compila() == 0 and corre() == "936", "una entrada vacia no se sirve: se compila otra vez")
        ck(os.path.getsize(bins[0]) > 0, "y la entrada vuelve a estar entera")
        ck(compila() == 0 and corre() == "936", "y luego se sirve bien")
    # varias a la vez, a la misma salida (con la cache vacia, como al tocar una cabecera)
    shutil.rmtree(os.path.join(d, "build", "tests", ".cc_cache"))
    with open(os.path.join(d, "hola.h"), "w") as f: f.write("#define HOLA 1936\n")
    ps = [subprocess.Popen(orden, cwd=d, env=env) for _ in range(6)]
    rcs = [p.wait() for p in ps]
    ck(all(r == 0 for r in rcs), "las seis compilaciones a la vez acaban bien")
    ck(os.path.getsize(os.path.join(d, out)) > 0 and corre() == "1936", "queda un ejecutable entero y nuevo")
    ck(not glob.glob(os.path.join(d, out) + ".cc.*"), "ningun temporal suelto")
    bins = glob.glob(os.path.join(d, "build", "tests", ".cc_cache", "*.bin"))
    ck(bins and all(os.path.getsize(b) > 0 for b in bins), "ninguna entrada vacia en la cache")
    # un error de compilacion no deja nada
    with open(os.path.join(d, "hola.h"), "w") as f: f.write("#define HOLA (\n")
    ck(compila() != 0, "un error se sigue viendo")
    ck(not glob.glob(os.path.join(d, out) + ".cc.*"), "y no deja temporales")

print("test_cc_atomica_936: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
