#!/usr/bin/env python3
# SOMA_828_IA: "Preguntar a SOMA" sobre la pagina en el navegador. Prueba de fuente; de punta a punta: 'navegador ia' en QEMU
# (con un modelo falso: no hace falta red ni clave).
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
lay = lee("src/apps/web_layout.c")
ck("int wl_texto_vis(struct wlay *L" in lay and "t.todo = 1;" in lay, "el texto visible, en orden de lectura (el mismo recorrido que copiar)")
ck('thread_create("navegador_ia", ia_hilo, a)' in br, "el modelo contesta en un hilo propio: ni el escritorio ni el trabajador esperan")
ck("if (!q || !q[0] || s_ia_ocupado) return 0;" in br, "una pregunta a la vez")
ck("char texto[24 * 1024];" in br, "como mucho 24 KB de la pagina en la peticion")
ck("llm_chat_hist(IA_SISTEMA, m, nm, 0, 0, 0, r, IA_VIVO_R, 300000u, &s_ia_para)" in br, "con el modelo configurado en SOMA, a la vista y se puede parar (SOMA_1035)")
ck("llm_vivo_pon(&s_ia_v); s_ia_viva = p->i;" in br and "llm_vivo_pon(0); s_ia_viva = -1;" in br, "la respuesta se ve mientras llega")
ck("s_ia[k].pag == s_ia[p->i].pag && s_ia[k].estado == 1" in br, "la conversacion es la de esta pagina")
ck("in_r(mx, my, g.vx + g.vw, g.vy, (int)(win_x + win_w) - g.vx - g.vw, g.vh)) { ia_rueda(rueda_px(wheel, 54));" in br, "la rueda sobre el panel mueve el panel")
ck("Contesta en espanol" in br and "respuesta no esta en la pagina, dilo" in br, "el sistema: en espanol y basandose en la pagina")
ck("(k == 1 || k == 'a' || k == 'A') && keyboard_ctrl_held() && keyboard_shift_held()" in br, "Ctrl+Mayus+A")
ck(br.find("keyboard_ctrl_held() && keyboard_shift_held()) { ia_alterna()") < br.find("/* SOMA_819_CAMPOS: Ctrl+A */"), "antes que Ctrl+A (seleccionar todo)")
ck("CM_IA_SEL" in br and "CM_IA_PAG" in br, "en el menu: sobre lo seleccionado y sobre la pagina")
ck("if (s_ia_open && g->vw > IA_W + 320) g->vw -= IA_W;" in br, "la pagina deja sitio al panel")
ck("MIX(s_ia_open); MIX(s_ia_foco); MIX(s_ia_gen); MIX(s_ia_ocupado);" in br, "entra en la huella del dibujo")
print("test_ia_828: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
