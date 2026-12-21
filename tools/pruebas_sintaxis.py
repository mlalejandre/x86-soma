#!/usr/bin/env python3
"""SOMA_937_GITHUB_VERDE: compila cada prueba en C de `make test STRICT=1` con el gcc que haya en el PATH, solo hasta los errores
(-fsyntax-only: sin enlazar ni ejecutar). Tarda menos de un minuto.

Para que sirve: el trabajo «Aviso: compilador nuevo» de GitHub pasa `make ci` con gcc 15, que da error donde gcc 13 solo avisa
(llamar a una funcion sin declararla). Muchas pruebas compilan con -w, asi que aqui no se ve nada y en GitHub falla a las 2 horas.
github_check.py lo pasa con gcc 15 en cada parche (936: test_ayuda_maquina_294 llamaba a fb_damage sin declarar).

    PATH=/opt/soma-cc/gcc15/bin:$PATH python3 tools/pruebas_sintaxis.py      (sale 1 si alguna da error)
Las pruebas que compilan desde Python (HOST_CC dentro del guion) no entran: las cubre `make ci`."""
import glob, os, re, shlex, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import pruebas_rapidas as pr                     # noqa: E402  (la receta de make test, como en las pruebas rapidas)


def ordenes():
    pr.VARS[:] = ["STRICT=1"]
    vistas = set()
    for l in pr.receta():
        for trozo in re.split(r";|&&|\|\||\bthen\b|\bif\b|\belse\b", l):
            try:
                a = shlex.split(trozo.strip())
            except ValueError:
                continue
            while a and "=" in a[0] and not a[0].startswith("-"):    # VAR=valor delante de la orden
                a = a[1:]
            if not a or a[0] not in ("cc", "gcc") or not any(x.endswith(".c") for x in a):
                continue
            b, salta = [], False
            for x in a[1:]:
                if salta:
                    salta = False; continue
                if x == "-o":
                    salta = True; continue
                if x.startswith("#"):
                    break
                if "*" in x:                                         # src/apps/web_js_*.c: lo expande el shell en make
                    b.extend(sorted(os.path.relpath(g, RAIZ) for g in glob.glob(os.path.join(RAIZ, x))))
                else:
                    b.append(x)
            vistas.add(tuple(b))
    return sorted(vistas)


def compila(b):
    r = subprocess.run(["gcc", "-fsyntax-only"] + list(b), cwd=RAIZ, capture_output=True, text=True, errors="replace")
    return b, r.returncode, r.stderr


def main():
    lista = ordenes()
    v = subprocess.run(["gcc", "-dumpfullversion"], capture_output=True, text=True).stdout.strip()
    malos = 0
    with ThreadPoolExecutor(max(2, os.cpu_count() or 2)) as ex:
        for b, rc, err in ex.map(compila, lista):
            if rc or " error:" in err:
                malos += 1
                fuente = next(x for x in b if x.endswith(".c"))
                print("FALLA %s:" % fuente)
                print("\n".join(l for l in err.splitlines() if "error" in l)[:1500])
    print("pruebas_sintaxis: gcc %s, %d ordenes de compilacion, %d con error" % (v, len(lista), malos))
    return 1 if malos or len(lista) < 300 else 0


if __name__ == "__main__":
    sys.exit(main())
