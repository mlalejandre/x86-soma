#!/usr/bin/env python3
# SOMA_762_MOTOR_ARCHIVOS: Archivos usa el motor de copiar y mover (fop.c) en segundo plano. Prueba de fuente: el pegado va por
# fm_trabajo_pega, las carpetas se pueden copiar, la ventana dibuja la tarjeta y la pregunta y les pasa el raton y las teclas, y
# fm_version cambia mientras se trabaja (si no, el escritorio no redibuja el progreso).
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
    with open(os.path.join(RAIZ, r), encoding="utf-8") as f:
        return f.read()


def funcion(src, cabecera):
    i = src.find(cabecera)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j]


fm = lee("src/apps/fm.c")
inc = lee("src/apps/fm_trabajo.inc")
fop = lee("src/apps/fop.c")

ck("Las carpetas no se pueden copiar" not in fm, "las carpetas ya se copian")
ck('#include "fm_trabajo.inc"' in fm, "fm.c incluye el trabajo")
ck("fmc_copy(" not in fm, "la copia vieja (entera en memoria, en el hilo de la ventana) ya no esta")
clip = funcion(fm, "int fm_clip_op(int op) {")
ck("fm_trabajo_pega(clip, n, dst" in clip, "pegar archivos va por el motor")
ren = funcion(fm, "void fm_render_window(")
ck("fmj_recoge();" in ren and "fmj_dibuja_tarjeta(&L);" in ren and "fmj_dibuja_pregunta(" in ren, "la ventana recoge, dibuja la tarjeta y la pregunta")
ck(ren.find("fm_draw_modal(") < ren.find("fmj_dibuja_pregunta("), "la pregunta va encima de todo")
ck("fmj_click(&L" in funcion(fm, "int fm_handle_click("), "el clic pasa primero por el trabajo")
ck("fmj_mouse(&L" in funcion(fm, "int fm_mouse_de("), "el raton tambien")
ck("fmj_tecla(c)" in funcion(fm, "void fm_handle_key(char c) {"), "las teclas tambien")
ck("fmj_tecla(27)" in funcion(fm, "int fm_escape(void) {"), "Esc cancela en la pregunta")
ver = funcion(fm, "uint32_t fm_version(void)")
ck("fmj->estado" in ver and "++fm_ver" in ver, "fm_version cambia mientras se trabaja")

ck('thread_create("archivos", fmj_hilo' in inc, "el trabajo corre en su hilo")
ck("thread_sleep(" in inc and "fmj->resp" in inc, "el hilo espera la respuesta de la pregunta")
ck("t0 < 300" in inc, "lo rapido no saca la tarjeta")
ck("fop_soma_abre(" in inc and "fop_soma_cierra(" in inc, "el contexto se abre y se cierra")
ck("FOP_D_TODOS" in inc and "Hacer lo mismo" in inc, "la casilla de hacer lo mismo con los demas")

# el motor es puro: nada del nucleo
for palabra in ("kmalloc", "kfree", "memcpy", "memset", "vfs_", "unid_", "#include \"fs.h\""):
    ck(palabra not in fop, "fop.c no usa " + palabra)
ck(re.search(r"static int elemento\(", fop) is not None and "renombra" in fop, "el motor renombra cuando puede")

mk = lee("Makefile")
ck("$(BUILD)/fop.o $(BUILD)/fop_soma.o" in mk, "el nucleo enlaza el motor")
ck("tests/test_fop_762.c" in mk and "tests/test_fop_soma_762.c" in mk, "las pruebas del motor estan en make test")

print("test_fm_trabajo_762: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
