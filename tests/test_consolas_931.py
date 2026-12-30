#!/usr/bin/env python3
# SOMA_931_CONSOLAS_COMPLETA: Consolas a pantalla completa de verdad (solo el juego, sin barras ni ventana).
#  - Se pide con F11, el boton de la barra, doble clic en la imagen, `megadrive completa` o el jugador ("en pantalla completa").
#  - La atiende el escritorio (src/ui/gui_md_completa.c): pinta el juego con md_app_pinta_completa (sin la fila de
#    interruptores), sigue leyendo el mando con md_app_tick, y sale con Esc (sin pausa), F11, doble clic o si el juego se para.
import re, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
ok = fallos = 0
def ck(cond, msg):
    global ok, fallos
    if cond: ok += 1
    else: fallos += 1; print("FALLO: " + msg)
def lee(r): return (R / r).read_text(encoding="utf-8", errors="replace")

md = lee("src/apps/md_app.c")
mdh = lee("src/apps/md_app.h")
ico = lee("src/apps/md_iconos.inc")
gc = lee("src/ui/gui_md_completa.c")
gui = lee("src/ui/gui.c")

# como se pide
ck("if (recien(0x57)) md_app_pide_completa();" in md, "F11 jugando")
ck('I_COMPLETA, 0, "Pantalla completa (F11)", 0, A_COMPLETA, 0)' in md, "el boton de la barra, solo jugando")
ck("case A_COMPLETA: md_app_pide_completa(); break;" in md, "la accion del boton")
ck("A_COMPLETA," in md and "A_COMPLETA = 200" not in md, "A_COMPLETA en la lista de acciones (no choca con A_REC0)")
m = re.search(r"int md_app_click\(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh\)\n\{(.*?)\n\}\n", md, re.S)
c = m.group(1) if m else ""
ck(0 < c.find("t - t0 < 500u") < c.find("for (int i = g_nh - 1"), "doble clic: se mira antes que los botones (el menu de pausa del primero)")
ck("g_pausa = !g_pausa; g_pm_sel = 0;\n            if (!g_completa_dentro) md_app_pide_completa();\n            return 2;" in c, "deshace la pausa, la pide (fuera) y devuelve 2")
ck("g_clic_juego_t = timer_get_uptime_ms();" in c, "el clic que pausa se apunta")
ck('palabra(args, "completa")' in md, "la orden megadrive completa")
ck("gui_maximiza_megadrive(); md_app_pide_completa(); }" in md, "el jugador 'en pantalla completa' la pide de verdad (729)")
ck("I_COMPLETA, I_N };" in ico and "case I_COMPLETA:" in ico, "el icono")
m = re.search(r"int  md_app_completa_pedida\(void\)\n\{(.*?)\n\}", md, re.S)
b = m.group(1) if m else ""
ck("> 15000u) { g_completa_pide = 0; return 0; }" in b and "if (!md_app_en_juego() || !g_frente) return 0;" in b, "espera a que el juego este en marcha, 15 s como mucho")
# como se pinta
ck("if (!g_completa) rect(x, y, w, h, 0x00000000u);" in md and "if (g_jugando && !g_completa) { int k = pinta_interruptores" in md, "sin interruptores ni fondo de ventana")
m = re.search(r"void md_app_pinta_completa\(uint32_t W, uint32_t H\)\n\{(.*?)\n\}", md, re.S)
ck(m is not None and "g_completa = 1; pinta_juego(0, 0, (int)W, (int)H); g_completa = 0;" in m.group(1), "pinta_juego en toda la pantalla")
for f in ("void md_app_pide_completa(void);", "int  md_app_completa_pedida(void);", "void md_app_pinta_completa(uint32_t W, uint32_t H);",
          "uint32_t md_app_cuadro(void);", "int  md_app_pausada(void);", "void md_app_completa_raton(int32_t mx, int held);"):
    ck(f in mdh, "md_app.h: " + f)
# el escritorio
ck('#include "gui_md_completa.c"' in gui, "gui.c incluye el bucle")
ck("if (hubo) thread_yield(); else thread_sleep(1); }" in gc, "SOMA_1404: tras el retrazado se cede el turno (sin esto, una orden pendiente paraba SOMA)")
i = gui.find("md_app_completa_pedida()) {   /* SOMA_931_CONSOLAS_COMPLETA */")
ck(i > 0 and "her_md_completa(cur_w, cur_h);" in gui[i:i + 300] and "her_refresh_all();" in gui[i:i + 300], "lo lanza el bucle del escritorio y repinta todo al salir")
ck("!gui_bloqueo_activo && md_app_completa_pedida()" in gui, "no con la pantalla bloqueada")
ck("fb_pantalla_sola(1);" in gc and "fb_pantalla_sola(0);" in gc, "la pantalla, sola mientras dura")
ck("int cambia = md_app_tick();" in gc, "el mando y el cuadro, como en la ventana")
ck("if (md_app_completa_pedida()) sale = 1;" in gc, "F11 otra vez sale")
ck("if (!md_app_en_juego()) break;" in gc, "si el juego se para, sale")
ck("if (c == 27 && !md_app_pausada()) { sale = 1; break; }" in gc and "if (md_app_pausada()) (void)md_app_key(c);" in gc, "Esc sale; en pausa, las teclas son del menu")
ck("if (md_app_click(mouse_x, mouse_y, 0, 0, W, H) == 2) sale = 1;" in gc, "doble clic sale")
ck("md_app_completa_raton(mouse_x, mouse_left_held());" in gc, "los paddles siguen al raton")
ck("fb_espera_retrazo()" in gc and "md_app_retrazo(" in gc, "espera al retrazado como la ventana")
ck("g_completa_dentro = 1;" in gc and "g_completa_dentro = 0;" in gc, "dentro, el doble clic no la vuelve a pedir")
ck("fb_clear_fondo(0x00000000);" in gc, "al salir, el fondo entero")
print("test_consolas_931: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
