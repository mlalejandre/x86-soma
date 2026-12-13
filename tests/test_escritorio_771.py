#!/usr/bin/env python3
# SOMA_771_ESCRITORIO: archivos en el escritorio y ordenarlos (prueba de fuente). Las carpetas de cada tipo las prueba
# tests/test_esc_orden_771.c; la prueba con el raton en QEMU es tests/prueba_escritorio_771.py.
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
ge = lee("src/ui/gui_escritorio.c")
es = lee("src/apps/escritorio.c")
ar = lee("src/ui/gui_arrastre.c")
mk = lee("Makefile")
ck('#include "gui_escritorio.c"' in gui and "$(BUILD)/escritorio.o" in mk, "se compila")
ck("esc_dibuja(cur_w, cur_h);" in lee("src/ui/gui_fotograma.c"), "los iconos, sobre el fondo")
ck("esc_clic(mouse_x, mouse_y, cur_w, cur_h);" in gui, "el clic en el escritorio vacio")
ck("esc_mueve(mouse_x, mouse_y, mouse_left_held(), cur_w, cur_h)" in gui, "el raton (resaltar y arrastrar un icono)")
ck("esc_tecla(c, fb_get_width(), fb_get_height())" in gui and "esc_tick(fb_get_width(), fb_get_height())" in gui, "teclas y cada vuelta")
ck("esc_menu(mx, my, W, H);" in lee("src/ui/gui_horizonte.c"), "el clic derecho en el escritorio da el menu")
mi = funcion(ar, "static void arr_mira(int32_t x, int32_t y)")
ck("esc_acepta_rutas(g_arr.datos, g_arr.n)" in mi and "ARR_DEST_ESCRITORIO" in mi, "se puede soltar en el escritorio")
su = funcion(ar, "static void arr_suelta(void)")
ck("esc_recibe(g_arr.datos, g_arr.n, g_arr.copia)" in su, "y se lleva a /usuario/Escritorio")
ti = funcion(ge, "static int esc_tick(uint32_t W, uint32_t H)")
ck("esc_resultado(" in ti and "esc_pregunta(nombres)" in ti, "al acabar, pregunta si se ordena")
pr = funcion(ge, "static void esc_pregunta(const char *nombres)")
ck("P.elegida == 1 && esc_ordena(nombres)" in pr, "Ordenar ordena lo recibido; si no, se queda")
me = funcion(ge, "static void esc_menu(int32_t mx, int32_t my, uint32_t W, uint32_t H)")
ck("ESCM_ORDENAR_TODO" in me and "esc_ordena(0)" in me and "hz_fondo_elige()" in me, "Ordenar el escritorio (y el fondo sigue)")
ck("esc_ordena_uno(M.item)" in me, "y ordenar uno")
ck("siempre_ambos" in es and "FOP_D_AMBOS | FOP_D_TODOS" in es, "nunca se pisa nada")
ck("fop_soma_escribible(dest)" in funcion(es, "static void ordenar(void)"), "si la carpeta de ROM no se puede, a Descargas")
ck('fm_avisa_cambio("")' in es, "las ventanas de Archivos se recargan")
ck("esc_t_lee < 2000u" in ge, "la carpeta se relee cada 2 s como mucho")
ck("int fm_abre_ruta(const char *ruta, char *out, uint32_t max)" in lee("src/apps/fm.c"), "abrir como en Archivos")
for f in ("src/ui/gui_escritorio.c", "src/apps/escritorio.c", "src/apps/escritorio.h", "src/apps/esc_orden.h"):
    try:
        lee(f).encode("ascii")
        ck(True, "")
    except UnicodeEncodeError:
        ck(False, f + " solo ASCII")
print("test_escritorio_771: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
