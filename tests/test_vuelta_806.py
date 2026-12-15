#!/usr/bin/env python3
# SOMA_806_VUELTA_LENTA: de la vuelta mas larga del escritorio se guarda en que se fue (esperar al agente o a otro hilo que dibuja,
# dormir, recomponer, pintar ventanas y cual, volcar, el resto) y 'escritorio latencia' lo dice. Prueba de fuente; en QEMU,
# make banco-escritorio lo ensena al final ("la mas larga (N ms, hace S s): ...").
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


g = lee("src/ui/gui.c")
ck("while (g_gui_req && g_agent_thr_on) her_duerme_agente(1);" in g, "esperar el turno del agente se cuenta aparte")
ck("her_vl[VL_TURNO] += tmp_tsc() - tt" in g, "y el de otro hilo que dibuja (documentos)")
ck("her_vl[VL_DUERME] += t" in g, "dormir")
ck("her_vl_pinta((int)(a), mide_d_)" in g, "lo que se pinta por HER_MIDE (Consolas por trozos, el cuadro del juego) cuenta como pintar")
ck("escm_us(tmp_tsc() - her_vl_t0)" in g, "el total, con el mismo reloj que las partes")
ck("gui_vl_ms[VL_RESTO] = d > suma ? d - suma : 0;" in g, "el resto: lo que no es nada de lo anterior")
fo = lee("src/ui/gui_fotograma.c")
ck("her_vl_dentro++;" in fo and "her_vl[VL_RECOMPONE] += tmp_tsc() - mide_t0;" in fo, "recomponer, y lo pintado dentro no cuenta dos veces")
ck("her_vl_pinta((int)app, tmp_tsc() - mide_t0);" in fo, "pintar el cuerpo de una ventana")
sh = lee("src/agent/shell_apps.c")
ck("gui_vl_texto(vl, sizeof vl)" in sh, "escritorio latencia lo dice")
print("test_vuelta_806: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
