#!/usr/bin/env python3
"""SOMA_1029_JUEGO_FLUIDO: con que version cuenta cada ventana en el latido del escritorio (hz_lq_ver, gui_latido.c, sacada del archivo y compilada aqui):
la tapada del todo no cambia nunca, el navegador de detras cambia como mucho 10 veces por segundo (2 con un juego delante), y la de delante, siempre.
Medirlo de verdad, en QEMU: tests/prueba_juego_fondo_1029.py."""
import os, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent; s = (R / "src/ui/gui_latido.c").read_text(); a = s.index("static int hz_lq_cubierta(int i)"); b = s.index("static void hz_lq_vguarda(void)\n{"); f = s[a:b]
C = r'''
#include <stdint.h>
#include <stdio.h>
enum app_mode { APP_DESKTOP, APP_WEB_BROWSER, APP_MEGADRIVE, APP_NOTEPAD };
struct her_win_node { enum app_mode app; uint32_t x, y, w, h, wid; uint8_t col, cajon; };
static struct her_win_node her_windows[4]; static int her_num_windows; static enum app_mode current_app; static uint64_t T; static int juega, opac = 100, opaca, pide; static uint32_t V = 1;
static uint64_t timer_get_uptime_ms(void) { return T; } static int md_app_sincro(void) { return juega; } static int settings_opacity(void) { return opac; } static int settings_active_opaque(void) { return opaca; }
static int hz_tapada_en_pila(int i) { return her_windows[i].col == 9; }
static int her_app_version(enum app_mode a, uint32_t *v) { if (a == APP_WEB_BROWSER) pide++; *v = V * 10 + a; return 1; }
''' + f + r'''
static int bien, mal;
#define CK(c, t) do { if (c) bien++; else { mal++; printf("MAL (%d): %s\n", __LINE__, t); } } while (0)
static int cambios(int i, int ms) { uint32_t a = 0, v; int n = -1; for (int k = 0; k < ms; k += 10) { T += 10; V++; CK(hz_lq_ver(i, &v), "tiene version"); if (n < 0 || v != a) n++; a = v; } return n; }
int main(void)
{
    her_num_windows = 2; her_windows[0] = (struct her_win_node){ APP_WEB_BROWSER, 100, 100, 800, 600, 1, 0, 0 }; her_windows[1] = (struct her_win_node){ APP_MEGADRIVE, 500, 200, 800, 600, 2, 0, 0 }; current_app = APP_MEGADRIVE; T = 1000;
    juega = 1; int n = cambios(0, 2000); CK(n >= 3 && n <= 4, "con un juego delante, el navegador 2 veces por segundo"); CK(cambios(1, 1000) >= 98, "el juego, siempre");
    juega = 0; n = cambios(0, 1000); CK(n >= 9 && n <= 11, "detras de otra cosa, 10 veces por segundo");
    her_windows[1].x = 100; her_windows[1].y = 90; her_windows[1].h = 700; pide = 0; CK(cambios(0, 1000) == 0 && !pide, "tapado del todo: nunca, y ni se le pregunta");
    opac = 80; CK(cambios(0, 1000) > 5, "con transparencia se ve: si"); opaca = 1; CK(cambios(0, 1000) == 0, "transparente, pero la activa opaca: tapado"); opac = 100; opaca = 0;
    her_windows[1].w = 700; CK(cambios(0, 1000) > 5, "asoma un poco: si"); her_windows[0].col = 9; CK(cambios(0, 1000) == 0, "debajo en su columna: nunca"); her_windows[0].col = 0;
    her_num_windows = 1; current_app = APP_WEB_BROWSER; CK(cambios(0, 1000) >= 98, "el navegador delante, siempre");
    printf("test_latido_1029: %d bien, %d mal\n", bien, mal); return mal != 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "p.c").write_text(C); subprocess.run(os.environ.get("HOST_CC", "gcc").split() + ["-std=gnu11", "-O1", "-Wall", "-Wextra", "-Werror", d + "/p.c", "-o", d + "/p"], check=True); sys.exit(subprocess.run([d + "/p"]).returncode)
