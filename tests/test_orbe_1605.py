#!/usr/bin/env python3
"""SOMA_1605_LATIDO_TRANSLUCIDO: con ventanas translucidas, el latido que solo mueve el orbe de la barra recompone su boton.
  - hz_barra_late ya no recompone el escritorio entero por haber transparencia: solo si se ha quitado (escritorio zona orbe off);
  - lo demas sigue igual: un cambio en la barra (su firma) o un rotulo a la vista pasan por hz_barra_repinta (que desde el
    1607 recompone su franja tambien con transparencia);
  - la comprobacion de `escritorio zona comprueba` mira tambien la franja del boton, sin el hueco del orbe, y se puede quitar;
  - `escritorio banco lleva X Y` existe (la usan las pruebas que necesitan una ventana en un sitio).
La prueba de verdad es tests/prueba_orbe_1605.py (en QEMU)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
n = fallos = 0
def ck(c, que):
    global n, fallos
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
hz = (R / "src/ui/gui_horizonte.c").read_text()
fo = (R / "src/ui/gui_fotograma.c").read_text()
sh = (R / "src/agent/shell_apps.c").read_text()
ba = (R / "src/core/banco_esc.c").read_text()
m = re.search(r"static void hz_barra_late\(uint32_t W, uint32_t H\)\n\{(.*?)\n\}\n", hz, re.S)
ck(m is not None, "hz_barra_late")
late = m.group(1) if m else ""
ck("const int tr = settings_opacity() < 100;" in late and "(tr && !hz_late_tr_on)" in late, "con transparencia solo va por lo de antes si se ha quitado")
ck("settings_opacity() < 100 || hz_tip_on" not in late, "ya no sale por haber transparencia")
ck("if (f != hz_late_firma) { hz_late_firma = f; hz_barra_repinta(W, H); return; }" in late, "si la barra cambia, se repinta entera como antes")
ck("hz_tip_on || hz_tip_borra || hz_pv_abierta || hz_dh.tipo" in late, "con un rotulo, la vista previa o algo arrastrado, como antes")
ck("hz_late_comp = 1;" in late and "hz_late_comp = 0;" in late and "hz_soma_orbe_pos(&g.soma, &ox, &oy, &r);" in late, "pide comparar su franja, sin el hueco del orbe")
ck(late.count("her_refresh_zona(") == 1 and "if (!hecho) hz_barra_repinta(W, H);" in late, "una zona, y si no se puede, entera")
ck("int hz_late_tr_on = 1;" in hz, "encendido de fabrica")
r = re.search(r"static void hz_barra_repinta\(uint32_t W, uint32_t H\)\n\{(.*?)\n\}\n", hz, re.S)
ck(r is not None and "if (settings_opacity() < 100 && (!hz_late_tr_on || hz_pv_abierta || hz_dh_hay())) { her_refresh_all(); return; }" in r.group(1), "hz_barra_repinta, con transparencia: su franja (1607), y entera si se ha quitado o hay algo que sale de ella")
ck("uint32_t *za = hz_late_comp ? fb_rect_save(x, y, w, h) : 0;" in fo and "uint32_t *zb = hz_late_comp ? fb_rect_save(x, y, w, h) : 0;" in fo, "la franja se guarda antes y despues de recomponer entero")
ck("px >= hz_late_ex.x && px < hz_late_ex.x + hz_late_ex.w && py >= hz_late_ex.y && py < hz_late_ex.y + hz_late_ex.h" in fo, "el hueco del orbe no se compara")
ck(fo.count("if (za) kfree(za);") == 1 and fo.count("if (zb) kfree(zb);") == 1, "las dos copias se sueltan")
ck("extern int hz_late_tr_on; extern uint32_t hz_late_stat[5];" in sh and "hz_late_tr_on = 0; else if (v[0] == 'o' && v[1] == 'n') hz_late_tr_on = 1;" in sh, "escritorio zona orbe on|off")
ck("her_zona_comprueba = !(v[0] == 'o' && v[1] == 'f');" in sh, "escritorio zona comprueba off")
ck("static int lleva(const char *q, char *o, uint32_t cap)" in ba and "args[0] == 'l' && args[1] == 'l' && !g_busy" in ba, "escritorio banco lleva X Y")
print(f"{'FALLO' if fallos else 'ok '} test_orbe_1605: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
