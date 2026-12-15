#!/usr/bin/env python3
# SOMA_827_CONSOLA: la consola de la pagina en el navegador. Prueba de fuente; de punta a punta: 'navegador consola' en QEMU.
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


br = lee("src/apps/browser.c")
pg = lee("src/apps/web_page.c")
ws = lee("src/user/websvc.c")
abi = lee("src/core/web_r3_abi.h")
ck("if (msg && level >= 0)" in pg, "tambien console.log (nivel 0)")
ck("uint32_t wp_consola(uint32_t desde" in pg and "if (n - i > WLOG_N) i = n - WLOG_N;" in pg, "lo nuevo desde un numero, sin pasarse del anillo")
ck("W3C_CONSOLA," in abi and "W3C_EVAL_RES," in abi, "dos ordenes nuevas")
ck("case W3C_EVAL_RES:" in ws and "reply(1, o, ol)" in ws, "el resultado vuelve a la interfaz")
ck("(k == 10 || k == 'j' || k == 'J') && keyboard_ctrl_held() && keyboard_shift_held()" in br, "Ctrl+Mayus+J")
ck("if (s_con_open && g->vh > CON_H + 80) g->vh -= CON_H;" in br, "la pagina deja sitio (como las herramientas de Chrome)")
ck("if (s_con_open && now - con_ms > 400)" in br, "los mensajes los trae el trabajador, solo con la consola abierta")
ck("con_trae();                                                    /* primero lo que haya escrito el codigo" in br, "lo que escribe el codigo, antes que su resultado")
ck('wu_strieq(s_url, "consola")' in br, "escribir 'consola' en la barra la abre")
ck("MIX(s_con_open); MIX(s_con_foco); MIX(s_con_gen);" in br, "entra en la huella del dibujo")
print("test_consola_827: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
