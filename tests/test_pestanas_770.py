#!/usr/bin/env python3
# SOMA_770_PESTANAS: pestanas en Archivos (prueba de fuente). Las cuentas las prueba tests/test_fm_pestanas_770.c; la prueba
# con el raton en QEMU es tests/prueba_pestanas_770.py.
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
pe = lee("src/apps/fm_pestanas.inc")
ck('#include "fm_pestanas.inc"' in fm and '#include "fm_pestanas.h"' in fm, "fm.c incluye lo nuevo")
ck("struct fm_tab *tabs; int ntabs, tab_act" in fm, "las pestanas son de cada ventana")
ck("L->body_y = L->y + FM_TB_H + (FMI->ntabs >= 2 ? FMP_ALTO : 0)" in fm, "la tira solo con dos o mas")
ck("fm_tab_dibuja(&L, arr_aqui);" in fm and "if (fm_tab_click(&L, mx, my)) return 0;" in fm, "se dibuja y se pulsa")
ck("if (fm_tab_tecla(c, ctl, shf)) return;" in fm, "las teclas")
te = funcion(pe, "static int fm_tab_tecla(char c, int ctl, int shf)")
ck("c == 20" in te and "c == 23" in te and "'\\t'" in te and "c == 29" in te, "Ctrl+T, Ctrl+W, Ctrl+Tab y Ctrl+AvPag")
nu = funcion(pe, "static int fm_tab_nueva(const char *ruta)")
ck("kmalloc(FMP_MAX * sizeof(struct fm_tab))" in nu and "FMP_MAX" in nu, "se piden al abrir la segunda; 8 como mucho")
ck("char r[FM_PATH]; str_copy(r," in nu, "la ruta se copia antes de guardar (puede ser current_folder)")
gu = funcion(pe, "static void fm_tab_guarda(void)")
ck("fm_busca_sal()" in gu and "t->hist[i] = fm_histv[i]" in gu, "cada pestana guarda su carpeta y su historial")
ck("fm_tab_libera(fm_insts[slot])" in fm, "se liberan al cerrar la ventana")
ck('"Abrir en una pesta\\303\\261a nueva"' in fm and "if (it && it->is_dir) fm_tab_nueva(it->full_path)" in fm,
   "en el menu de una carpeta")
ck('{ "Nueva pesta\\303\\261a", "Ctrl+T", FMI_PESTANA }' in fm, "y en el del hueco")
ar = funcion(fm, "int fm_arr_destino(")
ck("tk = fm_tab_hit(&L, mx, my, &c770)" in ar and "FMI->arr_tab = tk;" in ar, "soltar sobre una pestana")
for f in ("src/apps/fm_pestanas.inc", "src/apps/fm_pestanas.h"):
    try:
        lee(f).encode("ascii")
        ck(True, "")
    except UnicodeEncodeError:
        ck(False, f + " solo ASCII")
print("test_pestanas_770: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
