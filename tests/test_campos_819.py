#!/usr/bin/env python3
# SOMA_819_CAMPOS: seleccionar, copiar, cortar y pegar dentro de los campos de texto del navegador. Prueba de fuente de lo que une
# las piezas; el pintado se prueba en tests/test_web_campos_819.c y la edicion, de punta a punta, con 'navegador campos' en QEMU.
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


dom = lee("src/apps/web_dom.h")
pg = lee("src/apps/web_page.c") + lee("src/apps/web_raton.inc")   # SOMA_970: el raton de la pagina
ph = lee("src/apps/web_page.h")
lay = lee("src/apps/web_layout.c")
br = lee("src/apps/browser.c")
sh = lee("src/agent/shell_apps.c")

ck("int32_t sel_anc;" in dom, "el ancla de la seleccion del campo, en el nodo")
ck("WPK_CORTAR = 0x112, WPK_PEGAR = 0x113" in ph, "cortar y pegar, fuera del rango de los caracteres")
m = re.search(r"static int text_edit\(struct wpage \*p, struct wnode \*n, int key, const char \*utf8, int mods\)\n\{(.*?)\n\}\n", pg, re.S)
c = m.group(1) if m else ""
ck(m is not None, "text_edit recibe los modificadores")
ck("if (mods & 1) { if (n->sel_anc <= 0) n->sel_anc = c + 1; }" in c, "Mayus + movimiento: el ancla se queda donde estaba el cursor")
ck("n->sel = key == 2 ? sa : sb" in c, "sin Mayus, la flecha deja el cursor en un extremo de lo seleccionado")
ck("memmove(buf + sa, buf + sb" in c, "borrar, escribir y pegar sustituyen lo seleccionado")
ck("if (ch < 32 && !(ch == '\\n' && multi))" in c, "al pegar en una linea, los saltos pasan a blancos")
ck("maxlength" in c[c.find("WPK_PEGAR"):], "pegar respeta maxlength")
ck("done = text_edit(p, f, key, (mods & 2) ? 0 : utf8, mods);" in pg, "wp_key pasa los modificadores")
ck("if (old) old->sel_anc = 0;" in pg, "al salir del campo se pierde su seleccion")
ck("f->sel_anc = 0; }   /* SOMA_819" in pg, "un clic en el campo quita la seleccion")
m = re.search(r"int wp_sel_text\(.*?\n\}\n", pg, re.S)
c = m.group(0) if m else ""
ck("if (es_clave(p->focus)) return 0;" in c, "una contrasena nunca se copia")
ck("if (sel_campo(p, kind, px, py))" in pg, "la seleccion del campo va antes que la de la pagina")
ck("es_clave(f)) { a = 0; b = len; }" in pg, "doble clic en una contrasena: toda (Chrome igual)")
ck("SEL_FONDO_CAMPO" in lay and "fs_a = ca * 3; fs_b = cb * 3;" in lay, "el fondo en el campo, por puntos en una contrasena")
m = re.search(r"int browser_clip_op\(int op\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("q_push(J_KEY, WPK_CORTAR" in c and "q_push(J_KEY, WPK_PEGAR" in c, "cortar y pegar en el campo de la pagina")
ck(c.find("q_push(J_COPY") < c.find("WPK_CORTAR"), "cortar copia antes de borrar")
m = re.search(r"void browser_handle_key\(char c\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck(c.find("WSEL_ALL") < c.find("if (s_url_focus) { url_key"), "Ctrl+A antes de la barra (alli selecciona la direccion)")
ck("s_url_all = 1; s_url_cur = s_url_len;" in c, "Ctrl+A en la barra: toda la direccion")
ck("int mods = (keyboard_shift_held() ? 1 : 0) | (keyboard_ctrl_held() ? 2 : 0);" in c, "las teclas llevan Mayus y Ctrl")
ck("CM_F_CUT" in br and "CM_F_PASTE" in br and "\"Seleccionar todo\"" in br, "menu del boton derecho en un campo")
ck("static int s_cm_items[20];" in br, "el menu cabe (con seleccion, imagen y enlace eran 9 de 8; SOMA_831: 20)")
ck("browser_campos_prueba" in sh and "navegador campos" in sh, "la prueba de punta a punta")
print("test_campos_819: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
