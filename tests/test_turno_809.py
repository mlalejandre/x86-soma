#!/usr/bin/env python3
# SOMA_809_TURNO_QUIEN: el turno de pantalla mas largo (mientras otro hilo la tiene, el escritorio espera) y quien lo tuvo: el hilo,
# desde donde se pidio (make donde DIR=0x...) y la mision del agente si era el. Prueba de fuente; en QEMU,
# make banco-escritorio BANCO_ARGS="--quieto --segundos 5 --antes 'hoja contactos'" lo ensena en escritorio latencia.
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


def funcion(src, cab):
    i = src.find(cab)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j + 3]


a = lee("src/ui/gui_agente.c")
ck("int gui_enter(void) { return gui_enter_ra((uintptr_t)__builtin_return_address(0)); }" in a, "el agente: desde donde lo pidio")
en = funcion(a, "static int gui_enter_ra(uintptr_t ra)\n{")
ck(en.find("gui_turno_empieza(0, ra)") > en.find("!g_gui_grant"), "se cuenta desde que el escritorio lo cede")
ck("gui_turno_acaba(0);" in funcion(a, "void gui_leave(int tok)\n{"), "hasta que lo devuelve")
tb = funcion(a, "int gui_turn_begin(void)\n{")
ck("gui_enter_ra((uintptr_t)__builtin_return_address(0))" in tb and "gui_turno_empieza(1," in tb, "los turnos de cualquier hilo (documentos, hoja), con su sitio")
ck("gui_turno_acaba(1);" in funcion(a, "void gui_turn_end(int tok)\n{"), "y al devolverlo")
ac = funcion(a, "static void gui_turno_acaba(int k)\n{")
ck("t->name[i]" in ac and "g_agent_mis_ptr" in ac, "el nombre del hilo y la mision del agente")
sh = lee("src/agent/shell_apps.c")
ck("turnos de pantalla (el escritorio espera a otro hilo)" in sh and "panic_hex64((uint64_t)gui_turno_desde)" in sh, "escritorio latencia lo dice")
ck("donde:" in lee("Makefile"), "make donde traduce la direccion")
print("test_turno_809: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
