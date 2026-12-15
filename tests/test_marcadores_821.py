#!/usr/bin/env python3
# SOMA_821_MARCADORES: marcadores del navegador. Prueba de fuente de lo que une las piezas (browser.c); la logica, en
# tests/test_web_marc_821.c; de punta a punta, 'navegador marcadores' en QEMU.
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
ck("$(BUILD)/web_marc.o" in mk, "web_marc.c en el nucleo")
ck('#define MARC_RUTA "/etc/navegador_marcadores.txt"' in br, "se guardan en /etc")
m = re.search(r"static void geo_of\(.*?\n\}\n", br, re.S)
ck(m and "if (s_marc.n > 0) { g->mb_y = g->nav_y + NAV_H; g->vy += MB_H; }" in m.group(0), "la barra de marcadores solo con marcadores (sin ellos, la ventana es la de siempre)")
ck("(k == 4 || k == 'd' || k == 'D') && keyboard_ctrl_held()" in br, "Ctrl+D")
ck("keyboard_ctrl_held() && keyboard_shift_held()) { marc_abre(); return; }" in br, "Ctrl+Mayus+O: la pagina")
m = re.search(r"static void marc_alterna\(struct wpage \*p\).*?\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("wm_quita" in c and "wm_pon" in c and "marc_guarda();" in c, "Ctrl+D pone o quita, y se guarda")
ck("hist_toma();" in c, "con la llave")
ck("int estrella = !s_url_focus && p->url[0] && (marcada || s_hover_ui == 5 || s_hover_ui == 6);" in br, "la estrella: marcada, o con el puntero en la barra (el resto del tiempo, la barra como siempre)")
ck("q_push(J_MARC, 0, 0, 0, 0);   /* SOMA_821: la estrella */" in br, "clic en la estrella")
ck('"marcadores_web.html?quitar="' in br and "wm_quita_i" in br, "Quitar desde su pagina")
ck("wm_sugiere(&s_marc, q, mi, 2)" in br and "if (dup) continue;" in br, "la barra de direcciones sugiere primero marcadores, sin repetir")
ck("CM_M_TAB" in br and "CM_M_QUITA" in br and "J_MARCQ" in br, "boton derecho sobre un marcador: abrir en otra pestana o quitar")
ck("MIX(s_marc.gen); MIX(s_marc.n);" in br, "los marcadores entran en la huella del dibujo")
ck("s_cm_link[WH_URL]" in br, "el enlace del menu cabe entero")
ck("browser_marc_prueba" in sh and "navegador marcadores" in sh, "la prueba de punta a punta")
print("test_marcadores_821: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
