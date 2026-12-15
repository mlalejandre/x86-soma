#!/usr/bin/env python3
# SOMA_812_CEDER_QUIEN: cuando el escritorio cede la CPU tras un fotograma (thread_yield), lo que tarda en volver se cuenta aparte
# en 'escritorio latencia' y, del rato mas largo, se dice que hilo uso mas CPU mientras. Prueba de fuente y de la eleccion del hilo.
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
sh = lee("src/agent/shell_apps.c")
i = gui.find("    while (1) {\n        {   /* SOMA_800_ESCRITORIO_MEDIR")
j = gui.find("    gui_espera_tcb = 0;", i)
bucle = gui[i:j]
ck(i > 0 and j > i, "el bucle del escritorio")
ck("thread_yield()" not in bucle, "el bucle ya no cede la CPU sin contarlo")
ck(bucle.count("her_cede()") >= 3, "los tres sitios donde cedia, contados (hay %d)" % bucle.count("her_cede()"))
ck("VL_VUELCA, VL_CEDE, VL_RESTO, VL_N" in gui, "una parte propia de la vuelta")
ck('"cediendo la CPU a otros hilos", "el resto' in gui, "con su nombre, en el mismo orden")
ck("her_vl[VL_CEDE]" in gui and "fb_vol_ciclos - her_vl_vol0 + her_vl[VL_CEDE]" in gui, "el reparto de 811 no lo cuenta dos veces")
m = re.search(r"static void her_cede\(void\)\n\{(.*?)\n\}\n", gui, re.S)
ck(m is not None, "her_cede")
c = m.group(1) if m else ""
ck(c.find("thread_snapshot(her_cd_a") < c.find("thread_yield()") < c.find("thread_snapshot(her_cd_b"), "foto de los hilos antes y despues")
ck("ms <= gui_cede_max_ms) return;" in c, "la segunda foto solo para un rato mas largo que el apuntado")
ck("her_cd_b[i].tid == yo->tid" in c, "el propio escritorio no cuenta")
ck("'i' && her_cd_b[i].name[1] == 'd'" in c, "los hilos idle no cuentan")
ck("gui_cede_hilo" in sh and "ceder la CPU tras un fotograma" in sh and "gui_cede_n = gui_cede_lentos" in sh.replace("gui_cede_max_ms = gui_cede_n", "gui_cede_n"),
   "escritorio latencia lo dice y lo pone a cero")
ck("SOMA_812_CEDER_QUIEN" in gui and "SOMA_812_CEDER_QUIEN" in sh, "marca del parche")


def quien(antes, despues, yo):
    a = {t: c for t, n, c in antes}
    mejor, nom = 0, None
    for t, n, c in despues:
        if t == yo or n.startswith("idle") or t not in a:
            continue
        d = max(0, c - a[t])
        if d > mejor:
            mejor, nom = d, n
    return nom


ck(quien([(1, "gui", 0), (2, "web_worker", 100), (3, "idle0", 0)], [(1, "gui", 50), (2, "web_worker", 400), (3, "idle0", 900)], 1) == "web_worker",
   "el hilo que mas ciclos sumo, sin el escritorio ni idle")
ck(quien([(2, "a", 10)], [(2, "a", 10), (4, "nuevo", 99)], 1) is None, "un hilo nacido mientras no tiene con que comparar")

print("test_ceder_812: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
