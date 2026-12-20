#!/usr/bin/env python3
"""SOMA_929_TRANSICION: del logo de arranque (923) al escritorio, sin saltos.
  - Al tomar la pantalla con el logo puesto, fb.c no vuelca (el logo sigue a la vista) y el cursor tampoco se pinta.
  - El fundido lo lanza fb_arranque_tick desde los tres bucles que esperan: el del escritorio, el de la bienvenida y el de la
    contrasena (los dos ultimos empiezan en la primera vuelta del escritorio: el fundido llega a lo que toca).
  - El logo del fundido es el mismo dibujo que el de bootfb (splash_dibuja, para la pantalla y para el bufer).
  - Una sola vez: suelta los bufers al acabar; dura 0,7 s (por reloj) con arranque y final suaves; y si nada lo lanza, a los 4 s
    se suelta sin fundido (nunca se queda colgado en el logo).
  - El servicio web (que enlaza fb.c sin pantalla) tiene sus sustitutos."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
fallos = 0; n = 0
def ck(c, que):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
fb = (R / "src/drivers/fb.c").read_text()
m = re.search(r"void fb_present\(void\)\n\{(.*?)\n\}", fb, re.S)
ck(m and "if (fb_tr_retiene()) return;" in m.group(1), "fb_present no vuelca mientras se retiene el logo")
ck("if (fb_tr_espera) return 0;                                       /* SOMA_929_TRANSICION: con el logo, sin cursor */" in fb, "el cursor no se pinta encima del logo")
ck(re.search(r"if \(bootfb_splash_puesto\(\) && !fb_tr_espera\) \{ fb_tr_espera = 1; fb_tr_t0 = timer_get_uptime_ms\(\); \}", fb) is not None, "se retiene solo si el logo esta puesto, al tomar la pantalla")
ck("timer_get_uptime_ms() - fb_tr_t0 > 4000u" in fb, "a los 4 s se suelta solo")
ck("void fb_arranque_tick(void) { if (fb_tr_espera && timer_get_uptime_ms() - fb_tr_t0 >= 700u) fb_arranque_transicion(); }" in fb, "el tick: a los 0,7 s")
t = re.search(r"void fb_arranque_transicion\(void\)\n\{(.*?)\n\}\nvoid fb_present", fb, re.S)
ck(t is not None, "fb_arranque_transicion")
if t:
    b = t.group(1)
    ck("const uint32_t DUR = 700u;" in b and "3u * x * x * 256u - 2u * x * x * x" in b, "0,7 s, suave al empezar y al acabar")
    ck(b.count("kfree(") == 2 and b.rstrip().endswith("fb_present_full();") and "fb_tr_espera = 0;\n    fb_present_full();" in b, "suelta los bufers y deja el escritorio entero en pantalla, una vez")
    ck("for (uint64_t i = 0; i < n; ++i) fb_backbuffer[i] = dst[i];" in b, "al acabar, el bufer de atras es el del escritorio (sin restos del logo)")
# la mezcla, de verdad
def mezcla(a, b, t):
    u = 256 - t
    rb = (((a & 0x00FF00FF) * u + (b & 0x00FF00FF) * t) >> 8) & 0x00FF00FF
    g = (((a & 0x0000FF00) * u + (b & 0x0000FF00) * t) >> 8) & 0x0000FF00
    return rb | g
ck(mezcla(0x123456, 0xABCDEF, 0) == 0x123456 and mezcla(0x123456, 0xABCDEF, 256) == 0xABCDEF, "mezcla: 0 el logo, 256 el escritorio")
ck(all(0 <= ((3 * x * x * 256 - 2 * x ** 3) >> 16) <= 256 for x in range(257)) and ((3 * 256 * 256 * 256 - 2 * 256 ** 3) >> 16) == 256, "la curva va de 0 a 256 sin salirse")
ck(all(((3 * x * x * 256 - 2 * x ** 3) >> 16) <= ((3 * (x + 1) ** 2 * 256 - 2 * (x + 1) ** 3) >> 16) for x in range(256)), "la curva no da pasos atras")
ck("static inline uint32_t fb_tr_mezcla(uint32_t a, uint32_t b, uint32_t t)" in fb, "la mezcla de fb.c es esta")
for f, que in (("src/ui/gui.c", "escritorio"), ("src/ui/gui_primeros.c", "bienvenida"), ("src/ui/gui_bloqueo.c", "contrasena")):
    ck("fb_arranque_tick();" in (R / f).read_text(), f"el bucle de la {que} lanza el fundido")
bf = (R / "src/arch/x86_64/bootfb.c").read_text()
ck("static int splash_pinta(void) { return splash_dibuja(g_fb.width, g_fb.height, splash_put_pantalla, 0); }" in bf and "return dst ? splash_dibuja(W, H, 0, dst) : -1;" in bf, "el logo del fundido es el mismo dibujo que el de la pantalla")
ws = (R / "src/user/websvc.c").read_text()
ck("int bootfb_splash_puesto(void) { return 0; }" in ws and "bootfb_splash_a_bufer" in ws, "el servicio web: sin logo")
print(f"{'FALLO' if fallos else 'ok '} test_transicion_929: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
