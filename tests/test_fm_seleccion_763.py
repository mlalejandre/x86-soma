#!/usr/bin/env python3
# SOMA_763_SELECCION_MULTIPLE: Archivos usa la seleccion de varios (fm_sel.h). Prueba de fuente: las marcas se dibujan, el clic
# mira Ctrl y Mayus, el teclado sigue las teclas de siempre (y las letras ya no son ordenes: saltan al nombre), copiar, cortar y
# eliminar valen para todos los marcados, el portapapeles admite varias rutas y Esc deja solo el foco.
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


fm = lee("src/apps/fm.c")
ck('#include "fm_sel.h"' in fm, "fm.c usa fm_sel.h")
ck("uint8_t  marca;" in fm and "it->marca = 0;" in fm, "cada elemento lleva su marca (y se limpia al listar)")
ck(fm.count("int sel = (it->marca & 1) != 0") == 2, "lista y cuadricula pintan todos los marcados")
clic = funcion(fm, "int fm_handle_click(")
ck("keyboard_ctrl_held()" in clic and "keyboard_shift_held()" in clic and "fms_clic(" in clic, "el clic mira Ctrl y Mayus")
ck("FMI->banda = 1" in clic, "un clic en un hueco empieza el rectangulo")
ck("FMI->colapsa = idx" in clic, "un clic sobre el grupo lo deja (para arrastrarlo) y al soltar queda uno")
raton = funcion(fm, "int fm_mouse_de(")
ck("fm_banda_mueve(&L, mx, my)" in raton and "FMI->colapsa" in raton, "el raton mueve el rectangulo y colapsa al soltar")
ck("if (file_list[idx].marca & 1) fm_foco(idx); else fm_set_sel(idx);" in raton, "el clic derecho sobre el grupo no lo deshace")
tecla = funcion(fm, "void fm_handle_key(char c) {")
ck("keyboard_last_mods()" in tecla and "fms_mueve(" in tecla, "las flechas con Mayus y Ctrl")
ck("fms_todo(" in tecla, "Ctrl+A")
ck("fms_salta(" in tecla, "teclear salta al nombre")
for viejo in ("c == 'n' || c == 'N'", "c == 'f' || c == 'F'", "c == 'e' || c == 'E'", "c == 'd' || c == 'D'", "c == 'r' || c == 'R'"):
    ck(viejo not in tecla, "la letra ya no es una orden: " + viejo)
ck("c == 4 && ext" in tecla and "c == 14" in tecla and "c == 18" in tecla, "Supr, Ctrl+N y Ctrl+R")
ck("fm_n_sel() > 1" in funcion(fm, "int fm_escape(void) {"), "Esc deja solo el foco")
ck("fm_n_sel() > 1" in funcion(fm, "int fm_clip_op(int op) {") and '"\\n"' in funcion(fm, "int fm_clip_op(int op) {"), "copiar y cortar: todas las rutas, una por linea")
ck("int nsel = fm_n_sel();" in funcion(fm, "static void fm_ask_delete(void) {") and "nsel > 1" in funcion(fm, "static void fm_ask_delete(void) {"), "eliminar: todos")
ck("FM_MODAL_DELETE_CONFIRM && fm_n_sel() > 1" in fm, "la confirmacion borra todos")
ck("elementos seleccionados" in fm, "el panel de detalles resume la seleccion")
ck("case FMI_REN: return (it && it->store != ST_VIRT) || fm_n_sel() > 1;" in fm, "renombrar: uno o varios a la vez (769)")
ck('"Ctrl+R", FMI_REN' in fm and '"Ctrl+N", FMI_NFOL' in fm, "el menu ensena las teclas nuevas")

cl = lee("src/ui/clipboard.c")
ck("n > CLIP_FILE_MAX" in cl and "n > 200" not in cl, "el portapapeles admite muchas rutas")
inc = lee("src/apps/fm_trabajo.inc")
ck("copia[i] == '\\n'" in inc, "pegar entiende varias rutas (762)")
mk = lee("Makefile")
ck("tests/test_fm_sel_763.c" in mk, "la prueba de fm_sel.h esta en make test")

print("test_fm_seleccion_763: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
