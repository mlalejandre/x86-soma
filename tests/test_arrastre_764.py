#!/usr/bin/env python3
# SOMA_764_ARRASTRAR: arrastrar y soltar. Prueba de fuente: el escritorio se queda con el raton mientras se arrastra (y la
# aplicacion de origen no), la tarjeta se dibuja al final de cada fotograma, al soltar la ventana de destino pasa al frente y lo
# recibe; Archivos empieza el arrastre al moverse 6 px con el boton pulsado, acepta carpetas (de la lista, de la barra lateral o
# la que se ve), no deja soltar una carpeta dentro de si misma y lo pega con el motor del 762.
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
arr = lee("src/ui/gui_arrastre.c")
fot = lee("src/ui/gui_fotograma.c")
fm = lee("src/apps/fm.c")
h = lee("src/ui/gui_arrastre.h")

ck('#include "gui_arrastre.c"' in gui and "static void arr_dibuja(void);" in gui, "gui.c incluye el arrastre")
i = gui.find("if (arr_activo()) {")
ck(i > 0 and i < gui.find("if (m_dx != 0 || m_dy != 0) {"), "mientras se arrastra, el escritorio lleva el raton antes que nadie")
bloque = gui[i:i + 1400]   # SOMA_765: el bloque crece (repinta el Terminal)
ck("arr_suelta();" in bloque and "arr_mueve();" in bloque and "continue;" in bloque, "mover y soltar, sin pasar por la aplicacion")
ck("arr_dibuja();" in funcion(fot, "static void her_refresh_all_real(void)\n{"), "la tarjeta, al final de cada fotograma")
ck("her_bring_to_front(dest)" in funcion(arr, "static void arr_suelta(void)"), "al soltar, la ventana de destino pasa al frente")
ck("fm_arr_suelta(" in arr and "fm_arr_destino(" in arr, "Archivos como destino")
ck("t - g_arr.ult < 16u" in arr, "como mucho un fotograma cada 16 ms")
ck("fb_damage(" in arr, "con el modo eco se marca donde estuvo y donde esta la tarjeta")
ck("arr_copia(" in h and "static inline int arr_copia" in h, "copiar o mover: arr_copia (puro)")
ck("fop_soma_mismo_disco(" in arr and "fop_soma_escribible(" in arr, "el mismo disco mueve; lo que no se puede cambiar se copia")

ck('#include "gui_arrastre.h"' in fm, "fm.c usa el arrastre")
ck("dx * dx + dy * dy > 36" in fm and "fm_arr_empieza(" in fm, "Archivos empieza a arrastrar al moverse 6 px")
emp = funcion(fm, "static void fm_arr_empieza(int idx) {")
ck("arr_empieza(ARR_RUTAS" in emp and "marca & 1" in emp, "arrastra lo seleccionado (o lo pulsado)")
des = funcion(fm, "int fm_arr_destino(")
ck("side_rows[sh].kind == 1" in des and "file_list[idx].is_dir" in des and "current_folder" in des, "suelta en una carpeta de la lista, de la barra o en la que se ve")
ck("fm_arr_contiene(" in des and "fop_soma_escribible(d)" in des, "ni dentro de si misma ni donde no se puede escribir")
ck("fm_arr_todas_en(" in des, "soltar en la misma carpeta (sin Ctrl) no hace nada")
ck("fm_trabajo_lanza(" in funcion(fm, "void fm_arr_suelta("), "lo pega el motor del 762 (en segundo plano)")
ck("FMI->arr_sobre == idx" in fm and "FMI->arr_lado == i" in fm and "FMI->arr_aqui" in fm, "resalta donde caeria")

mk = lee("Makefile")
ck("tests/test_arrastre_764.py" in mk, "esta prueba esta en make test")

print("test_arrastre_764: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
