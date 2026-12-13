#!/usr/bin/env python3
# SOMA_767_BUSCAR: buscar en las subcarpetas desde Archivos. Prueba de fuente: Intro en el cuadro de busqueda lanza la busqueda en
# su hilo (fop_busca), los resultados llegan a la vista FV_BUSCA segun se encuentran (con la columna Ubicacion), Esc para y vuelve,
# el menu abre la carpeta que lo contiene, al recargar no salen los borrados y fm_version cambia mientras se busca.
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
inc = lee("src/apps/fm_trabajo.inc")
fop = lee("src/apps/fop.c")
ck("FV_BUSCA = 4" in fm, "la vista de resultados")
ck("fm_busca_lanza();" in funcion(fm, "void fm_handle_key(char c) {"), "Intro en el cuadro de busqueda busca en las subcarpetas")
ck('thread_create("buscar", fmb_hilo' in inc and "fop_busca(&fmb.o" in inc, "en su hilo, con el motor (fop_busca)")
ck("__atomic_thread_fence(__ATOMIC_RELEASE)" in inc and "__atomic_thread_fence(__ATOMIC_ACQUIRE)" in inc, "la ventana lee los resultados sin carreras")
ck("fm_busca_actualiza();" in funcion(fm, "void fm_render_window("), "los resultados aparecen al dibujar, segun llegan")
ck("fm_sort_list();" in funcion(inc, "static void fm_busca_actualiza(void)"), "al acabar se ordenan sin perder el activo")
ck("fmb_sigue(e)" in inc and "busca_mira" in funcion(inc, "static void fm_reload_busca(void)"), "al recargar no salen los borrados")
ck("fm_busca_sal()" in funcion(fm, "int fm_escape(void) {") and "fm_busca_estado(0, 0)" in funcion(fm, "int fm_escape(void) {"), "Esc para y, otra vez, vuelve")
ck("fm_view == FV_BUSCA" in funcion(fm, "static void fm_go_up(void) {"), "subir vuelve a la carpeta")
ck("FMI_UBICA" in fm and "Abrir la carpeta que lo contiene" in fm, "abrir la carpeta que lo contiene")
ck("fm_view == FV_BUSCA)" in funcion(fm, "void fm_render_window(") and "|| fm_view == FV_BUSCA);" in fm, "la columna Ubicacion en los resultados")
ck("fm_busca_ocupada() && now - ult767 >= 200" in funcion(fm, "uint32_t fm_version(void)"), "fm_version cambia mientras se busca")
ck("if (fm_view == FV_BUSCA) return;" in funcion(fm, "static void fm_hist_sync(void) {"), "los resultados no van al historial")
ck("nom[0] != '.'" in funcion(fop, "static int busca_rec("), "no entra en carpetas con punto")
ck("Intro: buscar tambi" in fm, "la barra de estado lo dice")
ck("tests/test_buscar_767.py" in lee("Makefile"), "esta prueba esta en make test")

print("test_buscar_767: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
