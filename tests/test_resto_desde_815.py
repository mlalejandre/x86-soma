#!/usr/bin/env python3
# SOMA_815_RESTO_DESDE: cuando la vuelta mas lenta se va en "la espera del final" (todo lo que salta al principio de la vuelta: casi
# todas las teclas y clics que atiende una aplicacion), 'escritorio latencia' dice de que tramo venia, que aplicacion estaba delante
# al empezarlo y la ultima tecla y el ultimo clic. En el OptiPlex 5090 una vuelta de 17 s salio solo como "la espera del final".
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
m = re.search(r"static void her_vr_marca\(const char \*nom\)\n\{(.*?)\n\}", gui, re.S)
c = m.group(1) if m else ""
ck(m is not None, "her_vr_marca")
ck("her_vr_desde = her_vr_prev;" in c, "cada tramo apunta de que marca venia")
ck("her_vr_app = her_vr_prev_app >= 0 ? her_vr_prev_app : (int)current_app;" in c, "la aplicacion de delante al EMPEZAR el tramo")
ck(c.find("her_vr_prev = nom;") > c.find("her_vr_desde = her_vr_prev;"), "la marca de ahora pasa a ser la de antes despues de apuntar")
ck("her_vr_m_tecla = her_vr_tecla;" in c and "her_vr_m_clic = her_vr_clic;" in c, "la ultima tecla y el ultimo clic de la vuelta")
e = re.search(r"static void her_vr_empieza\(void\)\n\{(.*?)\n\}", gui, re.S)
ck(e is not None and "her_vr_tecla = -1;" in e.group(1) and "her_vr_clic = 0;" in e.group(1), "cada vuelta empieza sin tecla ni clic")
ck("her_vr_tecla = (uint8_t)c; her_vr_tecla_app = current_app;" in gui, "se apunta cada tecla")
ck("if (m_left_click) { her_vr_clic = 1; her_vr_clic_app = current_app; }" in gui, "se apunta cada clic")
ck("gui_vr_desde = her_vr_desde;" in gui, "se guarda con la vuelta mas lenta")
for t in ('ven\\303\\255a de ', 'la \\303\\272ltima tecla: ', '"Intro"', 'hubo un clic', 'sin ventana delante'):
    ck(t in gui, "escritorio latencia lo dice: %s" % t)
ck("static char vl[1024]" in lee("src/agent/shell_apps.c"), "el texto cabe (1024)")
ck("SOMA_815_RESTO_DESDE" in gui, "marca del parche")
print("test_resto_desde_815: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
