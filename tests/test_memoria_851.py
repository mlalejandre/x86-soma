#!/usr/bin/env python3
# SOMA_851_MEMORIA_GRANDE: el monton del navegador (ring 3) sale de la reserva alta del PMM y puede llegar a 3 GiB; la superficie va
# por encima. Prueba de fuente (la de verdad es "navegador memoria" en QEMU con 4 GiB: 640 MiB escritos; antes fallaba en 248).
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fallos = 0


def ck(cond, msg):
    global fallos
    if not cond:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


abi = lee("src/core/web_r3_abi.h")
sbx = lee("src/core/sbx_abi.h")
r3 = lee("src/arch/x86_64/web_r3.c")
um = lee("src/arch/x86_64/usermode.c")
heap_max = int(re.search(r"#define W3_HEAP_MAX\s+\((\d+)u << 20\)", abi).group(1)) << 20
surf = int(re.search(r"#define W3_SURF_VA\s+(0x[0-9A-Fa-f]+)ULL", abi).group(1), 16)
heap_va = int(re.search(r"#define SBX_HEAP_VA\s+(0x[0-9A-Fa-f]+)ULL", sbx).group(1), 16)
ck(heap_max >= 3072 << 20, "el monton del navegador puede pasar de 768 MiB")
ck(heap_va + heap_max <= surf, "el monton no pisa la superficie")
ck(heap_max < (1 << 32), "el tamano del monton cabe en 32 bits (w3_heap_bytes, a[4])")
ck(re.search(r"reg_init\(&r_heap, [^;]*NXW, 2\)", r3) is not None, "el monton sale de la reserva alta (demand 2)")
ck("usermode_lee_proc(g_idx" in r3 and "int usermode_lee_proc(" in um, "reg_read lee los marcos altos por las direcciones del proceso")
ck("cli" in um[um.index("int usermode_lee_proc("):um.index("int usermode_lee_proc(") + 2000], "sin interrupciones mientras cambia CR3")
print("test_memoria_851:", "FALLA" if fallos else "monton del navegador en la reserva alta, hasta 3 GiB")
sys.exit(1 if fallos else 0)
