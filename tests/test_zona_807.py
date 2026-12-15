#!/usr/bin/env python3
# SOMA_807_RECOMPONER_ZONA: recomponer solo la zona de las ventanas que cambiaron. Prueba de fuente de lo que tiene que respetar la
# zona (todo lo que escribe en la pantalla al recomponer); la de verdad: make banco-escritorio BANCO_ARGS="--antes 'escritorio zona
# comprueba'" (tambien con --antes 'escritorio opacidad 85'): cada zona contra recomponer entero, 0 distintas (salvo las cifras en
# vivo del Monitor, que cambian sin cambiar su version).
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
al = funcion(fb, "static void clip_al_limite(void)\n{")
ck("zona_on && !tg_on" in al, "la zona recorta todo el dibujo (no dentro de un bufer propio)")
for f in ("static void fb_clear_c(uint32_t color)\n{", "void fb_clear_fondo(uint32_t color)\n{", "void fb_clear_changed_fondo(uint32_t color)\n{",
          "void fb_clear_changed(uint32_t color)\n{"):
    ck("fb_clear_zona(" in funcion(fb, f), "borrar respeta la zona: " + f.split("(")[0])
ck("zona_tiene(x + c, y + r)" in funcion(fb, "void fb_rect_blend_saved(uint32_t *saved"), "la mezcla de las ventanas translucidas de detras, solo en la zona")
ck("if (zona_on && !zona_tiene(px, py)) continue;" in funcion(fb, "static void cg_apply(struct fb_cguard *g, int force)\n{"), "las esquinas, solo en la zona")
kp = funcion(fb, "void fb_cguard_keep(const struct fb_cguard *g)\n{")
ck("zona_tiene(ox + i, oy + j)" in kp and "zona_fallo = 1" in kp, "las esquinas guardadas de la de arriba: las de la zona nuevas, las de fuera como estaban")
tb = funcion(fb, "void fb_tr_begin(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha)\n{")
ck("zona_fallo = 1" in tb and ("tr_fz = 1" in tb or "tr_fz_pon(zx0, zy0, zx1, zy1)" in tb), "la transparencia de la activa: el fondo de la zona, y se mezcla al volcar")   # SOMA_808: con la lista
ck("fb_cguard_present(); tr_present(); cg_res_al_dia();" in fb, "translucida: primero las esquinas, despues la mezcla (como al recomponer)")
fo = lee("src/ui/gui_fotograma.c")
ck("fb_zona_rect(&za, &zb, &zc, &zd)" in funcion(fo, "static uint32_t her_bc_put(const struct her_win_node *win, int compare_only)\n{"), "la copia de una ventana, solo en la zona")
ho = lee("src/ui/gui_horizonte.c")
ck("(void)fb_zona_rect(&za, &zb, &zc, &zd)" in ho, "los iconos del dock y de la barra, solo en la zona (mezclan con lo de debajo)")
ck("if (fb_zona_rect(&za, &zb, &zc, &zd)) firma = 0;" in ho, "la barra no se guarda en una zona (no se ve entera)")
re_ = funcion(fo, "static void her_refresh_all_real(void)\n{")
ck("if (her_zona_on && !her_zona_toca(win)) continue;" in re_, "las ventanas que no caen en la zona, ni se tocan")
ck("!lim && !her_zona_on) her_bc_store" in re_ and "if (!her_zona_on) fb_cguard_keep(0);" in re_, "en una zona no se guardan copias ni se sueltan las esquinas")
rz = funcion(fo, "static int her_refresh_zona(int32_t x, int32_t y, int32_t w, int32_t h)\n{")
ck("fb_zona_fallo()" in rz and "her_refresh_all();" in rz, "si algo no se pudo en la zona, entera")
ck("hz_barra_dibuja((uint32_t)W, (uint32_t)H);" in rz, "y la barra, al dia despues")
lat = lee("src/ui/gui_latido.c")
z = funcion(lat, "static int hz_lq_zona(uint64_t now, int32_t *zx, int32_t *zy, int32_t *zw, int32_t *zh)\n{")
ck("k0 != hz_lq_zona_clave" in z and "a * 10 > pant * 6" in z, "solo si cambiaron versiones y no es casi toda la pantalla")
g = lee("src/ui/gui.c")
ck("hz_lq_zona(now, &zx, &zy, &zw, &zh) && her_refresh_zona(zx, zy, zw, zh)" in g, "el latido la usa")
ck("her_refresh_zona((int32_t)sw->x, (int32_t)sw->y, (int32_t)sw->w, (int32_t)sw->h)" in g, "y el Monitor tapado, cada segundo")
print("test_zona_807: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
