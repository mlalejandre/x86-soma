#!/usr/bin/env python3
# SOMA_825_DESCARGAS: el boton y el panel de descargas del navegador. Prueba de fuente; de punta a punta,
# tests/prueba_descargas_825.py (un .zip servido desde el anfitrion).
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
m = re.search(r"static void geo_of\(.*?\n\}\n", br, re.S)
ck(m and "if (s_dl_hay && g->ub_w > 200)" in m.group(0), "el boton solo con descargas de esta vez (sin ellas, la ventana de siempre)")
ck("s_dl[s_dl_n].creada >= s_dl_desde - 2" in br, "las de antes de abrir el navegador no cuentan")
ck("uint32_t v = gd_version(); if (v == s_dl_ver) return;" in br, "barato al pintar: solo si cambio algo")
ck("s_dl_abierto = 1; s_dl_auto_ms = web_now_ms();" in br and "> 4000 && s_hover_ui < 200" in br, "al empezar una, el panel se abre solo unos segundos (no si el puntero esta encima)")
ck("gd_pausa(d->id); else gd_reanuda(d->id);" in br, "Pausa / Seguir / Reintentar")
ck("gui_abre_archivo(d->ruta)" in br, "un clic en una acabada la abre con su aplicacion")
ck("gui_open_descargas();" in br and "gui_open_file_manager(d);" in br, "Ver todas y Abrir la carpeta")
ck("MIX(s_dl_ver); MIX(s_dl_abierto); MIX(s_dl_hay);" in br, "entra en la huella del dibujo")
ck("dl_mira();                                                              /* SOMA_825_DESCARGAS: antes de la geometria */" in br, "se mira antes de calcular la geometria")
print("test_descargas_825: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
