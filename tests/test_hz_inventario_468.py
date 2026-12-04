#!/usr/bin/env python3
# SOMA_468_HZ_RED: inventario de las aplicaciones del escritorio (red de seguridad de la serie Horizonte).
# Lee la tabla real del escritorio (her_dock_items en src/ui/gui_iconos.c) y la lista de aplicaciones (enum app_mode en src/ui/gui.c)
# y las compara con tests/hz_inventario_468.txt. Si alguien anade, quita o renombra una aplicacion sin actualizar el inventario, falla:
# asi ninguna fase de Horizonte puede dejar una aplicacion sin cubrir sin que se note.
import os
import re
import sys

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FALLOS = 0
N = 0


def ck(cond, msg):
    global FALLOS, N
    N += 1
    if not cond:
        FALLOS += 1
        print("  FALLO: " + msg)


def lee(ruta):
    with open(os.path.join(R, ruta), encoding="utf-8", errors="replace") as f:
        return f.read()


iconos = lee("src/ui/gui_iconos.c")
gui = lee("src/ui/gui.c")

# El ultimo #define HER_DOCK_ITEM_COUNT es el que vale (el archivo lo redefine con #undef en cada parche que anade una).
cuentas = [int(x) for x in re.findall(r"#define\s+HER_DOCK_ITEM_COUNT\s+(\d+)", iconos)]
ck(len(cuentas) > 0, "no encuentro HER_DOCK_ITEM_COUNT")
cuenta = cuentas[-1] if cuentas else -1

m = re.search(r"her_dock_items\[HER_DOCK_ITEM_COUNT\]\s*=\s*\{(.*?)\n\};", iconos, re.S)
ck(m is not None, "no encuentro la tabla her_dock_items")
filas = re.findall(r"\{\s*(ICON_[A-Z_]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*\"([^\"]*)\"\s*,\s*(APP_[A-Z_]+)\s*\}", m.group(1) if m else "")
ck(len(filas) == cuenta, "la tabla tiene %d filas y HER_DOCK_ITEM_COUNT es %d" % (len(filas), cuenta))

etiquetas = [f[2] for f in filas]
apps = [f[3] for f in filas]
ck(len(set(etiquetas)) == len(etiquetas), "hay etiquetas repetidas (son la clave de /etc/escritorio.conf)")
ck(len(set(apps)) == len(apps), "hay aplicaciones repetidas en la tabla")

e = re.search(r"enum app_mode\s*\{(.*?)\};", gui, re.S)
ck(e is not None, "no encuentro enum app_mode")
enum_apps = re.findall(r"\b(APP_[A-Z_]+)\b", e.group(1) if e else "")
for a in apps:
    ck(a in enum_apps, "%s esta en la tabla pero no en enum app_mode" % a)

# Aplicaciones del enum que no tienen icono: deben estar declaradas en el inventario como "sin icono" (se abren por otra via).
esperado = {}
sin_icono = set()
for linea in lee("tests/hz_inventario_468.txt").splitlines():
    linea = linea.split("#", 1)[0].strip()
    if not linea:
        continue
    partes = linea.split()
    if partes[0] == "sin_icono":
        sin_icono.add(partes[1])
    else:
        esperado[partes[0]] = partes[1]

ck(len(esperado) == len(filas), "el inventario tiene %d aplicaciones con icono y la tabla %d" % (len(esperado), len(filas)))
for et, app in zip(etiquetas, apps):
    ck(esperado.get(et) == app, "%s -> %s no coincide con el inventario (%s)" % (et, app, esperado.get(et)))
for a in enum_apps:
    if a == "APP_DESKTOP":
        continue
    ck(a in apps or a in sin_icono, "%s no tiene icono ni esta en el inventario como 'sin_icono'" % a)
for a in sin_icono:
    ck(a in enum_apps, "%s figura como 'sin_icono' pero ya no existe" % a)

print("test_hz_inventario_468: %d comprobaciones, %d fallos (%d aplicaciones con icono)" % (N, FALLOS, len(filas)))
sys.exit(1 if FALLOS else 0)
