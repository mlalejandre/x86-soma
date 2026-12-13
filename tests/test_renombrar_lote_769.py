#!/usr/bin/env python3
# SOMA_769_RENOMBRAR_LOTE: renombrar varios a la vez en Archivos (prueba de fuente). Los nombres los prueba
# tests/test_fm_lote_769.c; la prueba con el raton en QEMU es tests/prueba_lote_769.py.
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
lo = lee("src/apps/fm_lote.inc")
ck('#include "fm_lote.inc"' in fm and '#include "fm_lote.h"' in lo, "fm.c incluye lo nuevo")
ck("FM_MODAL_LOTE" in fm and "lote_otro[128]" in fm, "el dialogo y su segundo campo")
ren = funcion(fm, "static void fm_ask_rename(void)")
ck("fm_n_sel() > 1) { fm_ask_lote(); return; }" in ren, "Renombrar con varios abre el de lote")
ck("case FMI_REN: return (it && it->store != ST_VIRT) || fm_n_sel() > 1;" in fm, "el menu deja renombrar varios")
ck('"Renombrar en lote..."' in fm, "y lo dice")
ck("if (it || fm_n_sel() > 1) fm_ask_rename();" in fm, "Ctrl+R con varios")
rev = funcion(lo, "static int fm_lote_revisa(void)")
ck("fm_valid_name(n)" in rev and "fml_igual(nuevos[j], n)" in rev and "!(file_list[o].marca & 1)" in rev,
   "no deja nombres malos, repetidos ni que choquen con otro de la carpeta")
haz = funcion(lo, "static void fm_lote_hazlo(void)")
ck("cruce" in haz and ".soma-lote-" in haz, "a->b y b->c en dos pasos")
ck("fm_undo_push(e->store | (e->is_dir ? 0x80 : 0)" in haz, "se puede deshacer, tambien carpetas")
ck("dir769 ? fm_renombra_ruta" in fm, "deshacer sabe volver a renombrar una carpeta")
ck("int rc = fm_renombra_item(it, nf);" in fm, "renombrar uno usa el mismo camino")
ck("c == 9) { fm_lote_campo(" in fm, "Tab cambia de campo")
ck("if (modal_mode == FM_MODAL_LOTE) fm_lote_revisa();" in fm, "lo que se ve se actualiza al escribir")
ck("fm_lote_click(bx, by, mw, mx, my)" in fm, "los clics del dialogo")
for f in ("src/apps/fm_lote.inc", "src/apps/fm_lote.h"):
    try:
        lee(f).encode("ascii")
        ck(True, "")
    except UnicodeEncodeError:
        ck(False, f + " solo ASCII")
print("test_renombrar_lote_769: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
