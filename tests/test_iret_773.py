#!/usr/bin/env python3
# SOMA_773_IRET: si la vuelta a ring 3 (el iretq de isr_common_stub) falla, se termina el proceso en vez de detener el sistema
# (prueba de fuente). La prueba de verdad, que provoca el fallo con gdb en QEMU, es tests/prueba_iret_773.py.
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
    with open(os.path.join(RAIZ, r), encoding="utf-8") as f:
        return f.read()


bo = lee("src/arch/x86_64/boot.s")
idt = lee("src/arch/x86_64/idt.c")
i = bo.find("isr_common_stub:")
ck(i >= 0 and "isr_vuelta_iretq:\n    iretq" in bo[i:], "la etiqueta esta justo en el iretq de isr_common_stub")
j = idt.find("SOMA_773_IRET")
k = idt.find("SOMA_PARCHE_014_RING3: una excepcion en ring 3")
ck(0 <= j < k, "se mira antes que el resto de fallos de ring 0")
b = idt[j:k]
ck("tf->vector == 13 || tf->vector == 12 || tf->vector == 11" in b, "#GP, #NP y #SS")
ck("tf->rip == (uint64_t)(uintptr_t)isr_vuelta_iretq" in b and "(tf->cs & 3) == 0" in b, "solo en esa instruccion")
ck("smp_user_fault(tf->vector, m[0], 0)" in b and "usermode_on_fault(tf->vector, m[0], 0)" in b, "termina el proceso (de este nucleo o de otro)")
ck("(m[1] & 3) == 3" in b, "solo si volvia a ring 3")
ck('kprint(" SS 0x")' in b, "cuenta el marco (para saber por que)")
print("test_iret_773: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
