#!/usr/bin/env python3
# SOMA_472_HZ_CAMPO: el catalogo del campo (src/ui/horizonte_catalogo.h) tiene una entrada por cada icono del escritorio, en el mismo
# orden y con la misma clave que her_dock_items, y cada "orden equivalente" que muestra existe de verdad en la tabla de ordenes.
import os, re, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
lee = lambda p: open(os.path.join(R, p), encoding="utf-8", errors="replace").read()
FALLOS = 0; N = 0
def ck(c, m):
    global FALLOS, N
    N += 1
    if not c:
        FALLOS += 1; print("  FALLO: " + m)
# SOMA_750_GITHUB: la orden equivalente puede llevar argumentos ("descargar lista", del 733): se comprueba su primera palabra
cat = [(c, o.split(" ")[0]) for c, o in re.findall(r'\{ "([A-Z]+)", "[^"]*", "[^"]*", "[^"]*", "([a-z_]*(?: [^"]*)?)", ', lee("src/ui/horizonte_catalogo.h"))]
m = re.search(r"her_dock_items\[HER_DOCK_ITEM_COUNT\]\s*=\s*\{(.*?)\n\};", lee("src/ui/gui_iconos.c"), re.S)
dock = re.findall(r'\{\s*ICON_[A-Z_]+\s*,\s*0x[0-9A-Fa-f]+\s*,\s*"([^"]*)"', m.group(1))
ck([c[0] for c in cat] == dock, "el catalogo no tiene las mismas claves (y en el mismo orden) que her_dock_items")
ordenes = set(re.findall(r'^    \{ "([a-z_0-9]+)",\s*cmd_', lee("src/agent/shell.c"), re.M))
for clave, orden in cat:
    if orden:
        ck(orden in ordenes, "%s: la orden '%s' no existe en la shell" % (clave, orden))
print("test_hz_catalogo_472: %d comprobaciones, %d fallos (%d entradas)" % (N, FALLOS, len(cat)))
sys.exit(1 if FALLOS else 0)
