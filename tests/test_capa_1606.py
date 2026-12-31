#!/usr/bin/env python3
"""SOMA_1606_CAPA_ARRASTRE: al arrastrar una ventana, lo de detras se pinta una vez y se guarda.
  - fb.c: la capa se repone solo donde se dibujo; cualquier borrado de los de siempre la deja sin base (la siguiente, entera), y con
    ella puesta la lista de lo dibujado no vale para esos borrados;
  - la recomposicion: con la capa puesta no pinta el fondo ni las de detras; al pintarla, la de arriba no tapa (ni ventanas ni iconos);
  - el interior puesto de la copia no pasa por pintado (los botones de la aplicacion siguen donde se pinto): ni her_ca ni her_bc, y al
    soltar se recompone en el acto.
La prueba de verdad es tests/prueba_capa_1606.py (en QEMU)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
n = fallos = 0
def ck(c, que):
    global n, fallos
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
def funcion(s, cab):
    i = s.find(cab); return s[i:s.find("\n}\n", i)] if i >= 0 else ""
fb = (R / "src/drivers/fb.c").read_text(); fo = (R / "src/ui/gui_fotograma.c").read_text(); ca = (R / "src/ui/gui_capa.c").read_text()
gui = (R / "src/ui/gui.c").read_text(); esc = (R / "src/ui/gui_escritorio.c").read_text(); mk = (R / "Makefile").read_text()
for f in ("static void fb_clear_c(uint32_t color)\n{", "void fb_clear_fondo(uint32_t color)\n{", "void fb_clear_changed_fondo(uint32_t color)\n{", "void fb_clear_changed(uint32_t color)\n{"):
    b = funcion(fb, f); ck("capa_base = 0;" in b and b.index("capa_base = 0;") < b.index("fb_clear_zona("), f.split("(")[0] + ": deja la capa sin base")
for f in ("int fb_capa_guarda(void)\n{", "int fb_capa_repone(void)\n{"):
    b = funcion(fb, f); ck("drawn_count = 0; drawn_valid = 0; capa_base = 1;" in b and "tg_on || zona_on || fb_otro_hilo()" in b, f.split("(")[0])
rep = funcion(fb, "int fb_capa_repone(void)\n{")
ck("if (!capa_base) { n = 1;" in rep and "rect_add(dirty_rects" in rep and "fb_damage(" not in rep, "sin base, entera; lo repuesto se vuelca pero no cuenta como dibujado")
re_ = funcion(fo, "static void her_refresh_all_real(void)\n{")
ck("if (capa != 2) render_desktop();" in re_ and "if (capa == 2 && !top) continue;" in re_, "con la capa puesta no se pinta lo de detras")
ck("if (capa == 1 && top) { her_capa_construye = 0; her_capa_lista(); }" in re_ and "her_capa_construye = capa == 1;" in re_, "se guarda antes de pintar la de arriba")
ck("if (copia) her_ca.ok = 0;" in re_ and "else if (top && !lim && !her_zona_on) her_ca_arma(win, 1);" in re_, "el interior puesto no se da por pintado")
ck("j < her_num_windows - her_capa_construye" in funcion(fo, "static int hz_visible(int i, struct hz_rc *c)\n{"), "en la capa, la de arriba no tapa a las demas")
ck("i < her_num_windows - her_capa_construye" in funcion(esc, "static int esc_tapado(uint32_t W, uint32_t H)\n{"), "ni a los iconos")
ck(re.search(r"her_dragging = 0;\n\s+her_resizing = 0;\n\s+mouse_set_cursor\(CURSOR_ARROW\);\n\s+if \(gui_capa_suelta\(\)\) \{ HER_SYNC_WIN\(\); her_refresh_all\(\); fb_present\(\); \}", gui) is not None, "al soltar, pintada de verdad en el acto")
fi = funcion(ca, "static int her_capa_firma(uint64_t *k, uint64_t now)\n{")
for q in ("her_dragging || her_resizing", "her_eco_verify", "gui_bloqueo_activo", "hzp_abierto", "acc_lee_pendiente()", "hz_dh.tipo", "esc_ocupado()", "if (w->cajon) return 0;", "hz_lq_ver(i, &v)", "her_bc_gen()"):
    ck(q in fi, "la firma mira " + q)
ck("now - her_capa_ms < (her_capa_sinver ? (uint64_t)HER_BC_MS : 1000u)" in ca, "se rehace cada segundo, y antes si alguna de detras no avisa")
ck("her_capa_deja(); return 0;" in ca and "fb_capa_suelta();" in funcion(ca, "static void her_capa_deja(void)\n{"), "al acabar se suelta la memoria")
ck("her_bc_store" not in ca, "la copia del arrastre no va a las copias de siempre")
ck("src/ui/gui_capa.c" in mk and '#include "gui_capa.c"' in gui, "gui.o depende de gui_capa.c")
print(f"{'FALLO' if fallos else 'ok '} test_capa_1606: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
