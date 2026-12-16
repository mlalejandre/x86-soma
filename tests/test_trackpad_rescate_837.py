#!/usr/bin/env python3
# SOMA_837_TRACKPAD_RESCATE: el puntero del trackpad PS/2 (y de un raton PS/2) tambien se mueve con el escritorio ocupado. Prueba de
# fuente; de punta a punta: 'escritorio rescate ps2' en QEMU.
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


i8 = lee("src/arch/x86_64/i8042.c")
m = lee("src/drivers/mouse.c")
g = lee("src/ui/gui.c")
sv = re.search(r"void i8042_service\(void\)\n\{(.*?)\n\}\n", i8, re.S)
c = sv.group(1) if sv else ""
ck("aux_enqueue(b); aux = 1;" in c and c.find("if (aux) gui_raton_rescate();") > c.find("I8042_IRQ_RESTORE(fl);"), "al llegar bytes del raton PS/2 se intenta el rescate, ya fuera del cerrojo")
pk = re.search(r"int i8042_aux_peek\(uint32_t i, uint8_t \*b, uint32_t \*t_ms\)\n\{(.*?)\n\}\n", i8, re.S)
ck(pk is not None and "auxq_tail =" not in pk.group(1), "mirar la cola no saca nada")
pe = re.search(r"static void ps2_pendiente\(int32_t \*ox, int32_t \*oy\)\n\{(.*?)\n\}\n", m, re.S)
p = pe.group(1) if pe else ""
ck("struct syn_state s = g_syn;" in p and "syn_process(&s, pk, t, &o);" in p, "modo absoluto (gestos): sobre una copia del estado de Synaptics")
ck("int32_t rx = acc_rx, ry = acc_ry;" in p and "acc_rx +=" not in p and "mouse_cycle =" not in p and "syn_n =" not in p, "modo relativo: copias de la aceleracion y del marco, sin tocar los de verdad")
ck("ps2_pendiente(&pdx, &pdy);" in m and "int32_t dx = inj_dx + pdx, dy = inj_dy + pdy;" in m, "mouse_sombra suma lo que espera en la cola PS/2")
ck("i8042_aux_prueba(p, mouse_ps2_paquete());" in g, "la prueba mete paquetes por la cola, como el trackpad")
ck("if (gui_rp_ps2 && i8042_touchpad_abs())" in g, "la prueba dice cuando no aplica")
print("test_trackpad_rescate_837: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
