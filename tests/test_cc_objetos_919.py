#!/usr/bin/env python3
"""SOMA_919_OBJETOS: tools/cc_cache.py compila cada fuente a su objeto y lo comparte entre pruebas.
En una carpeta de prueba (con su build/tests): un programa de dos fuentes y una cabecera.
  1. compila y el programa da lo que debe; quedan dos objetos;
  2. otra orden con otros -I, que al final lee las mismas cabeceras, no compila nada nuevo;
  3. tocar una fuente recompila solo esa (un objeto mas) y el programa cambia;
  4. tocar la cabecera recompila la fuente que la incluye;
  5. un error de compilacion sigue saliendo y la orden falla;
  6. con SOMA_SIN_OBJETOS=1, como antes (sin objetos)."""
import os
import shutil
import subprocess
import sys
import tempfile

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
N = F = 0


def ck(c, m):
    global N, F
    N += 1
    print(("  ok    " if c else "  FALLO ") + m)
    F += 0 if c else 1


def main():
    if not shutil.which("cc"):
        print("test_cc_objetos_919: sin cc: SE OMITE")
        return 0
    d = tempfile.mkdtemp(prefix="cc919_")
    try:
        os.makedirs(os.path.join(d, "build", "tests"))
        os.makedirs(os.path.join(d, "inc"))
        os.makedirs(os.path.join(d, "otra"))

        def escribe(n, t):
            with open(os.path.join(d, n), "w") as f:
                f.write(t)
        escribe("inc/c.h", "#define VALOR 7\nint b(void);\n")
        escribe("a.c", '#include <stdio.h>\n#include "c.h"\nint main(void) { printf("%d\\n", b() + VALOR); return 0; }\n')
        escribe("b.c", '#include "c.h"\nint b(void) { return 30; }\n')
        env = dict(os.environ, SOMA_CC_NOMBRE="cc")
        env.pop("SOMA_SIN_CACHE", None); env.pop("SOMA_SIN_OBJETOS", None)

        def cc(*args, **extra):
            e = dict(env, **extra)
            return subprocess.run([sys.executable, os.path.join(RAIZ, "tools", "cc_cache.py")] + list(args), cwd=d, env=e,
                                  capture_output=True, text=True)

        def corre():
            return subprocess.run([os.path.join(d, "build", "tests", "p")], capture_output=True, text=True).stdout.strip()

        objdir = os.path.join(d, "build", "tests", ".cc_cache", "obj")
        nobj = lambda: len([x for x in os.listdir(objdir) if x.endswith(".o")]) if os.path.isdir(objdir) else 0
        r = cc("-O1", "-Iinc", "a.c", "b.c", "-o", "build/tests/p")
        ck(r.returncode == 0 and corre() == "37" and nobj() == 2, "compila con dos objetos y da 37 (%s, %d objetos)" % (corre(), nobj()))
        r = cc("-O1", "-Iotra", "-Iinc", "a.c", "b.c", "-o", "build/tests/p2")
        ck(r.returncode == 0 and nobj() == 2, "otros -I con las mismas cabeceras: ningun objeto nuevo (%d)" % nobj())
        escribe("b.c", '#include "c.h"\nint b(void) { return 40; }\n')
        r = cc("-O1", "-Iinc", "a.c", "b.c", "-o", "build/tests/p")
        ck(r.returncode == 0 and corre() == "47" and nobj() == 3, "tocar b.c: solo b.c otra vez (47, %d objetos)" % nobj())
        escribe("inc/c.h", "#define VALOR 8\nint b(void);\n")
        r = cc("-O1", "-Iinc", "a.c", "b.c", "-o", "build/tests/p")
        ck(r.returncode == 0 and corre() == "48" and nobj() == 5, "tocar la cabecera: las dos que la incluyen (48, %d objetos)" % nobj())
        escribe("b.c", '#include "c.h"\nint b(void) { return nada; }\n')
        r = cc("-O1", "-Iinc", "a.c", "b.c", "-o", "build/tests/p")
        ck(r.returncode != 0 and "nada" in r.stderr, "un error sigue saliendo y la orden falla")
        escribe("b.c", '#include "c.h"\nint b(void) { return 50; }\n')
        antes = nobj()
        r = cc("-O1", "-Iinc", "a.c", "b.c", "-o", "build/tests/p", SOMA_SIN_OBJETOS="1")
        ck(r.returncode == 0 and corre() == "58" and nobj() == antes, "SOMA_SIN_OBJETOS=1: como antes, sin objetos (58)")
        # 7. la cache no crece sin fin: pasado el maximo se queda la mitad, la usada mas tarde
        sys.path.insert(0, os.path.join(RAIZ, "tools"))
        import cc_cache
        cc_cache.CACHE = os.path.join(d, "build", "tests", ".cc_cache")
        for i in range(30):
            p = os.path.join(objdir, "x%02d.o" % i)
            open(p, "w").close(); os.utime(p, (1000 + i, 1000 + i))
        cc_cache.poda(maximo=20)
        quedan = sorted(x for x in os.listdir(objdir) if x.startswith("x"))
        ck(nobj() == 10 and quedan == ["x%02d.o" % i for i in range(25, 30)], "la cache se poda: quedan 10, los usados mas tarde (los 5 de verdad y x25-x29: %s)" % quedan)
    finally:
        shutil.rmtree(d, ignore_errors=True)
    print("test_cc_objetos_919: %d comprobaciones, %d fallos" % (N, F))
    return 1 if F else 0


if __name__ == "__main__":
    sys.exit(main())
