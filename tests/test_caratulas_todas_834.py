#!/usr/bin/env python3
# SOMA_834_CARATULAS_TODAS: la busqueda de caratulas ya no se para sola y caben consolas de miles de juegos. Prueba de fuente; el
# comportamiento (cortes de red, 3000 en cola, caida larga, 20000 en el indice), en tests/test_caratula_698.c.
import os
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


c = lee("src/apps/jt_caratula.c")
h = lee("src/apps/jt_caratula.h")
a = lee("src/apps/md_app.c")
j = lee("src/apps/md_juegoteca.inc")
ck("g_caida[0] = g_caida[1] = 0;" in c and "cada juego prueba otra vez los dos servidores" in c, "un servidor caido no se salta para el resto de la tanda")
ck("#define JTC_REINT 3" in c and "#define JTC_RED_SEGUIDAS 8" in c, "reintentos por juego y caida larga")
ck("g_d[g_dn++] = e; g_dreint++;" in c, "lo que falla por la red vuelve al final de la cola")
ck("*hechas = g_dhechas - g_dreint; *total = g_dn - g_dreint;" in c, "los reintentos no cuentan como juegos")
ck("#define JTC_DMAX_TOPE 32768" in h and "la cola crece" in c, "la cola crece")
ck("#define JTC_MAX     32768" in h, "indice de 32768 caratulas")
ck("#define LIB_MAX 32000" in a and "#define LIB_IMG_MAX 32768" in a and "#define LIB_PIDX 65536" in a, "biblioteca de 32000 ROM (SOMA_895) y 32768 caratulas")
ck("thread_sleep(ms)" in j and "jc_espera };" in j, "la pausa entre reintentos duerme el hilo de las caratulas, no la ventana")
ck("for (uint32_t t = 0; t < ms && !g_dcancela; t += 200)" in c, "parar corta la espera")
print("test_caratulas_todas_834: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
