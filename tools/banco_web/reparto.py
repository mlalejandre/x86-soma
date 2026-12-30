#!/usr/bin/env python3
"""SOMA_1310_MEDIDORES: en que se va el tiempo del motor en las webs grabadas (velocidad.py graba): JavaScript por partes, estilos, colocar y pintar, imagenes.
  MS=8000 python3 tools/banco_web/reparto.py [web...]       cada muestra son unos 4 ms: valen los porcentajes
  python3 tools/banco_web/reparto.py [web...] --funciones   ademas, las 25 funciones que mas pesan de cada web"""
import bisect, collections, os, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent)); import fluidez
R = Path(__file__).resolve().parent.parent.parent; M = os.environ.get("SOMA_MOTOR", str(R / "build/banco/motor"))
INT, GC, ANA, DOM, BIB, RE = "JS: interprete", "JS: recolector de memoria", "JS: analizar el texto", "JS: puente con la pagina", "JS: biblioteca", "JS: expresiones regulares"
COL, SIS = "colocar y pintar", "sistema (memoria, copias)"
# el primer grupo que case con el nombre del archivo
GRUPOS = [(GC, ("web_js_gc",)), (ANA, ("web_js_parse", "web_js_perezoso")), (INT, ("web_js_run", "web_js_bc", "web_js_co.c")), (DOM, ("web_js_dom", "web_js_api", "web_js_canvas", "web_js_lib4")), (RE, ("web_js_regex", "web_regex")), (BIB, ("web_js", "web_f64")),
          ("estilos", ("web_css", "web_ambito", "web_hojas", "web_capasl", "web_inicial", "web_mueve", "web_repinta", "web_cascada", "web_sel")), ("HTML", ("web_html", "web_dom")), ("pagina (tareas, eventos)", ("web_page",)),
          ("imagenes", ("web_img", "web_jpeg", "jpeg", "bmp_dec", "web_webp", "web_png", "web_gif")), ("red y descomprimir", ("web_net", "web_inflate", "crypto", "web_hcache", "tls", "web_dl", "decode.c", "huffman.c", "bit_reader.c", "state.c")),
          (COL, ("web_layout", "fb.c", "web_font", "gui_font", "web_", "soma_fonts"))]
def main():
    fun = "--funciones" in sys.argv; filtro = [x for x in sys.argv[1:] if not x.startswith("--")]; S = []; base = 0
    for l in subprocess.run(["nm", "-n", M], capture_output=True, text=True).stdout.split("\n"):
        p = l.split()
        if len(p) == 3 and p[1] in "tTwW": S.append((int(p[0], 16), p[2]))
        if len(p) == 3 and p[2] == "__executable_start": base = int(p[0], 16)
    d = [x[0] - base for x in S]; o = subprocess.run(["addr2line", "-e", M] + [hex(x[0]) for x in S], capture_output=True, text=True).stdout.split("\n"); G = []
    for i in range(len(S)): f = os.path.basename(o[i].split(":")[0]); G.append(next((g for g, ps in GRUPOS if f.startswith(ps)), "otros: " + f))
    tot = collections.Counter(); F = collections.Counter(); pf = "/tmp/reparto_%d" % os.getpid()
    for c in sorted(Path("/tmp/velocidad").iterdir()):
        u = fluidez.URLS.get(c.name)
        if not u or filtro and not any(x in c.name for x in filtro): continue
        subprocess.run([M, u, "-w", "1900", "-h", "940", "-q", "-t", os.environ.get("MS", "8000")], env=dict(os.environ, BANCO_REPITE=str(c), BANCO_VENTANA="1", BANCO_PERFIL=pf), capture_output=True)
        a = [int(x, 16) for x in open(pf)]; os.remove(pf); C = collections.Counter(); W = collections.Counter(); n = max(1, len(a))
        for x in a: i = bisect.bisect(d, x) - 1; ok = x and i >= 0; g = G[i] if ok else SIS; C[g] += 1; W[S[i][1].split(".")[0] if ok else "(sistema)"] += 1
        js = sum(v for k, v in C.items() if k.startswith("JS")); q = lambda k: 100 * C[k] / n
        print("%-28s %5d muestras; JavaScript %3.0f %% (interprete %3.0f, recolector %3.0f, analizar %3.0f, pagina %3.0f, biblioteca %3.0f, regex %2.0f); estilos %3.0f; colocar y pintar %3.0f; imagenes %3.0f; sistema %3.0f" % (c.name[:28], n, 100 * js / n, q(INT), q(GC), q(ANA), q(DOM), q(BIB), q(RE), q("estilos"), q(COL), q("imagenes"), q(SIS)), flush=True)
        if fun: print("     " + ", ".join("%s %.1f" % (k, 100 * v / n) for k, v in W.most_common(25)))
        tot.update(C); F.update(W)
    T = sum(tot.values())
    if T: print("todas (%d muestras): %s" % (T, "; ".join("%s %.1f" % (k, 100 * v / T) for k, v in tot.most_common(12)))); print("funciones: " + ", ".join("%s %.1f" % (k, 100 * v / T) for k, v in F.most_common(30)))
if __name__ == "__main__": main()
