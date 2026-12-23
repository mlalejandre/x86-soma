#!/usr/bin/env python3
# SOMA_1026_PANEL: el boton de SOMA en la barra del navegador y el campo de verdad de su panel. Prueba de fuente; de punta a punta, 'navegador modos'
# en QEMU (cuatro de sus comprobaciones son de esto).
import sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent; ok = mal = 0


def ck(c, m):
    global ok, mal
    if c: ok += 1
    else: mal += 1; print("FALLO:", m)


br = (R / "src/apps/browser.c").read_text(encoding="utf-8"); vz = (R / "src/ui/gui_voz.c").read_text(encoding="utf-8")
f = lambda s, n: s[s.index(n):s.index("\n}\n", s.index(n))]
ck("{ ia_alterna(); return 0; }   /* SOMA_1026_PANEL: lo mismo que Ctrl+Mayus+A */" in br and "g->ia_x = g->ub_x + g->ub_w + 6;" in br, "el boton de la barra abre el panel")
ck("tf_init(&s_ia_tf, s_ia_in, sizeof s_ia_in, 1)" in br and "s_ia_tf.prop = 1" in br, "lo que se escribe es un campo del sistema, de varios renglones")
c = f(br, "static int ia_clic(const struct geo *g, int mx, int my, int wx, int ww)\n{")
ck("tf_press(t, mx, my, keyboard_shift_held())" in c and "gui_dictado_alterna()" in c and "ia_envia()" in c, "un clic pone el cursor; el microfono y enviar")
ck("ia_campo()->dragging || tf_hit(ia_campo(), mx, my)" in f(br, "void browser_mouse("), "arrastrar selecciona")
ck("tf_clip(ia_campo(), op)" in f(br, "int browser_clip_op(int op)\n{"), "copiar, cortar y pegar van al campo si tiene el foco")
k = f(br, "void browser_handle_key(")
ck(k.index("if (suya && ia_tecla(k, u, un)) return;") < k.index("/* atajos globales */"), "las flechas del campo, antes que los atajos")
ck("if (k == 6 && !(keyboard_last_mods() & 4))" in k, "la flecha derecha no abre Buscar (da el mismo codigo que Ctrl+F)")
d = f(vz, "int gui_dictado_alterna(void)")
ck("her_voz_stop_and_transcribe()" in d and "micrec_record(16000)" in d and "her_voz_boton = 1" in d, "el boton empieza y acaba el dictado sin mantener Alt")
ck("her_voz_state == 1 ? 0 : her_voz_why_not()" in vz, "Alt mientras graba el boton no empieza otra grabacion")
print("test_panel_1026: %d bien, %d fallos" % (ok, mal)); sys.exit(1 if mal else 0)
