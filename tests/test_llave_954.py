#!/usr/bin/env python3
"""SOMA_954_LLAVE: el aviso de que el pendrive de SOMA se ha soltado o ha vuelto (gui_llave.c, ejecutado con un USB de mentira) y que con la
pantalla bloqueada no se ve ni se guarda nada de lo de detras."""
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
src = lee("src/ui/gui_llave.c").replace("#ifdef __x86_64__", "#if 1").replace('#include "usbdisk.h"', "").replace('#include "xhci.h"', "")
C = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint64_t ms = 1000; static int listo = 1, gen_ = 5, reexplora, activo = 1, sistema = 0, hilos, hilo_falla, urgentes, avisos, recargas, foco;
struct usbdisk_info { int active; }; static struct usbdisk_info I; static const struct usbdisk_info *usbdisk_info(void) { I.active = activo; return &I; }
static uint64_t timer_get_uptime_ms(void) { return ms; } static int xhci_rescanning(void) { return reexplora; } static uint32_t xhci_msc_generation(void) { return (uint32_t)gen_; }
static int xhci_msc_ready(void) { return listo; } static int usbdisk_disco_sistema(void) { return sistema; } static void gui_despierta(void) {}
struct tcb { int x; }; static struct tcb T; static void (*pend)(void *);
static struct tcb *thread_create(const char *q, void (*f)(void *), void *a) { (void)q; (void)a; if (hilo_falla) return 0; hilos++; pend = f; return &T; }
static void corre(void) { if (pend) { void (*f)(void *) = pend; pend = 0; f(0); } }
static void clip_aviso_urgente(const char *m, uint32_t t) { (void)t; urgentes++; (void)m; } static void clip_toast_ms(const char *m, uint32_t t) { (void)m; (void)t; avisos++; }
enum app_mode { APP_FILE_MANAGER = 3, APP_NOTEPAD = 4 }; static struct { enum app_mode app; int term_slot; } her_windows[4] = { { APP_FILE_MANAGER, 1 }, { APP_FILE_MANAGER, 2 }, { APP_NOTEPAD, 7 } }; static int her_num_windows = 3;
static void fm_select(int s) { (void)s; } void fm_refresh(void) { recargas++; } static void her_win_focus(enum app_mode a, int s) { (void)a; foco = s; }
""" + src + r"""
static int f, n;
#define CK(c, t) do { n++; if (!(c)) { f++; printf("  FALLO: %s\n", t); } } while (0)
static int pasa(int veces) { int r = 0; while (veces--) { ms += 500; r |= llave_tick(); corre(); } return r; }
int main(void) {
    CK(!pasa(20) && !hilos, "sin cambios no se comprueba nada");
    reexplora = 1; listo = 0; CK(!pasa(6) && !hilos, "mientras se reexplora, se espera");
    reexplora = 0; CK(pasa(3) && urgentes == 1 && avisos == 0 && recargas == 2 && foco == 7, "soltado: un aviso, Archivos se recarga y la ventana de delante sigue elegida");
    CK(!pasa(20) && urgentes == 1, "no se repite");
    listo = 1; gen_++; sistema = -1; CK(!pasa(4) && avisos == 0, "otro pendrive en su sitio: sigue sin estar el de SOMA");
    gen_++; sistema = 0; CK(pasa(4) && avisos == 1 && urgentes == 1, "ha vuelto: se dice");
    hilo_falla = 1; listo = 0; CK(!pasa(4), "sin memoria para el hilo no se cuelga"); hilo_falla = 0; CK(pasa(4) && urgentes == 2, "y lo mira a la proxima");
    printf("gui_llave: %d comprobaciones, %d fallos\n", n, f); return f; }
"""
cc = os.environ.get("HOST_CC", "cc").split()
if shutil.which(cc[0]):
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / "a.c").write_text(C)
        r = subprocess.run(cc + ["-O1", "-w", "-o", t + "/a", t + "/a.c"], capture_output=True, text=True)
        ck(r.returncode == 0, "compila suelta: " + r.stderr[:400])
        if r.returncode == 0:
            r = subprocess.run([t + "/a"], capture_output=True, text=True); print(r.stdout, end=""); ck(r.returncode == 0, "ejecutado")
blq, clip, con = lee("src/ui/gui_bloqueo.c"), lee("src/ui/clipboard.c"), lee("src/ui/console.c")
run = fun(blq, "static void her_bloqueo_run(uint32_t w, uint32_t h, int modo)")
ck(0 < run.find("clip_tapa(1)") < run.find("blq_comprueba(") and run.rfind("clip_tapa(0)") > run.rfind("blq_comprueba("), "bloqueada: tapado desde antes de pedir la contrasena hasta el final")
ck("fb_cguard_keep(0)" in run and "fb_tr_off()" in run, "bloqueada: ni las esquinas ni la mezcla de la ventana de detras")
d = fun(clip, "void clip_overlay_draw(void)")
ck(0 < d.find("if (g_clip_tapado) return;") < d.find("g_ov_open") and d.find("if (g_clip_tapado) return;") < d.find("g_toast[0]"), "tapado: ni avisos ni historial del portapapeles")
ck("console_take_cierra()" in blq and "kbd_cierra_ms < 700u" in con, "un Alt+F4 con la pantalla bloqueada no cierra nada al volver")
print(f"test_llave_954.py: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
