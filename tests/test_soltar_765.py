#!/usr/bin/env python3
# SOMA_765_SOLTAR: soltar archivos en otras aplicaciones. Prueba de fuente: el escritorio pregunta a cada aplicacion que haria
# (arr_app_accion) segun el tipo de archivo y lo entrega al soltar (arr_entrega): Terminal pega la ruta (con comillas si hace
# falta), el chat de SOMA y Correo adjuntan, y Bloc de notas, editor de codigo, visor de imagenes, Paint y el lector de PDF abren.
import os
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
    with open(os.path.join(RAIZ, r), encoding="utf-8") as f:
        return f.read()


def funcion(src, cabecera):
    i = src.find(cabecera)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j]


arr = lee("src/ui/gui_arrastre.c")
acc = funcion(arr, "static const char *arr_app_accion(enum app_mode app)")
for app, que in (("APP_TERMINAL_SHELL", "Pegar la ruta"), ("APP_AGENT_CHAT", "Adjuntar"), ("APP_CORREO", "Adjuntar"), ("APP_NOTEPAD", "Abrir"),
                 ("APP_CODER_APP", "Abrir"), ("APP_IMAGE_VIEWER", "Abrir"), ("APP_PAINT", "Abrir"), ("APP_PDF", "Abrir")):
    i = acc.find("case " + app + ":")
    ck(i >= 0 and que in acc[i:acc.find("\n", i)], app + ": " + que)
ck('"pdf"' in acc and "ARR_IMG" in acc and "ARR_TXT" in acc, "cada una, sus tipos de archivo")
ck("n <= 6" in acc and "n == 1" in acc, "el chat, hasta 6 adjuntos; Correo, uno")
todas = funcion(arr, "static int arr_todas(const char *lista, int *n)")
ck("fop_soma_es_big(r)" in todas and "unid_tam(r, &t, &d) || d" in todas, "solo archivos del VFS (ni carpetas ni BIGFS)")
ent = funcion(arr, "static void arr_entrega(enum app_mode app)")
ck("cur_cmd" in ent and "com = 1" in ent and "t[q++] = '\"'" in ent, "Terminal: la ruta en la linea, con comillas si lleva espacios")
ck("chat_arr_adjunta(r)" in ent and "correo_arr_adjunta(r" in ent, "chat y Correo adjuntan")
ck("her_open_app_path(app, r" in ent, "las demas la abren")
ck("arr_entrega(w->app)" in funcion(arr, "static void arr_suelta(void)"), "al soltar en otra aplicacion, se le entrega")
ck("Aqu\\303\\255 no" in arr and "g_arr.accion" in funcion(arr, "static void arr_dibuja(void)"), "la tarjeta dice que hara (o que ahi no)")

co = lee("src/apps/correo.c")
ca = funcion(co, "int correo_arr_adjunta(const char *ruta, char *msg, uint32_t cap)")
ck("adj_valida(ruta, msg, cap)" in ca and "if (!g_comp) return correo_redactar_adjunto(" in ca, "Correo: al que se escribe o a uno nuevo, con las mismas reglas")
ck("adj_valida(ruta, msg, cap)" in funcion(co, "int correo_redactar_adjunto("), "redactar con adjunto usa las mismas reglas")
ch = lee("src/apps/chat.c")
ck("anade_adjunto(ruta)" in funcion(ch, "int chat_arr_adjunta(const char *ruta)"), "chat: como el clip")
gui = lee("src/ui/gui.c")
tras = gui[gui.find("arr_suelta(); HER_SYNC_WIN();"):][:600]          # SOMA_800: las ventanas se pintan por her_pinta_app
ck("render_real_terminal(win_x, win_y, win_w, win_h, cur_cmd" in tras or "her_pinta_app(APP_TERMINAL_SHELL)" in tras, "Terminal se repinta con la ruta al soltar")
ck("tests/test_soltar_765.py" in lee("Makefile"), "esta prueba esta en make test")

print("test_soltar_765: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
