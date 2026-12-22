#!/usr/bin/env python3
"""SOMA_950_MONTAJE_ARRASTRA: arrastrar en Montaje. ruta_n (las rutas que llegan de Archivos, una por linea) se saca del fuente y se
ejecuta con listas raras; lo demas, que las piezas estan unidas. Donde cae cada cosa: test_montaje_arrastra_950.c."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
g, a = ((R / p).read_text(encoding="utf-8") for p in ("src/apps/montaje_gui.c", "src/ui/gui_arrastre.c"))
fallos = n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("  FALLO: " + m)
def fun(s, cab):
    i = s.find(cab + "\n{"); return s[i:s.find("\n}\n", i) + 3] if i >= 0 else ""
rn = fun(g, "static uint32_t ruta_n(const char *d, uint32_t n, uint32_t *i, char *r, uint32_t max)")
ck(rn, "ruta_n")
C = "#include <stdint.h>\n#include <stdio.h>\n#include <string.h>\n" + rn + r"""
static int f, c;
static void va(const char *d, uint32_t max, const char *esp) {
    char r[64], o[256] = ""; uint32_t i = 0, q = (uint32_t)strlen(d); int v = 0;
    while (ruta_n(d, q, &i, r, max) && ++v < 50) { strcat(o, r); strcat(o, "|"); }
    c++; if (strcmp(o, esp)) { f++; printf("  FALLO: '%s' -> '%s' (se esperaba '%s')\n", d, o, esp); } }
int main(void) {
    va("/usuario/a.mp4", 64, "/usuario/a.mp4|"); va("/a.mp4\n/b.mp4", 64, "/a.mp4|/b.mp4|"); va("\n\n/a.mp4\n\n/b.mp4\n", 64, "/a.mp4|/b.mp4|");
    va("", 64, ""); va("\n", 64, ""); va("/big/montaje/a.mp4", 64, "/montaje/a.mp4|"); va("/bigote.mp4", 64, "/bigote.mp4|");
    va("/uno_que_no_cabe.mp4\n/b.mp4", 10, "?|/b.mp4|");
    printf("ruta_n: %d comprobaciones, %d fallos\n", c, f); return f; }
"""
cc = os.environ.get("HOST_CC", "cc").split()
if shutil.which(cc[0]):
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / "a.c").write_text(C)
        r = subprocess.run(cc + ["-O1", "-w", "-o", t + "/a", t + "/a.c"], capture_output=True, text=True)
        ck(r.returncode == 0, "ruta_n compila suelta: " + r.stderr[:300])
        if r.returncode == 0:
            r = subprocess.run([t + "/a"], capture_output=True, text=True); print(r.stdout, end=""); ck(r.returncode == 0, "ruta_n")
m = fun(g, "int montaje_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick)")
ck("ar_activo ? sitio_en(mx, my, tab == 3, &t) : -1" in m and "anade_ruta(bib[b].ruta, bib[b].nombre, k)" in m, "soltar de la biblioteca: en el sitio de la marca, y un clic sin mover no anade")
ck("c == 27 && ar && ar_activo" in g, "Esc lo deja como estaba")
d = fun(g, "static void dibuja_lleva(void)")
ck("sitio_en(mx, my, mus, &t)" in d, "la marca usa la misma cuenta que soltar")
ck("montaje_gui_fuera();" in fun(a, "static void arr_mira(int32_t x, int32_t y)") and "montaje_gui_encima(g_arr.datos" in a and "montaje_gui_suelta(g_arr.datos" in a, "desde Archivos: encima, fuera y soltar")
print(f"test_montaje_arrastra_950.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
