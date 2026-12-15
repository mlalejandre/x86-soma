#!/usr/bin/env python3
# SOMA_811_RESTO_DONDE: 'escritorio latencia' reparte "el resto" de la vuelta mas lenta en tramos con nombre (los tics de las
# aplicaciones, el raton, el teclado...) y dice el mas largo. Prueba de fuente: las marcas, que no se cuente dos veces lo que ya
# cuentan las otras partes y el arreglo del volcado al empezar 'escritorio medir'.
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
i = gui.find("    while (1) {\n        {   /* SOMA_800_ESCRITORIO_MEDIR")
j = gui.find("    gui_espera_tcb = 0;", i)
ck(i > 0 and j > i, "el bucle del escritorio")
bucle = gui[i:j]
marcas = re.findall(r'VRM\("([^"]+)"\)', bucle)
ck(len(marcas) >= 25, "al menos 25 tramos con nombre (hay %d)" % len(marcas))
ck(len(set(marcas)) == len(marcas), "cada tramo con un nombre distinto")
ck(marcas and marcas[0] == "la espera del final", "la primera marca cierra la vuelta anterior (antes de apuntar la mas lenta)")
ck(marcas and marcas[-1] == "el teclado", "la ultima marca es el teclado, antes de la espera del final")
# los tics de las aplicaciones quedan cada uno en un tramo
for t in ("contactos_gui_tick", "wiki_gui_tick", "partitura_gui_tick", "arc_gui_tick", "montaje_gui_tick", "pres_gui_tick", "md_app_tick",
          "doc_gui_tick", "coder_app_tick", "cola_tick", "hz_fondo_tick"):
    k = bucle.find(t)
    ck(k > 0 and bucle.rfind("VRM(", 0, k) > 0 and bucle.find("VRM(", k) > 0, "%s entre dos marcas" % t)
ck("VRM(\"el principio de la vuelta\")" in bucle and bucle.find("her_vr_empieza()") < bucle.find("VRM(\"el principio de la vuelta\")"),
   "el reparto empieza al principio de cada vuelta")
m = re.search(r"static void her_vr_marca\(const char \*nom\)\n\{(.*?)\n\}", gui, re.S)
ck(m is not None, "her_vr_marca")
cuerpo = m.group(1) if m else ""
ck("d > o ? d - o : 0" in cuerpo, "se quita lo que ya cuentan las otras partes (sin dar la vuelta)")
ck("her_vr_app = " in cuerpo and "current_app" in cuerpo, "se apunta la aplicacion delante (815: la de al empezar el tramo)")
ck("for (int k = 0; k < VL_VUELCA; ++k) c += her_vl[k]" in gui and "fb_vol_ciclos - her_vl_vol0" in gui, "lo contado: las partes y el volcado")
ck("gui_vr_nom = her_vr_nom;" in gui and "gui_vr_ms = escm_us(her_vr_max) / 1000u" in gui, "se guarda con la vuelta mas lenta")
ck("k == VL_RESTO && gui_vr_nom" in gui and "delante" in gui, "'escritorio latencia' lo dice")
ck("fb_vol_ciclos = 0; her_vl_vol0 = 0;" in gui, "al empezar 'escritorio medir' el volcado no sale dado la vuelta")
m2 = re.search(r"static void her_duerme_atento\(uint32_t ms\)\n\{(.*?)\n\}", gui, re.S)
ck(m2 is not None and "her_duerme(" in m2.group(1) and "thread_sleep" not in m2.group(1), "la pausa tras un fotograma caro cuenta como dormir")
ck("SOMA_811_RESTO_DONDE" in gui, "marca del parche")

# simulacion del reparto: tramos con trabajo propio y con partes ya contadas
def reparto(tramos):
    mx, nom = 0, None
    for n, total, contado in tramos:
        d = total - contado if total > contado else 0
        if d > mx:
            mx, nom = d, n
    return nom, mx


ck(reparto([("a", 50, 45), ("b", 30, 0), ("c", 200, 190)]) == ("b", 30), "el tramo con mas trabajo propio, no el que mas recompuso")
ck(reparto([("a", 10, 20)]) == (None, 0), "sin trabajo propio no se apunta nada")

print("test_resto_811: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
