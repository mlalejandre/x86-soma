#!/usr/bin/env python3
# SOMA_766_FECHAS: Archivos ensena la fecha de modificacion (columna, orden y detalles) y aguanta nombres y rutas largas: nada de
# rutas cortadas (que apuntarian a otro archivo), el nombre del dialogo se desplaza para ver el cursor y fuera el diagnostico del
# 273. Prueba de fuente.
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
ck("#define FM_PATH      512" in fm and "char     name[256];" in fm and "char modal_input[256];" in fm, "rutas de 512 y nombres de 256 bytes")
ck("uint32_t fecha;" in fm and "it->fecha = 0;" in fm, "cada elemento lleva su fecha")
uni = funcion(fm, "static void fm_reload_unid(void) {")
usb = funcion(fm, "static void fm_reload_usb(void) {")
ck("it->fecha = d[i].mtime;" in uni and "it->fecha = ((uint32_t)d[i].date << 16) | d[i].time;" in usb, "la fecha de exFAT y de FAT")
ck("fm_largo(d[i].name)" in uni and "fm_largo(d[i].name)" in usb and "fm_di_largos(" in uni, "los nombres o rutas que no caben no se ensenan (y se dice)")
ck("FM_SORT_DATE_ASC" in funcion(fm, "static int fm_cmp(") and "col == 3" in funcion(fm, "static void fm_sort_click(int col) {"), "ordenar por fecha (lo nuevo primero)")
ck('"Modificado"' in fm and "fmf_txt(it->fecha" in fm and "fmf_completa(it->fecha" in fm, "la columna y los detalles")
ck("L->has_fecha = L->main_w >= 620" in fm, "la columna sale si cabe")
ck("teclas recibidas" not in fm, "fuera el diagnostico del 273")
ck("if (cx > fw - 36) tx0 -= cx - (fw - 36);" in fm, "el nombre largo se desplaza en el dialogo")
ck("char target_file[512];" in lee("src/ui/gui.c"), "el escritorio abre rutas largas")
ck("tests/test_fm_fecha_766.c" in lee("Makefile"), "la prueba de fm_fecha.h esta en make test")

print("test_fm_largos_766: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
