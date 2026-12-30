#!/usr/bin/env python3
# SOMA_818_SELECCION: seleccionar y copiar texto en el navegador. Prueba de fuente de lo que une las piezas: la interfaz
# (browser.c), el canal con el motor aislado (web_r3_abi.h, websvc.c) y el motor (web_page.c). La logica de la seleccion se
# prueba en tests/test_web_sel_818.c; la de punta a punta, con 'navegador seleccion' en QEMU.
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


abi = lee("src/core/web_r3_abi.h")
ws = lee("src/user/websvc.c")
br = lee("src/apps/browser.c")
pg = lee("src/apps/web_page.c")
lay = lee("src/apps/web_layout.c")
dom = lee("src/apps/web_dom.h")
sh = lee("src/agent/shell_apps.c")
gui = lee("src/ui/gui.c")

# el canal
ck("W3C_SEL," in abi and "W3C_SEL_TEXT," in abi, "las dos ordenes nuevas del motor aislado")
ck(abi.find("W3C_ZOOM,") < abi.find("W3C_SEL,"), "al final de la lista (no se mueven los numeros de las de antes)")
st = abi[abi.find("struct w3_state {"):]
ck(st.find("sel_on") < st.find("char     url[4096]"), "sel_on va antes de url (dentro de lo que cuenta state_hash)")
ck("case W3C_SEL: (void)wp_sel(P, a[0], a[1], a[2]);" in ws, "el motor aplica la orden")
ck("wp_sel_text(F, t, W3_REPLY_MAX)" in ws, "y contesta con el texto")
ck("S->sel_on = F->lay && !F->lay_busy && wl_sel_has(F->lay);" in ws, "y publica si hay seleccion")

# el motor
ck("#define WNF_SEL      0x800" in dom and "sel_gen" in dom, "la marca de los textos y la generacion")
ck("(L->d ? L->d->sel_gen : 0)" in lay, "cambiar la seleccion obliga a repintar (entra en wl_inner_gen)")
ck("sel_pinta(P, b, f, x + f->x, by);" in lay, "el fondo se pinta antes que las letras")
ck(lay.find("sel_pinta(P, b, f, x + f->x, by);") < lay.find("wf_draw(x + f->x, by, f->txt, f->len"), "antes, para que las letras queden encima")
ck("if (bx && bx->ctl)" in lay, "pulsar en un campo de formulario no empieza una seleccion de la pagina")
ck("if (!p || !p->lay || p->lay_busy) return 0;" in pg, "nunca con una maquetacion a medias")

# la interfaz
m = re.search(r"int browser_handle_click\(.*?\n\}\n", br, re.S)
c = m.group(0) if m else ""
ck("s_clicks >= 3 ? 1 : s_clicks + 1" in c, "uno, dos o tres clics (el cuarto vuelve a uno)")
ck("WSEL_PARA" in c and "WSEL_WORD" in c and "WSEL_START" in c, "triple clic: parrafo; doble: palabra; uno: el ancla")
ck("keyboard_shift_held() && sel_hay(p)" in c, "Mayus+clic alarga la seleccion")
ck(0 <= c.find("q_push(J_RATON") < c.find("q_push(J_SEL, "), "el clic de la pagina va antes (sus scripts lo reciben igual)")
m = re.search(r"void browser_mouse\(.*?\n\}\n", br, re.S)
c = m.group(0) if m else ""
ck("ddx * ddx + ddy * ddy > 16" in c, "el arrastre empieza pasados 4 px (un clic con temblor no selecciona)")
ck("wp_scroll_by(p, 0, borde)" in c, "pasado el borde de la vista, la pagina se desplaza")
ck("s_sel_ext = 1" in c and "set_cursor(CURSOR_TEXT)" in c, "el arrastre se agrupa (lo ultimo) y el puntero es de texto")
ck("if (s_sel_ext) { s_sel_ext = 0; sel_cmd(s_pg, WSEL_EXTEND" in br, "el trabajador aplica solo la ultima posicion")
m = re.search(r"void browser_handle_key\(char c\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("q_push(J_COPY" in c and "WSEL_ALL" in c, "Ctrl+C copia y Ctrl+A selecciona todo")
ck(c.find("if (s_url_focus) { url_key") < c.find("q_push(J_COPY"), "en la barra de direcciones, las teclas son suyas")
ck("!campo_activo(s_pg)" in c, "en un campo de texto de la pagina, tambien")
ck("CM_COPY_SEL" in br and "CM_SEARCH_SEL" in br and "cm_busca_sel" in br, "el menu del boton derecho: Copiar y Buscar en la web")
ck("Buscar \\342\\200\\234" in br, "la etiqueta lleva lo seleccionado entre comillas")
ck("#define SEL_COPIA_MAX CLIP_TEXT_MAX" in br, "lo copiado cabe en el portapapeles")
ck('"Texto copiado"' in br, "y se avisa")
m = re.search(r"case APP_WEB_BROWSER: \{(.*?)\n    case APP_TERMINAL_SHELL", gui, re.S)
ck(m and "browser_clip_op(op)" in m.group(1) and "todav" not in m.group(1), "Ctrl+C/X/V del escritorio llegan al navegador (antes: 'todavia no esta disponible')")
m = re.search(r"int browser_clip_op\(int op\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck(c.find("if (s_url_focus)") < c.find("sel_hay(s_pg)"), "copiar: primero la direccion si se edita, luego lo seleccionado")
ck("browser_handle_key(ch)" in c, "pegar sigue escribiendo en el campo activo")
ck("browser_sel_prueba" in sh and "navegador seleccion" in sh, "la prueba de punta a punta: 'navegador seleccion'")

print("test_seleccion_818: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
