#!/usr/bin/env python3
# SOMA_805_VENTANAS_DE_SOBRA: caben 24 ventanas a la vista y 32 apartadas (antes 10 y 16); cuando no cabe una mas (o una Terminal
# mas, o traer una apartada) se dice, en vez de no hacer nada; y las copias de las ventanas tienen un presupuesto (un octavo de lo que
# puede crecer el monticulo): sin sitio, esa ventana se pinta entera, como sin copias. Prueba de fuente; en QEMU,
# make banco-escritorio BANCO_ARGS="--quieto --segundos 5 --ventanas terminal,terminal,..." abre 14 y 'escritorio ventanas' las cuenta.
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


def funcion(src, cab):
    i = src.find(cab)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j + 3]


g = lee("src/ui/gui.c")
mw = re.search(r"#define HER_MAX_WINDOWS (\d+)", g)
mm = re.search(r"#define HER_MINIMIZED_MAX (\d+)", g)
mru = re.search(r"#define HZ_MRU_MAX (\d+)", lee("src/ui/horizonte_mru.h"))
ck(mw and int(mw.group(1)) >= 24, "caben al menos 24 ventanas a la vista")
ck(mm and int(mm.group(1)) >= 32, "y al menos 32 apartadas")
ck(mw and mm and mru and int(mru.group(1)) >= int(mw.group(1)) + int(mm.group(1)), "el uso reciente cabe todas (las de la vista y las apartadas)")
fo = lee("src/ui/gui_fotograma.c")
op = funcion(fo, "static void her_open_app(enum app_mode app, uint32_t cur_w, uint32_t cur_h)\n{")
i = op.find("if (her_num_windows >= HER_MAX_WINDOWS)")
ck(i >= 0 and "her_hint_msg" in op[i:i + 300], "sin sitio para otra ventana, se dice")
j = op.find("terminal_slot = her_term_alloc();")
ck(j >= 0 and "her_hint_msg" in op[j:j + 400], "sin sitio para otra Terminal, se dice")
mi = funcion(lee("src/ui/gui_minimizar.c"), "static void her_restore_minimized(int idx)\n{")
ck("her_hint_msg" in mi[:600], "traer una apartada sin sitio, se dice")
ck("kheap_max_bytes() / 8u" in fo, "las copias, como mucho un octavo de lo que puede crecer el monticulo")
st = funcion(fo, "static void her_bc_store(const struct her_win_node *win, int top, uint64_t now)\n{")
gu = funcion(fo, "static int her_ca_guarda(const struct her_win_node *win, uint64_t now)\n{")
for nom, f in (("al guardarla en la recomposicion", st), ("al ponerla de la pantalla (804)", gu)):
    k = f.find("her_bc_cabe(e, need)")
    ck(k >= 0 and k < f.find("kmalloc(need)"), "el presupuesto se mira antes de reservar, " + nom)
ck("gui_bc_memoria(&u, &t, &ss)" in lee("src/ui/gui_horizonte.c"), "escritorio ventanas dice cuanto ocupan las copias y cuantas caben")
print("test_ventanas_805: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
