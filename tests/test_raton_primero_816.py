#!/usr/bin/env python3
# SOMA_816_RATON_PRIMERO: el puntero no espera al escritorio. Si el bucle del escritorio lleva mas de 30 ms sin dar la vuelta (una ROM
# leyendose del USB, un clic largo, un turno de pantalla) y llega movimiento del raton USB o Bluetooth, el puntero se mueve ya en la
# pantalla, con una llave para no pisarse con el volcado. Prueba de fuente (la de verdad: 'escritorio rescate prueba' en QEMU).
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


fb = lee("src/drivers/fb.c")
m = re.search(r"void fb_present\(void\)\n\{(.*?)\n\}", fb, re.S)
c = m.group(1) if m else ""
ck(c.find("vram_toma();") < c.find("fb_present_real();") < c.find("vram_suelta();"), "el volcado entero con la llave")
r = re.search(r"int fb_cursor_rescate\(int32_t x, int32_t y\)\n\{(.*?)\n\}", fb, re.S)
rc = r.group(1) if r else ""
ck(r is not None, "fb_cursor_rescate")
ck("__atomic_exchange_n(&fb_vram_llave, 1, __ATOMIC_ACQUIRE)) return 0;" in rc, "el rescate solo prueba la llave (nunca espera)")
ck(rc.count("vram_suelta();") == 2, "suelta la llave en las dos salidas")
ck("fb_user_owned || fb_acc_filtro || fb_acc_lupa" in rc and "fb_sc_on" in rc, "no con programas a pantalla completa, accesibilidad ni escala")
ck("fb_backbuffer[off" in rc and "cursor_drawn_x = nx" in rc, "repone lo de debajo del bufer de atras y apunta donde queda")
mo = lee("src/drivers/mouse.c")
mi = re.search(r"void mouse_inject\(int32_t dx, int32_t dy, uint8_t buttons, int wheel\)\n\{(.*?)\n\}", mo, re.S)
ck(mi is not None and mi.group(1).find("MOUSE_IRQ_RESTORE(fl);") < mi.group(1).find("gui_raton_rescate();"), "lo inyectado avisa al rescate (fuera de la seccion critica)")
ck("void mouse_sombra(int32_t *x, int32_t *y)" in mo and "*x = tac_px + dx; *y = tac_py - dy;" in mo, "la posicion con lo pendiente")
gui = lee("src/ui/gui.c")
_b = gui.find("    while (1) {\n        {   /* SOMA_800_ESCRITORIO_MEDIR")
_v = gui.find("gui_vuelta_ms = timer_get_uptime_ms();", _b)
ck(_b > 0 and 0 < _v - _b < 2500 and _v < gui.find("SOMA_515_FLUIDEZ", _b), "cada vuelta apunta que esta viva, al principio (tras la medida, antes de la latencia)")
g = re.search(r"void gui_raton_rescate\(void\)\n\{(.*?)\n\}", gui, re.S)
gc = g.group(1) if g else ""
ck("< GUI_RESCATE_MS) return;" in gc and "gui_desktop_live" in gc, "solo con el escritorio parado")
ck("if (x >= w) x = w - 1;" in gc, "dentro de la pantalla")
ck("int gui_rescate_prueba(char *o, uint32_t cap)" in gui and "gui_rescate_paron();" in gui, "la prueba deja el hilo del escritorio ocupado y le llega el raton")
sh = lee("src/agent/shell_apps.c")
ck("escritorio rescate [on|off|prueba]" in sh and "!(args[1] == 'e' && args[2] == 's')" in sh, "la orden, sin chocar con 'escritorio reiniciar'")
ck("el puntero se movio sin el escritorio" in sh, "escritorio latencia lo cuenta")
ck("SOMA_816_RATON_PRIMERO" in fb and "SOMA_816_RATON_PRIMERO" in mo, "marca del parche")
print("test_raton_primero_816: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
