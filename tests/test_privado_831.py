#!/usr/bin/env python3
# SOMA_831_PRIVADO: el modo privado del navegador. Prueba de fuente; de punta a punta: 'navegador privado' en QEMU.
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
wp = lee("src/apps/web_page.c")
ws = lee("src/user/websvc.c")
abi = lee("src/core/web_r3_abi.h")

m = re.search(r"int wp_privado\(struct wpage \*p, int on\)\n\{(.*?)\n\}\n", wp, re.S)
c = m.group(1) if m else ""
ck("wn_cookie_export(g_priv_ck" in c and "wp_store_export(p, &g_priv_st)" in c, "al entrar se aparta lo normal (cookies y almacenamiento)")
ck(c.count("wn_cookie_clear();") == 2 and c.count("store_clear(&g_local);") == 2, "se empieza sin nada y al salir se tira lo privado")
ck("wn_cookie_import(g_priv_ck" in c and "wp_store_import(p, g_priv_st.p" in c, "al salir vuelve lo apartado")
ck("whc_clear();" in c, "la cache de subrecursos se vacia")
ck(re.search(r"static void save_state\(void\)\n\{\n[^}]*if \(wp_es_privado\(\)\) return;", ws) is not None, "websvc no entrega copias al nucleo en privado")
ck("case W3C_PRIVADO:" in ws and abi.find("W3C_PRIVADO") > abi.find("W3C_AUTOLLENA") > 0, "W3C_PRIVADO, al final de la lista")
ck("if (!s_priv && wh_apuntable(p->url))" in br, "en privado no hay historial")
ck(re.search(r"static void ses_guarda\(void\)[^\n]*\n\{\n    if \(s_priv\) return;", br) is not None, "ni sesion")
ck("    s_cl_seq = sq; if (!sq) return;\n    if (s_priv) return;" in br, "ni se ofrece guardar contrasenas")
ck("if (s_priv) priv_sale(p, 0);" in br, "cerrar la ventana acaba el modo privado")
ck("nc_entra_privado(&s_cer);" in br and "nc_sale_privado(&s_cer, tab_suelta);" in br and "s_cerr" not in br,
   "las pestanas cerradas en privado van en su lista y no se pueden reabrir despues (942; la logica, en test_privado_cerradas_942.c)")
# SOMA_943_PRIVADO_SEGURO: sin la copia entera de lo normal no se entra (ni se borra nada)
i_ret = c.find("return g_priv;")
ck("if (!g_priv_ckn || g_priv_st.err)" in c and 0 <= i_ret < c.find("wn_cookie_clear();"), "943: sin guardar lo normal no se borra nada")
ck("if (!priv_motor(p, 1)) {" in br and "return m == on;" in br and "return wp_privado(p, on) == on;" in br, "943: el navegador no entra si el motor no pudo")
i_e = br.find("static void priv_entra(")
ck(0 <= br.find("if (!priv_motor(p, 1))", i_e) < br.find("s_priv_tabs[i] = s_tabs[i]", i_e), "943: se comprueba antes de apartar las pestanas")
ck("if (s_priv) { int32_t a1[1] = { 1 }" in br, "si el proceso del motor se reinicia, se vuelve a apartar lo normal")
ck("keyboard_ctrl_held() && keyboard_shift_held()) { q_push(J_PRIVADO, !s_priv" in br, "Ctrl+Mayus+N")
ck('"Abrir enlace en modo privado"' in br and '"Salir del modo privado"' in br, "en el menu del boton derecho")
ck("if (s_priv) ww -= PRIV_W + 8;" in br, "las pestanas dejan sitio a la pastilla")
print("test_privado_831: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
