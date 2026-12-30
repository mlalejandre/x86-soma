#!/usr/bin/env python3
"""SOMA_1326: en que se va la memoria del JavaScript de una pagina: una reserva de cada 32 KB, con quien la pidio, de las que siguen vivas al acabar.

    python3 tools/banco_web/memoria_js.py https://sitio.es [ms]                 (graba y repite con BANCO_REPITE=carpeta)
"""
import collections, os, re, subprocess, sys
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# lo que solo reserva: se dice quien lo ha llamado
SALTA = re.compile(r"^(js_gc_alloc|alloc2|js_alloc|js_alloc_atomic|js_alloc_x|pal|kmalloc|js_str_new|js_str_raw|js_str_cstr|js_intern|js_intern_c|js_obj_new|js_arr_new|js_obj_new_x|bc_mas|mk|nodo)")


def main():
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    subprocess.run(["sh", "tools/banco_web/motor.sh"], cwd=R, env=dict(os.environ, PILAS="1"), check=True, stdout=subprocess.DEVNULL)
    m = os.path.join(R, "build/banco_pila/motor"); ms = sys.argv[2] if len(sys.argv) > 2 else "6000"
    t = subprocess.run(["setarch", "-R", m, sys.argv[1], "-q", "-w", "1900", "-h", "940", "-t", ms], cwd=R, env=dict(os.environ, BANCO_CENSO="1"), stdout=subprocess.PIPE).stdout.decode("utf-8", "replace")
    filas = [l.split()[1:] for l in t.split("\n") if re.match(r"CENSO \d", l)]; print(next((l for l in t.split("\n") if l.startswith("CENSO vivo")), "sin censo"))
    base = 0x555555554000; sitios = sorted({int(x, 16) for f in filas for x in f[1:] if x != "0"})
    n = subprocess.run(["addr2line", "-f", "-e", m], input="\n".join("%x" % (a - base - 1) for a in sitios), stdout=subprocess.PIPE, text=True).stdout.split("\n")[::2]; nom = dict(zip(sitios, n))
    a, b = collections.Counter(), collections.Counter(); tot = 0
    for f in filas:
        pila = [re.sub(r"\.(constprop|isra|part|cold).*", "", nom[int(x, 16)]) for x in f[1:] if x != "0"]; q = [x for x in pila if not SALTA.match(x)] or ["?"]; k = int(f[0]); tot += k
        a[q[0]] += k; b[" < ".join(q[:3])] += k
    print("muestras: %d MB" % (tot >> 20))
    for c, cuantos in ((a, 25), (b, 25)):
        print()
        for x, k in c.most_common(cuantos): print("%6.1f MB %5.1f %%  %s" % (k / 1048576, 100 * k / max(tot, 1), x))


main()
