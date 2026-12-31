#!/usr/bin/env python3
"""SOMA_928_RUEDA_UNICA: la rueda (y el deslizar con el dedo, 910, que llega como rueda) va igual en todas las aplicaciones, como
en el navegador: mouse.c da positivo = rueda hacia arriba, y arriba es ir hacia el principio (desplazamiento que baja). Noticias y
Wikipedia (y otras: Agentes, el editor de codigo, Programar, Red, Presentaciones, la memoria, el Monitor, PDF, el Maquetador,
Montaje y Ajustes) lo hacian al reves. Se busca en src/apps y src/ui cualquier desplazamiento que SUBA con la rueda positiva; los
unicos permitidos son los que cuentan desde el final o van en horizontal, cada uno con su razon."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
PERMITIDOS = {   # archivo: (trozo de la linea, por que)
    ("src/apps/calc_app.c", "g_scroll += rueda_filas(wheel, 1)"): "el historial cuenta desde abajo (lo ultimo, abajo): arriba = mas antiguo",
    ("src/apps/ssh_app.c", "g_vt.vista += rueda_filas(wheel, 3)"): "lineas hacia atras desde el final de la terminal",
    ("src/apps/neo_est_ent.inc", "g_ia_desp += rueda_px(wheel, 60)"): "la charla del ayudante cuenta desde abajo: arriba = mas antiguo",   # SOMA_1612_RUEDA_CHARLA
}
pat = re.compile(r"[A-Za-z_][\w.>\[\]-]*\s*\+=\s*rueda_(?:px|filas)\(\s*w(?:heel)?\b|=\s*[A-Za-z_][\w.\[\]]*\s*\+\s*rueda_(?:px|filas)\(\s*w(?:heel)?\b|[A-Za-z_][\w.>\[\]-]*\s*\+=\s*\(?\s*wheel\b|=\s*[A-Za-z_][\w.\[\]]*\s*\+\s*\(?\s*wheel\b|=\s*[A-Za-z_][\w.\[\]]*\s*\+\s*\(wheel\s*>\s*0")
fallos = 0; n = 0
for f in sorted(list((R / "src/apps").glob("*.c")) + list((R / "src/apps").glob("*.inc")) + list((R / "src/ui").glob("*.c"))):
    rel = str(f.relative_to(R))
    for i, l in enumerate(f.read_text(errors="replace").split("\n"), 1):
        if ("wheel" not in l and "rueda_" not in l) or not pat.search(l): continue
        if "zoom" in l: continue                                    # Ctrl + rueda: acercar
        if re.search(r"\+=?\s*\(?\s*wheel\s*<\s*0\s*\?", l): continue      # «+= wheel < 0 ? x : -x» es restar: va bien
        n += 1
        if any(rel == a and b in l for (a, b) in PERMITIDOS): continue
        fallos += 1; print(f"FALLO: {rel}:{i}: sube con la rueda hacia arriba: {l.strip()[:120]}")
for (a, b), why in PERMITIDOS.items():
    n += 1
    if b not in (R / a).read_text(): fallos += 1; print(f"FALLO: el permitido ya no esta en {a}: {b} ({why})")
nav = (R / "src/apps/web_visor.c").read_text()
n += 1
if "fija_scroll(s_scroll - rueda_px(wheel, 70))" not in nav: fallos += 1; print("FALLO: el navegador (la referencia) ya no baja con la rueda hacia abajo")
# SOMA_1304_RUEDA: nadie multiplica muescas por puntos: con el movimiento repartido en cuadros, wheel es solo el sentido
for f in sorted(list((R / "src/apps").glob("*.c")) + list((R / "src/apps").glob("*.inc"))):
    for i, l in enumerate(f.read_text(errors="replace").split("\n"), 1):
        c = re.sub(r"/\*.*?\*/", "", l)
        if re.search(r"[-+]?=\s*[^=;]*(?<![\w(])-?wheel\s*\*\s*[\w(]|scroll\s*[-+]=\s*\(?wheel\s*[<>]", c) and not re.search(r"rueda_|zoom", c): fallos += 1; print(f"FALLO: {f.name}:{i}: usa rueda_px, rueda_filas o rueda_pasos: {l.strip()[:110]}")
n += 1
print(f"{'FALLO' if fallos else 'ok '} test_rueda_928: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
