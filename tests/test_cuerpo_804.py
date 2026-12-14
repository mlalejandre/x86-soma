#!/usr/bin/env python3
# SOMA_804_CUERPO_AL_DIA: al recomponer el escritorio, la ventana de arriba que ya esta al dia en pantalla no se vuelve a pintar: se
# guarda como su copia (her_bc) con las esquinas de abajo tal como las pinto la aplicacion. Prueba de fuente de las reglas que lo
# hacen seguro; la de verdad: make banco-escritorio BANCO_ARGS="--compara --antes 'escritorio cuerpo comprueba'" (0 distintas).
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


fb = lee("src/drivers/fb.c")
dam = funcion(fb, "void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h)\n{")
ck("vg_n++" in dam and dam.find("vg_n++") < dam.find("fb_otro_hilo()"), "fb_damage cuenta lo que cae en lo vigilado (tambien de otro hilo)")
ck("!tg_on" in dam, "lo que se dibuja en un bufer propio no cuenta")
ck(fb.count("vg_calla++; fb_damage(") >= 3, "el puntero y las esquinas redondeadas no cuentan (no tocan el contenido)")
fo = lee("src/ui/gui_fotograma.c")
vale = funcion(fo, "static int her_ca_vale(const struct her_win_node *win)\n{")
for c, m in (("fb_vigila_cuenta() == her_ca.vig", "nada dibujo en su cuerpo"), ("v == her_ca.ver", "la misma version"),
             ("settings_opacity() >= 100", "sin transparencia"), ("her_ca.gen == her_bc_gen()", "el mismo tema y letra"),
             ("her_ca_geo(win)", "la misma ventana, en el mismo sitio y tamano")):
    ck(c in vale, "vale solo si " + m)
gu = funcion(fo, "static int her_ca_guarda(const struct her_win_node *win, uint64_t now)\n{")
ck("her_ca.esq[0]" in gu and "her_ca.esq[1]" in gu, "la copia lleva las esquinas de abajo sin redondear")
arma = funcion(fo, "static void her_ca_arma(const struct her_win_node *win, int en_recompone)\n{")
ck("fb_read_rect" in arma and "fb_vigila(x, y, w, h)" in arma, "al quedar al dia: sus esquinas y empezar a vigilar su cuerpo")
ck("hz_tema_tematizable(win->app)" in arma, "pintada con el tema con el que la pintaria el escritorio")
re_ = funcion(fo, "static void her_refresh_all_real(void)\n{")
ck("her_ca_guarda(t, bc_now)" in re_ and "acc_lee_pendiente()" in re_, "al recomponer, si vale, se guarda (no si se esta leyendo su texto)")
ck("her_ca_arma(win, 1)" in re_, "y tras pintarla en la recomposicion queda al dia")
g = lee("src/ui/gui.c")
ck("her_ca_arma(&her_windows[her_num_windows - 1], 0)" in g and "her_ca_sigue(&her_windows[her_num_windows - 1])" in g,
   "se arma al pintarse sola entera, y sigue al dia tras los trozos de Consolas")
md = lee("src/apps/md_app.c")
par = funcion(md, "int md_app_render_parcial(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)\n{")
ck("y + h - 12" in par and "g_pp_vuelve++; return 0; }" in par, "los trozos de Consolas no tocan las esquinas de abajo")
ck("barra_by(b, g_pp.scroll)" in par, "del tirador, solo donde estaba y donde esta")
print("test_cuerpo_804: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
