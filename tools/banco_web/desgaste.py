#!/usr/bin/env python3
"""SOMA_1333_DESGASTE: uso al azar y seguido del navegador (el motor suelto, en Linux), buscando caidas, cuelgues y memoria que no se devuelve.

    python3 tools/banco_web/desgaste.py sitios.txt [--pasos 300] [--semillas 1,2,3] [--san] [--queda]

sitios.txt: renglones "direccion [carpeta grabada con BANCO_GRABA]". --san: con ASan (lo usado ya soltado). --queda: quien pidio la memoria que sigue sin devolver con todo cerrado.
Cada semilla repite siempre lo mismo. Sale con 1 si algo se cae, se cuelga o la memoria no para de crecer."""
import collections, os, re, subprocess, sys
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SALTA = re.compile(r"^(kmalloc|kcalloc|krealloc|wb_\w+|sdup|wu_dup\w*|js_gc_alloc\w*|alloc2|js_alloc\w*|add_chunk|pal|mk|wd_alloc|arena_\w+)$")


def arg(n, d):
    return sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d


def queda(m, t):
    filas = [l.split()[1:] for l in t.split("\n") if l.startswith("QUEDA ")]; sitios = sorted({int(x, 16) for f in filas for x in f[1:] if x != "0"})
    n = subprocess.run(["addr2line", "-f", "-e", m], input="\n".join("%x" % (a - 1) for a in sitios), stdout=subprocess.PIPE, text=True).stdout.split("\n")[::2]; nom = dict(zip(sitios, n))
    c = collections.Counter(); tot = 0
    for f in filas:
        p = [re.sub(r"\.(constprop|isra|part|cold).*", "", nom[int(x, 16)]) for x in f[1:] if x != "0"]; q = [x for x in p if not SALTA.match(x)] or ["?"]; tot += int(f[0]); c[" < ".join(q[:4])] += int(f[0])
    print("  sin devolver: %.1f MB en %d trozos" % (tot / 1048576, len(filas)))
    for k, v in c.most_common(30): print("  %8.1f MB  %s" % (v / 1048576, k[:200]))


def main():
    if len(sys.argv) < 2 or sys.argv[1].startswith("-"): raise SystemExit(__doc__)
    san, qd = "--san" in sys.argv, "--queda" in sys.argv; pasos = arg("--pasos", "300"); mal = 0
    subprocess.run(["sh", "tools/banco_web/motor.sh"], cwd=R, env=dict(os.environ, **({"SAN": "1"} if san else {"PILAS": "1"} if qd else {})), check=True, stdout=subprocess.DEVNULL)
    m = os.path.join(R, "build", "banco_san" if san else "banco_pila" if qd else "banco", "motor")
    for sem in arg("--semillas", "1,2,3").split(","):
        e = dict(os.environ, BANCO_SITIOS=os.path.abspath(sys.argv[1]), BANCO_DESGASTE="%s,%s" % (pasos, sem), ASAN_OPTIONS="detect_leaks=0:detect_stack_use_after_return=0")
        if qd: e["BANCO_QUEDA"] = "1"
        try: r = subprocess.run((["setarch", "-R"] if qd else []) + [m, "about:blank", "-q", "-w", "1280", "-h", "800"], cwd=R, env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=int(pasos) * 8 + 300); t = r.stdout.decode("utf-8", "replace"); cod = r.returncode
        except subprocess.TimeoutExpired as x: t = (x.stdout or b"").decode("utf-8", "replace"); cod = "colgado"
        open("/tmp/desgaste_%s.log" % sem, "w").write(t)
        mem = [int(x) for x in re.findall(r"^MEM +\d+: (\d+) MB", t, re.M)]; fin = re.search(r"DESGASTE FIN: (\d+) MB pedidos y (\d+)", t); ult = [l for l in t.split("\n") if re.match(r" *\d+ \w", l)][-1:] or [""]
        # crece sin parar: la segunda mitad, bastante por encima de la primera y sin bajar
        k = len(mem) // 2; crece = k >= 4 and min(mem[k:]) > max(mem[:k]) * 1.3
        bien = cod == 0 and fin and "DESGASTE MAL" not in t and "ERROR: AddressSanitizer" not in t and "runtime error" not in t and not crece
        print("semilla %s: %s; memoria pedida, mayor %s MB; con todo cerrado %s MB%s" % (sem, "bien" if bien else "MAL (salida %s; ultima accion: %s)" % (cod, ult[0].strip()[:90]), max(mem) if mem else "?", fin.group(1) if fin else "?", "; CRECE" if crece else ""))
        if not bien:
            mal = 1
            for l in [x for x in t.split("\n") if "ERROR" in x or "SUMMARY" in x or "runtime error" in x or "DESGASTE MAL" in x][:4]: print("   ", l[:200])
        if qd: queda(m, t)
    return mal


sys.exit(main())
