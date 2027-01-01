#!/usr/bin/env python3
"""SOMA_1633_DIAGNOSTICO: (1) el bloque de GRUB que escribe SOMA lo entiende grub-editenv y al reves, si esta instalado; (2) la escalera del
arranque en grub-t480s.cfg, ejecutada paso a paso aqui: normal, diagnostico, a prueba de fallos, menu y no insistir; y que al llegar al
escritorio vuelve a empezar; (3) el hueco de ARRANQUE.TXT y las opciones cuadran entre GRUB, el nucleo y la imagen."""
import os, re, shutil, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402
n = fallos = 0
def ck(c, que):
    global n, fallos
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
lee = lambda p: open(os.path.join(R, p), encoding="utf-8", errors="replace").read()
prog = sys.argv[1] if len(sys.argv) > 1 else None
ge = shutil.which("grub-editenv")
if prog and ge:
    with tempfile.TemporaryDirectory() as td:
        f = os.path.join(td, "env")
        subprocess.run([ge, f, "create"], check=True); subprocess.run([ge, f, "set", "soma_prueba=1", "otra=hola"], check=True)
        r = subprocess.run([prog, "--pon", f, "soma_arranque", "2"], capture_output=True, text=True)
        ck(r.stdout.split() == [str(ord("1")), str(ord("2"))], "SOMA no lee lo que escribe GRUB: %r" % r.stdout)
        v = subprocess.run([ge, f, "list"], capture_output=True, text=True).stdout.split()
        v = [x for x in v if "=" in x]
        ck(sorted(v) == ["otra=hola", "soma_arranque=2", "soma_prueba=1"] and b"grub-editenv!!!\n" in open(f, "rb").read(), "GRUB no lee lo que escribe SOMA: %s" % v)
ck(b"soma_prueba=1\nsoma_arranque=0\n#" in sd.grubenv(1) and len(sd.grubenv(1)) == 4096, "bloque de la imagen")

# la escalera: se interpreta el trozo de verdad del .cfg (solo if/elif/else/fi, set y comparaciones)
g = lee("grub/grub-t480s.cfg")
ini = g.index('if [ "$soma_arranque" = "1" ]; then'); fin = g.index("\n        fi\n", g.index('elif [ "$soma_arranque" != "4" ]', ini)) + 12
trozo = g[ini:fin].split("\n")
def paso(v):
    pila, hecho = [], []                        # por cada if abierto: se ejecuta ahora, ya se ejecuto una rama
    def cond(s):
        a, op, b = re.search(r'\[ "\$(\w+)" (!?=) "([^"]*)" \]', s).groups(); return (v.get(a, "") == b) == (op == "=")
    for l in trozo:
        for s in re.split(r";\s*(?=then|fi\b|set|if)|(?<=then) ", l.strip()):
            s = s.strip()
            if s.startswith("if "): x = all(pila) and cond(s); pila.append(x); hecho.append(x)
            elif s.startswith("elif "): x = all(pila[:-1]) and not hecho[-1] and cond(s); pila[-1] = x; hecho[-1] |= x
            elif s == "else": pila[-1] = all(pila[:-1]) and not hecho[-1]
            elif s == "fi": pila.pop(); hecho.pop()
            elif s.startswith("set ") and all(pila): k, w = s[4:].split("=", 1); v[k] = w.strip('"')
    assert not pila
    return v
ent, vis = "0", []
for _ in range(6):
    v = paso({"soma_arranque": ent, "soma_prueba": "0", "default": "0"}); ent = v["soma_arranque"]; vis.append((ent, v["default"][:22], v.get("timeout_style", "")))
ck([x[0] for x in vis] == ["1", "2", "3", "4", "4", "4"], "la cuenta: %s" % vis)
ck(vis[0][1] == "0" and vis[1][1].startswith("SOMA - Diagnostico") and vis[2][1].startswith("SOMA - Modo a prueba") and vis[3][1:] == ("0", "menu") and vis[4][1:] == ("0", ""), "que arranca cada vez: %s" % vis)
ck(paso({"soma_arranque": "", "default": "0"})["soma_arranque"] == "1", "un pendrive de antes, sin la variable")
ck(paso({"soma_arranque": "1", "soma_prueba": "3", "default": "X"})["default"] == "X", "con una version nueva que fallo manda la vuelta a la anterior (586)")

b, k, a = lee("src/arch/x86_64/bootdiag.c"), lee("src/core/kernel.c"), lee("src/arch/x86_64/actualiza.c")
cap = re.search(r"#define DIAG_CAP \((\d+)u \* 1024u\)", b)
ck(cap and int(cap.group(1)) * 1024 == sd.INFORMES["ARRANQUE.TXT"], "ARRANQUE.TXT mide lo que escribe el nucleo")
ck('bootinfo_has_option("soma.diag=1")' in b and "soma.diag=1" in g, "la opcion se llama igual")
ck("arranque_confirma();" in b and "arranque_confirma();" in k and 'ae_pon_en("soma_arranque", \'0\'' in a, "el escritorio confirma el arranque, con informe o sin el")
print("[diag_1633] %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
