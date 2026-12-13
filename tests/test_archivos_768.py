#!/usr/bin/env python3
# SOMA_768_ARCHIVOS_AUDITORIA: Abrir con, favoritos, archivos ocultos y expulsar un USB en Archivos (prueba de fuente). La prueba
# de verdad, con el raton y dos USB en QEMU, es tests/prueba_archivos_768.py.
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
ex = lee("src/apps/fm_extra.inc")
me = lee("src/core/medios.c")
ck('#include "fm_extra.inc"' in fm, "fm.c incluye lo nuevo")
# abrir con
ck("FM_MODAL_ABRIR_CON" in fm and '"Abrir con...", 0, FMI_ACON' in fm, "Abrir con... en los menus")
ask = funcion(ex, "static void fm_ask_abrir_con(void)")
ck("fm_ac_rec = fm_ac_n" in ask and "AC_NOTAS || a == AC_CODIGO" in ask, "las aplicaciones que le van, primero; y siempre como texto")
haz = funcion(ex, "static void fm_abrir_con_hazlo(void)")
ck("fm_stage(it, p" in haz and all("gui_open_" + a in haz for a in ("notepad", "coder_file", "imgview", "paint", "pdf", "media", "browser", "documento", "hoja", "compresor", "partitura")), "abre con cada una (y lo de BIGFS, por una copia)")
ck("fm_ac_fila(by, my)" in fm and "c == 16 && fm_ac_sel > 0" in fm, "con el raton (doble clic) y con las flechas")
# ocultos
ck("fm_es_oculto(d[i].name, (d[i].attr & 0x02) != 0)" in funcion(fm, "static void fm_reload_unid(void) {"), "exFAT: punto o atributo oculto")
ck("fm_es_oculto(d[i].name, (d[i].attr & 0x02) != 0)" in funcion(fm, "static void fm_reload_usb(void) {"), "FAT tambien")
ck("fm_es_oculto(dirname, 0)" in fm and "fm_es_oculto(st.name, 0)" in fm, "RamFS y BIGFS")
ck("if (c == 8) { fm_ocultos_cambia(); return; }" in fm and '"Mostrar archivos ocultos", "Ctrl+H", FMI_OCULTOS' in fm, "Ctrl+H y el menu")
ck("fm_es_oculto(fop_base(e->ruta), 0)" in lee("src/apps/fm_trabajo.inc"), "los resultados de buscar, igual")
# favoritos
ck('"/usuario/.archivos/favoritos.txt"' in ex and "vfs_unid_mkdir(\"/usuario/.archivos\")" in ex, "se guardan en Mi unidad")
ck('"FAVORITOS"' in funcion(fm, "static void fm_side_medios(void) {") and "side_fav_ver == fm_fav_ver" in fm, "en la barra lateral, al momento")
ck("fm_fav_cambia(r)" in fm and "Quitar de favoritos" in fm, "anadir y quitar (menu y la cruz)")
ck("FM_FAV_MAX 12" in fm, "como mucho 12")
# expulsar
ck("int medios_expulsa(const char *ruta)" in me and "unid_desmontar(g_m[j].unid)" in me and "xhci_msc_sync_n(dev)" in me, "medios_expulsa desmonta el disco entero y vacia la cache")
ck("es_expulsado(disp, mi->sectors)" in me and "olvida_quitados()" in me, "no se vuelve a montar hasta quitarlo")
ck("if (!m->on) { ulk(); return -1; }" in me, "un expulsado no sale en la lista")
exp = funcion(ex, "static void fm_expulsa(const char *ruta)")
ck("fmj_activo()" in exp and "fm_goto(FV_RAM, \"/usuario\", 0)" in exp, "no se expulsa con una copia en marcha; las ventanas de dentro vuelven a Mi unidad")
ck("s->extra == 2" in fm and "fm_expulsa(r)" in fm, "el boton de expulsar en la barra lateral")
ck("int  medios_expulsa(const char *ruta) { (void)ruta; return -1; }" in me, "aarch64: no hay USB externos")
# barra lateral
ck("FMI->side_scroll" in funcion(fm, "static int side_y(const struct fl *L, int i) {") and "SOMA_768: la barra lateral" in fm, "la barra lateral se desplaza con la rueda")
ck('"Actualizar", 0, FMI_REF' in fm and '"O", FMI_ORG' not in fm, "el menu ya no ensena las letras de antes del 763")
ck("tests/test_archivos_768.py" in lee("Makefile"), "esta prueba esta en make test")

print("test_archivos_768: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
