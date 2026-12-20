#!/usr/bin/env python3
"""SOMA_912_PRUEBAS_QUIETAS: las pruebas que fallaban a ratos con la maquina cargada.
  1. tools/fault_check.py repite UNA vez un escenario si solo falla algo de reloj (los dos ticker que no se turnan, huecos de
     audio del reproductor), y nunca si falla algo de verdad. Se comprueba de_reloj con los mensajes que da cada escenario
     (sacados del propio fault_check.py, para que cambiar un mensaje no deje la repeticion sin efecto).
  2. tests/test_vplay_252.py: una pasada cada vez (cerrojo) y los .o, el ejecutable y los videos se escriben aparte y se renombran."""
import os
import re
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import fault_check  # noqa: E402

N = F = 0


def ck(c, m):
    global N, F
    N += 1
    print(("  ok    " if c else "  FALLO ") + m)
    F += 0 if c else 1


fc = open(os.path.join(RAIZ, "tools", "fault_check.py"), encoding="utf-8").read()
for msg in ("los dos procesos no se turnan (el segundo empieza tras acabar el primero)",):
    ck(msg in fc, "fault_check sigue dando: " + msg)
for pat, ej in (('f"{gaps} huecos de audio durante el video"', "3 huecos de audio durante el video"),
                ('f"GUI: {gaps} huecos de audio con la GUI animandose"', "GUI: 2 huecos de audio con la GUI animandose"),
                ('f"AVI: {gaps} huecos de audio"', "AVI: 1 huecos de audio")):
    ck(pat in fc and fault_check.de_reloj(ej), "de reloj (se repite): " + ej)
ck(fault_check.de_reloj("los dos procesos no se turnan (el segundo empieza tras acabar el primero)"), "de reloj: los ticker")
ck(fault_check.de_reloj("captura de audio distinta"), "de reloj: la captura de audio (como antes)")
for f in ("el kernel entro en panic", "GUI: audio alimentado 10, esperado 20", "se esperaban 2 procesos ticker, hubo 1",
          "el ultimo fotograma en pantalla difiere del decodificado en el host en 5 pixeles", "GUI: la cuenta de fotogramas no cuadra (1/2/3/0)",
          "hubo infrautilizaciones (huecos audibles) en alguna reproduccion"):
    ck(not fault_check.de_reloj(f), "de verdad (no se repite): " + f)
ck("if fails and all(de_reloj(f) for f in fails):" in fc, "la repeticion usa de_reloj")

vp = open(os.path.join(RAIZ, "tests", "test_vplay_252.py"), encoding="utf-8").read()
ck("fcntl.flock(cerrojo, fcntl.LOCK_EX)" in vp, "test_vplay_252: una pasada cada vez (cerrojo)")
ck(len(re.findall(r"os\.replace\(", vp)) >= 4, "test_vplay_252: .o, ejecutable y videos se escriben aparte y se renombran")

print(f"test_pruebas_quietas_912: {N} comprobaciones, {F} fallos")
sys.exit(1 if F else 0)
