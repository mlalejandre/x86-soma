#!/usr/bin/env python3
# SOMA_772_DOCK: el dock de la esquina (prueba de fuente). Las cuentas las prueba tests/test_dock_772.c; la prueba con el raton
# en QEMU es tests/prueba_dock_772.py.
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


gui = lee("src/ui/gui.c")
dk = lee("src/ui/gui_dock.c")
fo = lee("src/ui/gui_fotograma.c")
ar = lee("src/ui/gui_arrastre.c")
pa = lee("src/ui/gui_panel.c")
ve = lee("src/ui/gui_ventanas.c")
ck('#include "gui_dock.c"' in gui, "se compila con el escritorio")
ck("hz_tema_shell(); dock_dibuja(" in fo and "dock_dibuja(fb_get_width(), fb_get_height()); arr_dibuja();" in fo,
   "encima de las ventanas, y tambien sin ventanas")
ck("m_left_click && dock_clic(" in gui and "dock_suelta(mouse_x, mouse_y, cur_w, cur_h)" in gui, "el clic (al soltar)")
ck("dock_mueve(mouse_x, mouse_y, mouse_left_held(), cur_w, cur_h)" in gui and "dock_tick()" in gui, "el raton y cada vuelta")
ck("dock_clic_derecho(mx, my, W, H)" in lee("src/ui/gui_horizonte.c"), "su menu con el clic derecho")
ck("{ 2, 3, 1 }" in dk and "DOCK_SI_TAPA" in dk, "Internet, Archivos y Terminal; se oculta si una ventana lo tapa")
ge = funcion(lee("src/ui/dock_geom.h"), "static inline void dock_geom(")
ck("barra_arriba ? H - g->h : 0" in ge and "g->x = W - g->w;" in ge, "en la esquina derecha opuesta a la barra (SOMA_794_DOCK_SOLAPA: pegada a los bordes)")
mi = funcion(ar, "static void arr_mira(int32_t x, int32_t y)")
ck("dock_arr_mira(g_arr.tipo" in mi and "ARR_DEST_QUITAR" in mi, "soltar en el dock, o un lanzador fuera para quitarlo")
su = funcion(dk, "static void dock_arr_suelta(int tipo, const char *datos, uint32_t n)")
ck("pap_mueve(r, m, sizeof m)" in su and "arr_entrega(app)" in su and "dock_pon(dock_it" in su,
   "a la Papelera, abrir con la aplicacion o anadir un lanzador")
ck("hzp_fila_app(&P, lista_x0, lista_y0)" in pa and "dock_arrastra_app(k, 0)" in pa, "desde el menu de SOMA")
ck("dock_escribe(b, n, sizeof b)" in ve and "dock_lee_linea(l, e)" in ve, "se guarda en /etc/escritorio.conf")
ck("Ocultar autom\\303\\241ticamente" in dk and "Ocultar si una ventana lo tapa" in dk and "Siempre visible" in dk, "los tres modos")
ck("DOCK_ANIM_MS 180u" in dk and "t - ult < (dock_borde ? 15u : 120u)" in dk, "poco gasto: animacion corta y mirar pocas veces (SOMA_945: en el borde, mas)")
ck("pap_vacia(" in funcion(dk, "static void dock_vacia(void)"), "vaciar la Papelera (preguntando)")
fo794 = funcion(dk, "static void dock_forma(")
ck("hz_cj_curva(x, yb, -1, !abajo" in fo794 and "HZ_BARRA_FONDO" in fo794, "SOMA_794_DOCK_SOLAPA: la solapa, del color de la barra con las curvas de la union")
ck("dock_pestana(&g" in funcion(dk, "static void dock_dibuja_(uint32_t W, uint32_t H)\n{"), "SOMA_794_DOCK_SOLAPA: escondida, la pestana")
for f in ("src/ui/gui_dock.c", "src/ui/dock_geom.h"):
    try:
        lee(f).encode("ascii")
        ck(True, "")
    except UnicodeEncodeError:
        ck(False, f + " solo ASCII")
print("test_dock_772: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
