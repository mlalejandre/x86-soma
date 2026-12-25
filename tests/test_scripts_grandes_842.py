#!/usr/bin/env python3
# SOMA_842_SCRIPTS_GRANDES: los scripts y fetch/XHR de mas de 2/4 MiB llegaban cortados y daban un SyntaxError engañoso
# ("cadena sin cerrar", el modulo base de YouTube). Prueba de fuente.
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0


def ck(cond, msg):
    global ok, fallos
    if cond:
        ok += 1
    else:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


wp = lee("src/apps/web_page.c")
wn = lee("src/apps/web_net.c")
ck("#define WP_MAX_SCRIPT (web_big_mem() ? (16u << 20) : (6u << 20))" in wp, "tope de un script: 16 MiB (6 en equipos pequenos)")
ck("#define WP_MAX_FETCH  (web_big_mem() ? (24u << 20) : (6u << 20))" in wp, "tope de fetch/XHR: 24 MiB (6 en equipos pequenos)")
ck(len(re.findall(r"load_sub\(p, u, 0, 0, 0, 0, 0, WP_MAX_SCRIPT, 12000, &rs\)", wp)) == 2, "los <script src> (de la pagina y dinamicos) con el tope nuevo")
ck("rq.max_body = WP_MAX_SCRIPT; rq.cancel = &s152d_io.cancel;" in wp, "la descarga en segundo plano de scripts tambien")
ck("rq.max_body = WP_MAX_SCRIPT;   /* como load_sub para un script */" in wp, "y la de los scripts dinamicos adelantados")
ck("load_sub(p, url, method, body, blen, rct, 1, WP_MAX_FETCH, 15000, &rs)" in wp and "rct, 1, WP_MAX_FETCH, 15000, &rs, with_cred" in wp, "fetch/XHR del mismo sitio y de otro")
ck("4u << 20, 15000, &rs" not in wp, "no queda el tope viejo de 4 MiB en fetch/XHR")
ck(wp.count("&& !script_cortado(&rs, u)") == 2, "un script cortado no se ejecuta (dice por que en la consola)")
ck("if (rs.corte) { wlog(1," in wp, "un fetch cortado es un error de red, no datos a medias")
ck("if (rc == 0 && !rs->corte) { if (f.visto && !rs->redirects) whc_pon(" in wp, "lo cortado no se guarda en la cache")
ck(wn.count("if (un.len > maxb) H->corte = WN_CORTE_TAMANO;") == 2, "descomprimir (brotli y gzip) hasta el tope marca la respuesta como cortada")
print("test_scripts_grandes_842: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
