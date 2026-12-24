#!/usr/bin/env python3
# SOMA_820_HISTORIAL: el historial del navegador y la barra de direcciones que sugiere. Prueba de fuente de lo que une las piezas
# (browser.c); la logica, en tests/test_web_hist_820.c; de punta a punta, 'navegador historial' en QEMU.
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


br = lee("src/apps/browser.c")
mk = lee("Makefile")
sh = lee("src/agent/shell_apps.c")

ck("$(BUILD)/web_hist.o" in mk, "web_hist.c en el nucleo")
ck('#define HIST_RUTA "/etc/navegador_historial.txt"' in br, "se guarda en /etc (entre reinicios)")
ck("hist_apunta(s_pg);" in br, "se apunta en el hilo trabajador (nunca en el del escritorio)")
m = re.search(r"static void hist_apunta\(struct wpage \*p\)\s*/\*[^\n]*\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("p->phase != WP_IDLE" in c, "solo con la pagina ya cargada")
ck("wh_titulo" in c, "el titulo que llega despues se corrige")
ck("> 3000) hist_guarda();" in c, "se guarda agrupado (como mucho cada 3 s)")
ck('"historial_web.html?borrar"' in c and "wh_borra" in c, "el enlace de la pagina borra el historial")
ck(br.count("hist_toma();") >= 6 and "__atomic_exchange_n(&s_hist_llave" in br, "la lista va con llave (trabajador e interfaz)")
m = re.search(r"static void url_key\(int k, const char \*u, int un\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("(k == 14 || k == 16)" in c, "flechas: eligen en la lista")
ck("s_sug[s_sug_hl - 1].url" in c, "Intro va a la sugerencia elegida")
ck('wu_strieq(s_url, "historial")' in c, "escribir 'historial' abre la pagina")
ck("if (s_url_comp) { url_sin_comp(); sug_recalcula(0); return; }" in c, "borrar quita primero lo completado (y no vuelve a completar)")
ck("url_key0(k, u, un); sug_recalcula(1);" in c, "escribir sugiere y completa")
ck("s_url_comp = 0; url_key0" in c, "moverse acepta lo completado")
ck("MIX(s_sug_gen); MIX(s_sug_hl); MIX(s_sug_vis); MIX(s_sug_n); MIX(s_url_comp);" in br, "la lista y lo completado entran en la huella del dibujo")
ck("sug_render(&gs);" in br and br.find("sug_render(&gs);") < br.rfind("cm_render(wx, wy, ww, wh);"), "la lista se pinta encima de la pagina")
ck("int f = sug_fila(&g, mx, my);" in br, "clic y resalte con el raton")
ck("s_url_focus = 0; s_url_all = 0; s_url_comp = 0; sug_cierra();" in br, "un clic fuera de la barra la cierra")
ck("(k == 8 || k == 'h' || k == 'H') && keyboard_ctrl_held()" in br, "Ctrl+H")
# SOMA_821: hist_abre pasa por pag_abre (la misma para los marcadores)
m = re.search(r"static void pag_abre\(int job, const char \*url, const char \*nombre\)[^\n]*\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck('pag_abre(J_HIST, HIST_URL, "historial_web.html")' in br and c.find("q_push(job") >= 0 and c.find("q_push(job") < c.find("J_NEWTAB"), "la pagina se genera antes de abrirla, y se reutiliza su pestana")
ck("browser_hist_prueba" in sh and "navegador historial" in sh, "la prueba de punta a punta")
print("test_historial_820: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
