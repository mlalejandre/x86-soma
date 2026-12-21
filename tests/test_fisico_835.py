#!/usr/bin/env python3
# SOMA_835_FISICO: la coleccion en fisico de la Juegoteca. Prueba de fuente; los datos (fechas, precios, el archivo) en
# tests/test_juegoteca_696.c.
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


h = lee("src/apps/juegoteca.h")
a = lee("src/apps/md_app.c")
j = lee("src/apps/md_juegoteca.inc")
i = lee("src/apps/md_iconos.inc")
ck("uint8_t fisico;" in h and "uint32_t compra;" in h and "int32_t precio;" in h, "fisico, fecha y precio en la coleccion")
ck('#define CONF_JT_FIS "/etc/juegoteca_fisico.txt"' in a and "jt_fis_lee(b, n)" in a and "jt_fis_escribe(b, cap)" in a, "su propio archivo: juegoteca.txt no cambia de formato")
ck("if (g_jt_fisico && !(m && m->fisico)) continue;" in j, "el filtro En fisico")
ck("A_JT_FISICO, A_JT_FIS_MARCA, A_JT_ANT, A_JT_SIG" in a, "las acciones caen en el rango de jt_accion")
ck("I_CAJA_FIS, I_COLECCION," in i and ", I_N };" in i, "su icono")   # SOMA_853: detras va I_COLECCION (SOMA_931: y los que se anadan luego)
ck('"F\\303\\215SICO"' in j, "la etiqueta en la tarjeta")
ck("EN F\\303\\215SICO" in j and "en total" in j, "la franja con cuantos y lo gastado")
ck("H_CAMPO, 6" in j and "H_CAMPO, 7" in j and "g_foco == 6 ? &g_tffecha : g_foco == 7 ? &g_tfprecio" in a, "fecha y precio son campos de texto (opcionales)")
ck('(r = palabra(args, "fisico"))' in j and "filtro = 4" in j, "orden megadrive fisico y megadrive juegoteca fisico")
ck("case A_JT_VOLVER: notas_guarda(); fis_guarda();" in j, "lo escrito se guarda al salir de la ficha")
print("test_fisico_835: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
