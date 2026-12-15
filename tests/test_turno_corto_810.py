#!/usr/bin/env python3
# SOMA_810_TURNO_CORTO: el agente no retiene la pantalla mas de lo necesario. Al escribir un archivo "en vivo" (el Bloc de notas lo
# teclea con el turno de pantalla cogido) son como mucho 40 pasos, sea cual sea el tamano; y mientras espera a que el navegador cargue,
# devuelve el turno (el escritorio sigue vivo). Prueba de fuente y del calculo de pasos.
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


def funcion(src, cab):
    i = src.find(cab)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j + 3]


lang = lee("src/ui/gui_lang.c")
ck("if (chunk < (len + 39u) / 40u) chunk = (len + 39u) / 40u;" in lang and "if (chunk > 200u) chunk = 200u;" not in lang, "como mucho 40 pasos")


def pasos(n, nuevo=True):
    c = 4 + n // 80
    if nuevo:
        c = max(c, (n + 39) // 40)
    else:
        c = min(c, 200)
    return (n + c - 1) // c


for n in (10, 320, 1000, 16000, 100000, 1 << 20):
    ck(pasos(n) <= 40, "un archivo de %d letras: %d pasos (antes %d)" % (n, pasos(n), pasos(n, False)))
ck(pasos(100000, False) == 500, "antes, 100 KB eran 500 pasos")
a = lee("src/ui/gui_agente.c")
r = funcion(a, "static void gui_turno_respira(uint32_t ms)\n{")
ck("g_gui_depth != 1" in r and "thread_sleep(ms); return;" in r, "solo devuelve el turno si es del agente y no anidado; si no, espera sin mas")
ck(r.find("g_gui_req = 0;") < r.find("thread_sleep(ms);\n    g_gui_req = 1;") and "!g_gui_grant" in r, "lo devuelve, espera y lo vuelve a pedir")
ck("gui_turno_acaba(0);" in r and "gui_turno_empieza(0, ra);" in r, "y la cuenta del 809 sigue bien (dos turnos)")
ab = lee("src/ui/gui_abrir.c")
ck(len(re.findall(r"browser_is_loading\(\); \+\+i\) gui_turno_respira\(10\)", ab)) == 3, "las tres esperas al navegador, sin la pantalla")
ck("browser_is_loading(); ++i) thread_sleep(10)" not in ab, "ninguna espera al navegador con la pantalla cogida")
print("test_turno_corto_810: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
