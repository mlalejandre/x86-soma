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
ck("llm_chat_texto(IA_SISTEMA, pet, 900, r, 4000, 300000u)" in br, "con el modelo configurado en SOMA")
ck("Contesta en espanol" in br and "respuesta no esta en la pagina, dilo" in br, "el sistema: en espanol y basandose en la pagina")
ck("(k == 1 || k == 'a' || k == 'A') && keyboard_ctrl_held() && keyboard_shift_held()" in br, "Ctrl+Mayus+A")
ck(br.find("keyboard_ctrl_held() && keyboard_shift_held()) { ia_alterna()") < br.find("/* SOMA_819_CAMPOS: Ctrl+A */"), "antes que Ctrl+A (seleccionar todo)")
ck("CM_IA_SEL" in br and "CM_IA_PAG" in br, "en el menu: sobre lo seleccionado y sobre la pagina")
ck("if (s_ia_open && g->vw > IA_W + 320) g->vw -= IA_W;" in br, "la pagina deja sitio al panel")
ck("MIX(s_ia_open); MIX(s_ia_foco); MIX(s_ia_gen); MIX(s_ia_ocupado);" in br, "entra en la huella del dibujo")
print("test_ia_828: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
