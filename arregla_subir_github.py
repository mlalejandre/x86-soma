#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Arregla subir_github.py tras el parche 373 (se ejecuta en la raiz del proyecto, donde esta subir_github.py):

    python3 arregla_subir_github.py              cambia src/apps/web_dejavu.ttf por src/apps/web_dejavu_mat.ttf
    python3 arregla_subir_github.py --revertir   deja subir_github.py como estaba

El parche 373 (el matematico) sustituyo la fuente del navegador src/apps/web_dejavu.ttf por web_dejavu_mat.ttf (la misma
DejaVu Sans con los simbolos matematicos). subir_github.py no esta en git (.gitignore) y ningun parche lo toca, asi que
seguia exigiendo el archivo viejo: "ERROR: falta src/apps/web_dejavu.ttf". Es el unico archivo borrado o renombrado desde
la ultima subida (parche 363).
"""
import hashlib, os, shutil, sys

SCRIPT = "subir_github.py"
COPIA = "subir_github.py.antes_373"
VIEJO = "src/apps/web_dejavu.ttf"
NUEVO = "src/apps/web_dejavu_mat.ttf"
HUELLA_NUEVO = "e073ec7f69fd98d1781289342f54682d51296184539376d261fddaebad112f78"


def sal(msg, cod=1):
    print(msg)
    sys.exit(cod)


if not os.path.isfile(SCRIPT):
    sal("No encuentro %s: ejecuta esto en la carpeta del proyecto (donde ejecutas subir_github.py)." % SCRIPT)

if "--revertir" in sys.argv[1:]:
    if not os.path.isfile(COPIA):
        sal("No hay copia (%s): no hay nada que revertir." % COPIA)
    shutil.copyfile(COPIA, SCRIPT)
    os.remove(COPIA)
    sal("Revertido: %s esta como antes." % SCRIPT, 0)

# el archivo nuevo tiene que estar (si no, falta el parche 373 y el arreglo no es este)
if not os.path.isfile(NUEVO):
    sal("No esta %s: el parche 373 no parece aplicado. No toco nada." % NUEVO)
h = hashlib.sha256(open(NUEVO, "rb").read()).hexdigest()
if h != HUELLA_NUEVO:
    print("Aviso: %s no tiene la huella del parche 373 (quizas lo has cambiado tu); sigo igualmente." % NUEVO)
if os.path.exists(VIEJO):
    print("Aviso: %s existe todavia; el nucleo ya no lo usa y se puede borrar." % VIEJO)

texto = open(SCRIPT, encoding="utf-8").read()
n = texto.count(VIEJO)
if n == 0:
    n2 = texto.count("web_dejavu.ttf")
    if n2 == 0:
        print("%s no nombra web_dejavu.ttf: el error sale de otra comprobacion. Lineas con 'falta':" % SCRIPT)
        for i, l in enumerate(texto.splitlines(), 1):
            if "falta" in l:
                print("  %5d: %s" % (i, l.strip()[:150]))
        sal("Mandame subir_github.py (o esas lineas) y lo arreglo.")
    VIEJO, NUEVO = "web_dejavu.ttf", "web_dejavu_mat.ttf"
    n = n2

nuevo_texto = texto.replace(VIEJO, NUEVO)
try:
    compile(nuevo_texto, SCRIPT, "exec")
except SyntaxError as e:
    sal("El resultado no compilaria (%s): no toco nada." % e)
if not os.path.exists(COPIA):
    shutil.copyfile(SCRIPT, COPIA)
with open(SCRIPT, "w", encoding="utf-8") as f:
    f.write(nuevo_texto)
print("Hecho: %d %s de %s cambiada%s por %s (copia en %s)." % (n, "mencion" if n == 1 else "menciones", VIEJO,
      "" if n == 1 else "s", NUEVO, COPIA))
print("Ahora: python3 subir_github.py --comprobar")
