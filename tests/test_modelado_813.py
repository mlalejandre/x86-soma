#!/usr/bin/env python3
# SOMA_813_MODELADO_3D: Modelado 3D enganchado en el escritorio (ventana, raton, teclado, tic, icono, Inicio, borde vivo, barra de
# estado), en los archivos (abrir, doble clic, arrastrar), en el orbe (orquesta.c, antes que los archivos) y en la compilacion; y
# que el nucleo 3D no usa coma flotante (el nucleo se compila con -mgeneral-regs-only). Prueba de fuente.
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


gui = lee("src/ui/gui.c")
ck("APP_MODELADO   /* SOMA_813_MODELADO_3D" in gui, "la aplicacion en enum app_mode")
ck(gui.find("APP_DESCARGAS  /*") < gui.find("APP_MODELADO   /*"), "al final del enum (no mueve las demas)")
ck('#include "m3d_gui.h"' in gui, "su cabecera")
ck("if (a == APP_MODELADO) return 1;" in gui, "Esc la atiende ella")
ck("case APP_MODELADO:       return 1000u;" in gui, "ancho minimo")
ck("m3d_gui_clip_op(op)" in gui, "copiar y pegar")
for f in ("m3d_gui_tick()", "m3d_gui_mouse(", "m3d_gui_click(", "m3d_gui_key("):
    ck(f in gui, "el bucle del escritorio llama a %s" % f)
i = gui.find("m3d_gui_tick()")
ck(gui.rfind('VRM("el tic de Descargas")', 0, i) > 0 and gui.find('VRM("el tic de Modelado 3D")', i) > 0, "su tic entre dos marcas (811)")
ck('VRM("los tics de Calculadora, Minero, VPN y SSH")' in gui, "la marca siguiente ya no nombra Descargas")

abrir = lee("src/ui/gui_abrir.c")
ck('case APP_MODELADO: return "Modelado 3D";' in abrir, "su nombre (Monitor, avisos)")
ck("void gui_open_modelado(const char *ruta)" in abrir and "m3d_gui_abre(ruta)" in abrir, "gui_open_modelado abre la ventana y el archivo")
ck("void gui_open_modelado(const char *ruta);" in lee("src/ui/gui.h"), "declarada en gui.h")
fot = lee("src/ui/gui_fotograma.c")
ck("case APP_MODELADO:      m3d_gui_render(" in fot and "*v = m3d_gui_version();" in fot, "se pinta y tiene version (copias, 546)")
ck("a == APP_DESCARGAS || a == APP_MODELADO) return 1;" in fot, "copia de su cuerpo")
ck("case APP_MODELADO:     m3d_gui_init();" in fot and "if (app == APP_MODELADO) mh = 660u;" in fot, "se inicia al abrir y nace alta")
ck("app == APP_WIKI || app == APP_MODELADO || app == APP_NEOEST) && cur_w > 400u" in fot, "nace grande")
ck('case APP_MODELADO:       title = "Modelado 3D";' in lee("src/ui/gui_ventanas.c"), "titulo de la ventana")
ck('EXT("s3d") || EXT("obj") || EXT("stl")) gui_open_modelado(ruta)' in lee("src/ui/gui_ventanas.c"), "abrir (orden y doble clic en la Terminal)")
ck("case APP_MODELADO:       return m3d_gui_ocupada();" in lee("src/ui/gui_borde.c"), "borde vivo mientras la IA disena")
hz = lee("src/ui/gui_horizonte.c")
ck("m3d_ia_estado() == 1" in hz and "Modelado 3D" in hz, "la barra dice que la IA disena")
ico = lee("src/ui/gui_iconos.c")
ck("#define HER_DOCK_ITEM_COUNT 44" in ico and '"MODELADO", APP_MODELADO' in ico and "case ICON_MODELADO:" in ico, "icono (vectorial) y lanzador")
ck("ICON_MODELADO = 39" in lee("src/icons/icons.h"), "su numero de icono")
cat = lee("src/ui/horizonte_catalogo.h")
ck('{ "MODELADO", "Modelado 3D",' in cat and "blender" in cat, "en Inicio (Crear), se encuentra por 3d y blender")
ck("MODELADO     APP_MODELADO" in lee("tests/hz_inventario_468.txt"), "en el inventario del escritorio")
arr = lee("src/ui/gui_arrastre.c")
ck('case APP_MODELADO:       return arr_todas("s3d obj stl"' in arr and "case APP_MODELADO:   gui_open_modelado(r);" in arr, "acepta lo que se suelta")
fm = lee("src/apps/fm.c")
ck('fm_has_ext(it->name, "s3d") || fm_has_ext(it->name, "obj") || fm_has_ext(it->name, "stl")) {' in fm and 'return "Modelo 3D";' in fm, "Archivos los abre y los llama Modelo 3D")
orq = lee("src/agent/orquesta.c")
i, j = orq.find("m3d_ia_quiere(mision)"), orq.find("ar_accion_archivo(mision, &q)")
ck(0 < i < j, "el orbe: antes que las rutas de archivos")
mk = lee("Makefile")
ck("$(BUILD)/m3d.o $(BUILD)/m3d_vista.o $(BUILD)/m3d_ia.o $(BUILD)/m3d_gui.o" in mk, "se compila en el nucleo")
ck("tests/test_m3d_813.c" in mk, "su prueba del anfitrion")
# sin coma flotante en el nucleo 3D
for f in ("m3d.c", "m3d_vista.c", "m3d_ia.c", "m3d_gui.c", "m3d.h", "m3d_vista.h"):
    t = re.sub(r"/\*.*?\*/", "", lee("src/apps/" + f), flags=re.S)
    ck(not re.search(r"\b(float|double)\b", t), "%s sin float ni double" % f)
ia = lee("src/apps/m3d_ia.c")
ck("una linea que empiece por NOTA:" in ia and "pos es el CENTRO" in ia and "flota=si" in ia, "lo que se le dice al modelo")
ck("thread_create(\"modelado_ia\"" in ia, "la IA en su hilo (la ventana no se para)")
ck("SOMA_813_MODELADO_3D" in gui and "SOMA_813_MODELADO_3D" in lee("src/apps/m3d.h"), "marca del parche")

print("test_modelado_813: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
