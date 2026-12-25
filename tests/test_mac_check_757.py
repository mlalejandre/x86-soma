#!/usr/bin/env python3
"""SOMA_757_CI_MAC_ENLAZA: tools/mac_check.py y tools/ci_mac/zigmac.py. Como saca las ordenes del compilador de una receta del
Makefile (if/then/else, guardas por maquina, redirecciones), que opciones no valen en el Mac y, si hay zig, tres casos de verdad:
un simbolo debil sin definir (no enlaza en macOS), el mismo con su definicion y un sprintf con -Werror."""
import os, re, sys, tempfile
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RAIZ / "tools"))
import mac_check as m
import zigmac as z

fallos = n = 0
def ck(c, d):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("  FALLO", d)

M = m.MARCA
# --- las ordenes de una linea de receta
o = m.ordenes_de(f"{M} -std=gnu11 -Isrc tests/a.c src/b.c -o build/tests/a   # SOMA_1: comentario")
ck(o == [(False, ["-std=gnu11", "-Isrc", "tests/a.c", "src/b.c", "-o", "build/tests/a"])], "orden sencilla con comentario: %s" % o)
o = m.ordenes_de(f'echo "[prueba] a"; if {M} tests/a.c -lm -o b; then ./b; elif [ -n "" ]; then exit 1; else echo "== a: SE OMITE"; fi')
ck(o == [(False, ["tests/a.c", "-lm", "-o", "b"])], "dentro de if ... then: %s" % o)
o = m.ordenes_de(f"{M} tests/a.c -o a && ./a && {M} -c tests/b.c -o b.o 2>/dev/null; {m.MARCAXX} tests/c.cpp -o c")
ck([x[1] for x in o] == [["tests/a.c", "-o", "a"], ["-c", "tests/b.c", "-o", "b.o"], ["tests/c.cpp", "-o", "c"]] and o[2][0] and not o[0][0],
   "varias ordenes, redireccion y C++: %s" % o)
ck(m.ordenes_de(f'HOST_CC="{M}" python3 tests/x.py') == [], "un guion con HOST_CC no es una orden del compilador")
ck(m.ordenes_de(f'echo "{M} -O2 tests/a.c -o a"') == [], "la orden repetida con echo no cuenta")
ck(m.ordenes_de(f"{M} -DX='\"a;b\"' tests/a.c -o a")[0][1][0] == '-DX="a;b"', "comillas con punto y coma dentro")
ck(m.ordenes_de("python3 tests/x.py") == [], "linea sin compilador")
# --- guardas por maquina: make ya ha puesto arm64
mac = f'if [ "arm64" = x86_64 ] || [ "arm64" = amd64 ]; then {M} tests/a.c -o a; ./a; else echo "a: SE OMITE"; fi'
ck(m.ordenes_de(mac) == [], "la rama de x86_64 no se compila en el Mac")
ck(len(m.ordenes_de(mac.replace("arm64", "x86_64"))) == 1, "y en x86_64 si")
ck(len(m.ordenes_de(f'if [ "arm64" = x86_64 ]; then {M} tests/a.c -o a; else {M} tests/b.c -o b; fi')) == 1, "la rama else si cuenta")
ck(len(m.ordenes_de(f'if [ "arm64" = x86_64 ]; then if true; then {M} tests/a.c -o a; fi; else :; fi; {M} tests/d.c -o d')) == 1, "if anidado y lo de despues")
ck(len(m.ordenes_de(f'if command -v x >/dev/null; then {M} tests/a.c -o a; fi')) == 1, "una condicion que no se sabe no quita nada")
ck(m.condicion(["[", "a", "=", "a", "]"]) is True and m.condicion(["[", "a", "!=", "a", "]"]) is False, "= y !=")
ck(m.condicion(["[", "-n", "", "]"]) is False and m.condicion(["[", "-z", "", "]"]) is True, "-n y -z")
ck(m.condicion(["[", "a", "=", "b", "]", "&&", "[", "a", "=", "a", "]"]) is False, "&&")
ck(m.condicion(["test", "-f", "x"]) is None, "lo demas: no se sabe")
ck(m.lineas_de_make("a \\\nb\nc") == ["a  b", "c"], "lineas partidas con barra invertida")
# --- que vale en el Mac
ck(z.orden_zig(["-Wl,--unresolved-symbols=ignore-all", "a.c"], "/tmp/x")[1], "opcion de GNU ld: no vale en macOS")
ck(z.orden_zig(["a.o", "b.c", "-o", "t"], "/tmp/x") == (None, None), "objetos ya compilados: no se mira")
zz = z.orden_zig(["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-Werror", "-lm", "a.c", "-o", "t"], "/tmp/x")[0]
ck("-D_FORTIFY_SOURCE=0" in zz and "-lm" in zz and "-Werror" in zz and "t" not in zz and not any(x.startswith("-fsanitize=") for x in zz),
   "la orden de zig: sin sanitizadores, con -lm y como Apple clang con ASan")
ck("-c" in z.orden_zig(["-c", "a.c", "-o", "a.o"], "/tmp/x")[0], "-c se conserva (solo compilar)")
ck(z.prueba(["-o", "t", "a.o"])[0] == "nose" and z.prueba(["-E", "a.c"])[0] == "nose", "sin fuentes o con -E no se mira")
t = "error: undefined symbol: ___asan_poison_memory_region\n    note: referenced by a.o\nerror: undefined symbol: _cf_permite\n    note: referenced by b.o\n"
l = z.limpia_errores(t)
ck(len(l) == 2 and "_cf_permite" in l[0], "los simbolos de los sanitizadores no cuentan, los demas si: %s" % l)
ck(z.limpia_errores("error: undefined symbol: ___sanitizer_set_death_callback\n    note: x\n") == [], "solo sanitizadores: nada")
# --- esta enganchado donde tiene que estar
ck("tools/mac_check.py" in (RAIZ / "tools/github_check.py").read_text(), "github_check.py llama a mac_check.py")
ck("ziglang" in (RAIZ / "tools/prepara_sesion.sh").read_text(), "prepara_sesion.sh instala zig")
ck("ntfs-3g" in (RAIZ / "tools/prepara_sesion.sh").read_text() and "mkntfs" in (RAIZ / "tools/prepara_sesion.sh").read_text(), "SOMA_799: prepara_sesion.sh instala y comprueba ntfs-3g")
ck("--nativo" in (RAIZ / "publicar.py").read_text() and "--sin-mac" in (RAIZ / "publicar.py").read_text(), "publicar.py lo pasa en el Mac")
ck("stubs_cf_off.c" in (RAIZ / "tests/stubs_netif.c").read_text() and "stubs_cf_off.c" in (RAIZ / "tests/test_arp_191.c").read_text(),
   "las pruebas de red llevan el cortafuegos apagado")
# --- de verdad, si hay zig
if z.hay_zig():
    with tempfile.TemporaryDirectory() as d:
        Path(d, "debil.c").write_text('int f(void);\n#pragma weak f\nint main(void) { return f ? f() : 0; }\n')
        Path(d, "def.c").write_text('int f(void) { return 0; }\n')
        Path(d, "spr.c").write_text('#include <stdio.h>\nint main(void) { char b[8]; sprintf(b, "%d", 1); return b[0] == 0; }\n')
        e, txt = z.prueba(["-O1", "debil.c", "-o", "t"], cwd=d)
        ck(e == "falla" and "undefined symbol" in txt, "simbolo debil sin definir: no enlaza en macOS (%s)" % e)
        ck(z.prueba(["-O1", "-c", "debil.c", "-o", "t.o"], cwd=d)[0] == "bien", "solo compilar si pasa (por eso no se veia)")
        ck(z.prueba(["-O1", "debil.c", "def.c", "-lm", "-o", "t"], cwd=d)[0] == "bien", "con la definicion enlaza")
        e, txt = z.prueba(["-Wall", "-Werror", "-fsanitize=address,undefined", "spr.c", "-o", "t"], cwd=d)
        ck(e == "falla" and "deprecated" in txt, "sprintf con -Werror: obsoleta en macOS (%s)" % e)
        ck(not [f for f in os.listdir(d) if f not in ("debil.c", "def.c", "spr.c")], "no deja nada en la carpeta")
else:
    print("  (sin zig no se prueban los casos de verdad: pip install ziglang)")

# --- SOMA_758_MAC_NATIVO: el modo del Mac (publicar.py: mac_check --nativo) con el cc de este equipo y SIN /tmp/soma_ci_mac:
# en el 757 la salida iba a esa carpeta, que en el Mac nadie creaba, y fallaban todas las ordenes
import shutil, subprocess, tempfile as tf
if shutil.which("cc"):
    viejo = tf.tempdir
    with tempfile.TemporaryDirectory() as d, tempfile.TemporaryDirectory() as tmp:
        tf.tempdir = os.path.join(tmp, "nueva")                 # una carpeta temporal que aun no existe, como /tmp/soma_ci_mac en el Mac
        os.makedirs(tf.tempdir)
        Path(d, "bien.c").write_text('int main(void) { return 0; }\n')
        Path(d, "mal.c").write_text('int main(void) { return no_existe(); }\n')
        raiz = m.RAIZ
        m.RAIZ = Path(d)
        try:
            e, txt = m.nativa({"args": ["-O1", "bien.c", "-o", "build/tests/bien"], "cxx": False})
            ck(e == "bien", "nativa: un programa bueno compila y enlaza: %s %s" % (e, txt[:200]))
            e, txt = m.nativa({"args": ["-O1", "-c", "bien.c", "-o", "bien.o"], "cxx": False})
            ck(e == "bien", "nativa: solo compilar: %s" % e)
            e, txt = m.nativa({"args": ["-O1", "mal.c", "-o", "mal"], "cxx": False})
            ck(e == "falla" and "no_existe" in txt, "nativa: uno malo falla con su error: %s" % e)
            ck(sorted(os.listdir(d)) == ["bien.c", "mal.c"] and os.listdir(tf.tempdir) == [], "nativa no deja nada, ni en la carpeta ni en la temporal")
        finally:
            m.RAIZ = raiz; tf.tempdir = viejo
ck(m.sospechoso(277, 361) and m.sospechoso(20, 30) and not m.sospechoso(19, 20) and not m.sospechoso(30, 361),
   "si falla casi todo a la vez es la comprobacion, no las pruebas")
mc = (RAIZ / "tools/mac_check.py").read_text()
ck(int(re.search(r'^VERSION = "(\d+)"', mc, re.M).group(1)) >= 3, "lo guardado por el 757 no vale")      # SOMA_1106_MAC_VERSION: sube cada vez que cambia lo que se comprueba
ck(not any("soma_ci_mac" in (RAIZ / f).read_text() for f in ("tools/mac_check.py", "tools/ci_mac/zigmac.py", "tools/ci_mac/maccc.py")),
   "nada escribe en una carpeta fija que en otro equipo no existe (asi se escapo el fallo del 757: aqui existia)")

print("test_mac_check_757: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
