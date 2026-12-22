#!/usr/bin/env python3
"""SOMA_951_USO_DIARIO: lo que salio al recorrer el sistema como un usuario. Se ejecutan sacadas del fuente ag_nombre_dia3 (los dias del
calendario) y scan_carpeta (la galeria de Imagenes, con una carpeta de mentira); lo demas, que las piezas estan unidas."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
lee = lambda p: (R / p).read_text(encoding="utf-8")
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
def fun(s, cab):
    i = s.find(cab + "\n{"); return s[i:s.find("\n}\n", i) + 3] if i >= 0 else ""
ag, iv, g, hz, con, lat = (lee(p) for p in ("src/apps/agenda_core.c", "src/apps/imgview.c", "src/ui/gui.c", "src/ui/gui_horizonte.c", "src/ui/console.c", "src/ui/gui_latido.c"))
dias = ag[ag.index("static const char *const DIAS[7]"):]; dias = dias[:dias.index(";") + 1]
nd = [l for l in ag.split("\n") if l.startswith("const char *ag_nombre_dia(int d)")][0]
d3 = fun(ag, "void ag_nombre_dia3(int d, char out[8])"); sc = fun(iv, "static int scan_carpeta(const char *dir)")
antes = [l for l in iv.split("\n") if l.startswith("static int gal_antes(")][0]
ck(d3 and sc, "ag_nombre_dia3 y scan_carpeta")
C = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
""" + dias + "\n" + nd + "\n" + d3 + r"""
#define MAXG 6
struct exfat_dirent { char name[768]; uint64_t size; uint32_t first_cluster, mtime; uint16_t attr; uint8_t is_dir, nofat; };
static char g_gal[MAXG][256]; static int g_ng; static struct exfat_dirent D[40]; static int nd_;
static int s_len(const char *s) { return (int)strlen(s); }
static void s_cpy(char *d, const char *s, int m) { snprintf(d, (size_t)m, "%s", s); }
static void s_cat(char *d, const char *s, int m) { int k = s_len(d); snprintf(d + k, (size_t)(m - k), "%s", s); }
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int is_img(const char *s) { return strstr(s, ".png") || strstr(s, ".JPG"); }
static int unid_ruta(const char *r, const char **x) { (void)x; return strncmp(r, "/usuario", 8) ? -1 : 0; }
static int unid_listar(const char *r, struct exfat_dirent *o, int max, int *t) { (void)r; *t = nd_; int k = nd_ < max ? nd_ : max; if (o) memcpy(o, D, (size_t)k * sizeof *o); return o ? k : nd_; }
#define kmalloc malloc
#define kfree free
""" + antes + "\n" + sc + r"""
static void pon(const char *n, int dir, int oculto) { memset(&D[nd_], 0, sizeof D[0]); strcpy(D[nd_].name, n); D[nd_].is_dir = (uint8_t)dir; D[nd_].attr = oculto ? 2 : 0; nd_++; }
#define CK(c, ...) do { n++; if (!(c)) { f++; printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main(void) { int f = 0, n = 0; char t[8]; static const char *const E[7] = { "lun", "mar", "mi\303\251", "jue", "vie", "s\303\241b", "dom" };
    for (int i = 0; i < 7; i++) { ag_nombre_dia3(i, t); CK(!strcmp(t, E[i]), "dia %d: '%s'", i, t); }
    pon("c.png", 0, 0); pon("B.JPG", 0, 0); pon("sub.png", 1, 0); pon("notas.txt", 0, 0); pon(".oculta.png", 0, 0); pon("x.png", 0, 1); pon("a.png", 0, 0);
    CK(scan_carpeta("/usuario/Im") == 3 && !strcmp(g_gal[0], "/usuario/Im/a.png") && !strcmp(g_gal[1], "/usuario/Im/B.JPG") && !strcmp(g_gal[2], "/usuario/Im/c.png"), "solo imagenes, por nombre: %d %s %s %s", g_ng, g_gal[0], g_gal[1], g_gal[2]);
    g_ng = 0; CK(scan_carpeta("/workspace") == 0, "fuera de una unidad, no");
    g_ng = 0; nd_ = 0; for (int i = 0; i < 20; i++) { char q[16]; sprintf(q, "%c.png", 'z' - i); pon(q, 0, 0); }
    CK(scan_carpeta("/usuario/Im") == MAXG && !strcmp(g_gal[0], "/usuario/Im/g.png") && !strcmp(g_gal[5], "/usuario/Im/l.png"), "si no caben, las primeras y en orden: %s %s", g_gal[0], g_gal[5]);
    g_ng = 0; nd_ = 0; { char q[300]; memset(q, 'a', 260); strcpy(q + 250, ".png"); pon(q, 0, 0); } CK(scan_carpeta("/usuario/Im") == 0, "una ruta que no cabe no se corta: se deja fuera");
    printf("uso diario: %d comprobaciones, %d fallos\n", n, f); return f; }
"""
cc = os.environ.get("HOST_CC", "cc").split()
if shutil.which(cc[0]):
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / "a.c").write_text(C)
        r = subprocess.run(cc + ["-O1", "-w", "-o", t + "/a", t + "/a.c"], capture_output=True, text=True)
        ck(r.returncode == 0, "compila suelta: " + r.stderr[:400])
        if r.returncode == 0:
            r = subprocess.run([t + "/a"], capture_output=True, text=True); print(r.stdout, end=""); ck(r.returncode == 0, "ejecutado")
ck("if (sc == 0x3E && lalt_down)" in con and "console_take_cierra() && !gui_bloqueo_activo" in g and "hz_cierra(her_num_windows - 1)" in g, "Alt+F4 cierra por la ruta de la X (con su aviso), y no con la pantalla bloqueada")
cap = fun(hz, "static int hz_captura_teclado(void)")
ck("ssh_app_en_sesion()" in cap and "md_app_en_juego()" in cap, "la tarjeta «Estas en...» solo si la aplicacion se queda el teclado de verdad")
ck("hzp_letra_previa(c); R->elegida = HZR_INICIO" in hz, "escribir en la tarjeta lleva al panel")
ck("clip_toast_firma()" in lat and "clip_toast_quita()" in fun(hz, "static void hz_cierra(int idx)"), "los avisos se borran al irse")
ck("font_draw_string" not in lee("src/ui/clipboard.c"), "avisos y portapapeles, con la letra del sistema")
ck('"Notepad"' not in g and '"Bloc de notas"' not in lee("src/ui/gui_abrir.c"), "Notas se llama igual en todas partes")
print(f"test_uso_diario_951.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
