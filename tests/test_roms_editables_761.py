#!/usr/bin/env python3
# SOMA_761_ROMS_EDITABLES: en la carpeta de ROM de las Consolas (/modelos/roms) se puede renombrar, borrar, mover,
# pegar y guardar como en Mi unidad. Prueba de fuente: Archivos ya no mira usuario_ruta_escribible a pelo (no conoce
# /modelos/roms) y el dialogo de guardar acepta la carpeta de ROM.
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


fm = lee("src/apps/fm.c")
defi = re.search(r"static int fm_escribible\(const char \*p\) \{([^}]*)\}", fm)
ck(defi is not None, "fm.c define fm_escribible")
if defi:
    cuerpo = defi.group(1)
    ck("usuario_ruta_escribible(p)" in cuerpo and "fm_ed_es_roms(p)" in cuerpo and "fm_ed_ruta_ok(p)" in cuerpo,
       "fm_escribible = Mi unidad/tmp/usb o la carpeta de ROM sin '..'")
fuera = fm.replace(defi.group(0), "") if defi else fm
ck("usuario_ruta_escribible(" not in fuera, "fm.c solo usa usuario_ruta_escribible dentro de fm_escribible")
ck(fm.count("fm_escribible(") >= 6, "mover, borrar y pegar miran fm_escribible")
borra = re.search(r"static void fm_delete_item\([^)]*\) \{(.*?)\n\}", fm, re.S)
ck(borra is not None and "fm_escribible(path)" in borra.group(1), "borrar en la carpeta de ROM")
mueve = re.search(r"static int fm_move_ram\([^)]*\) \{(.*?)\n\}", fm, re.S)
ck(mueve is not None and "fm_escribible(from)" in mueve.group(1) and "fm_escribible(to)" in mueve.group(1),
   "renombrar y mover en la carpeta de ROM")
pega = fm[fm.find("if (kind == FMC_KIND_FILE)"):]
pega = pega[:pega.find("} else if (kind == FMC_KIND_IMAGE)")]
# SOMA_762_MOTOR_ARCHIVOS: pegar va por el motor (fop.c), que copia y borra si no se puede renombrar entre volumenes
ck("fm_trabajo_pega(" in pega, "cortar y pegar entre Mi unidad y la carpeta de ROM: por el motor de archivos")
soma = lee("src/apps/fop_soma.c")
ck("usuario_ruta_escribible(p) || (fm_ed_es_roms(p) && fm_ed_ruta_ok(p))" in soma, "el motor deja escribir en los mismos sitios que Archivos")

acc = lee("src/core/acceso.c")
cuerpo = acc[acc.find("int acceso_ruta_ok("):]
cuerpo = cuerpo[:cuerpo.find("\n}")]
ck('"/modelos/roms"' in cuerpo, "acceso_ruta_ok admite /modelos/roms (Bloc y Archivos la abren)")

sd = lee("src/apps/savedlg.c")
ck("usuario_ruta_escribible(path) || acceso_ruta_ok(path)" in sd, "el dialogo de guardar acepta la carpeta de ROM")

print("test_roms_editables_761: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
