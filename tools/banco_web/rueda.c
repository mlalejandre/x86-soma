/* SOMA_1305_SCROLL: BANCO_SCROLL=puntos por segundo: desplazarse de verdad por la pagina ya cargada, en tiempo real, con el mismo codigo que publica los fotogramas en el
 * equipo (motor.sh saca publish() y lo que usa de src/user/websvc.c). Hace de nucleo: 60 veces por segundo manda por donde va la pagina y mira que se veria: si lo pintado
 * llega (y va por donde debe), si la pagina se queda quieta o si falta un trozo (en blanco). Es lo que se nota como tirones */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "web_r3_abi.h"
#include "../../src/apps/web_page.h"
#include "../../src/apps/web_layout.h"
#include "../../src/apps/web_font.h"
#include "../../src/drivers/fb.h"
#include "web_anillo.h"
static uint32_t *g_sup;
#undef W3_SURF_VA
#define W3_SURF_VA ((uintptr_t)g_sup)
static struct w3_state g_S, *S = &g_S; static struct wpage *P;
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double cpu(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
uint64_t web_now_ms(void);
static uint64_t bs_hora(void) { return web_now_ms(); }
#define timer_get_uptime_ms bs_hora
/* lo que se ve: el ultimo fotograma anunciado */
static struct { int lo, n, w, fl, sx, smin, smax, sy; } g_v; static int g_veces, g_enteras;
#define ws3(a, b, c, d) anunciado()
static void anunciado(void) { g_v.lo = S->frame_sy; g_v.n = S->frame_h; g_v.w = S->frame_w; g_v.fl = S->frame_flags; g_v.sx = S->frame_sx; g_v.smin = S->fix_symin; g_v.smax = S->fix_symax; g_v.sy = P->sy; g_veces++; g_enteras += S->frame_nuevo == 1; }
static void fill_state(void) { }
static uint32_t state_hash(void) { return 0; }
static void post_state(void) { }
#include "publica.inc"
static int ve(int sy, int vh)                                            /* 0 bien; 1 lo de antes, sin moverse; 2 falta un trozo */
{
    if (!(g_v.fl & (W3F_FIXED | W3F_CAPAS))) return sy >= g_v.lo && sy + vh <= g_v.lo + g_v.n ? 0 : 2;
    if (!(g_v.fl & W3F_CAPAS)) return sy == g_v.lo ? 0 : 1;
    return sy >= g_v.lo && sy + vh <= g_v.lo + g_v.n ? 0 : 2;
}
/* lo que ensenaria el nucleo (web_r3_blit), contra la vista pintada entera: cuantos puntos se notan */
static int g_mir, g_dif, g_px;
static void comprueba(int sy)
{
    static uint32_t *a, *b; const int w = P->vw, vh = P->vh; if (g_v.fl != W3F_CAPAS && g_v.fl) return;
    if (sy < s_val0 || sy + vh > s_val1 || (g_v.fl && (sy < g_v.smin || sy > g_v.smax)) || P->lay_busy || s_paint_due) return;
    if (!a) { a = malloc((size_t)w * (size_t)vh * 4); b = malloc((size_t)w * (size_t)vh * 4); }
    for (int y = 0; y < vh; y++) memcpy(a + (size_t)y * (size_t)w, g_sup + (size_t)an_fila(s_base, s_cap, sy + y) * (size_t)w, (size_t)w * 4);
    if (g_v.fl) for (int i = 0; i < S->nfix; i++) for (int y = S->fix[i][1]; y < S->fix[i][1] + S->fix[i][3]; y++) {
        const uint32_t *f = g_sup + ((size_t)s_cap + (size_t)y) * (size_t)w; const int x0 = S->fix[i][0], n = S->fix[i][2]; if (!(S->fix_alfa >> i & 1)) { memcpy(a + (size_t)y * (size_t)w + x0, f + x0, (size_t)n * 4); continue; }
        fb_target_begin(a, (uint32_t)w, (uint32_t)vh); fb_mezcla_pre(x0, y, f + x0, n, 255); fb_target_end();
    }
    const int sx = P->lay->scroll_x, s1 = P->lay->scroll_y, lo = P->lay->fij_lo, hi = P->lay->fij_hi, mal = P->lay->fij_mal, nf = P->lay->nfij; int32_t fj[16][4]; memcpy(fj, P->lay->fij, sizeof fj);
    fb_target_begin(b, (uint32_t)w, (uint32_t)vh); fb_fill_rect(0, 0, (uint32_t)w, (uint32_t)vh, 0xFFFFFF); wl_paint(P->lay, 0, 0, w, vh, P->sx, sy); fb_target_end();
    P->lay->scroll_x = sx; P->lay->scroll_y = s1; P->lay->fij_lo = lo; P->lay->fij_hi = hi; P->lay->fij_mal = mal; P->lay->nfij = nf; memcpy(P->lay->fij, fj, sizeof fj);
    int d = 0, x0 = w, y0 = vh, x1 = 0, y1 = 0; for (int y = 0; y < vh; y++) for (int x = 0; x < w; x++) { uint32_t p = a[y * w + x], q = b[y * w + x]; int m = 0; for (int k = 0; k < 24; k += 8) { int e = (int)(p >> k & 255) - (int)(q >> k & 255); if (e < 0) e = -e; if (e > m) m = e; } if (m > 6) { d++; if (x < x0) x0 = x; if (y < y0) y0 = y; if (x > x1) x1 = x; if (y > y1) y1 = y; } }
    g_mir++; if (d) { g_dif++; g_px += d; if (getenv("BANCO_SCROLL_VE")) { fprintf(stderr, "DISTINTO en %d: %d puntos, de %d,%d a %d,%d (%d fijos)\n", sy, d, x0, y0, x1, y1, S->nfix);
        static int ya; if (!ya++) for (int k = 0; k < 2; k++) { FILE *f = fopen(k ? "/tmp/dis_bien.ppm" : "/tmp/dis_capas.ppm", "wb"); fprintf(f, "P6 %d %d 255\n", w, vh); for (int i = 0; i < w * vh; i++) { uint32_t c = (k ? b : a)[i]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); } fclose(f); } } }
}
extern volatile int g_pfn;                                               /* el perfil (BANCO_PERFIL), solo de esto */
void banco_scroll(struct wpage *p, int vel, int det)
{
    P = p; if (!P->lay || !g_sup) g_sup = malloc((size_t)W3_SURF_MAX + 4096); int vh = P->vh, H = wp_doc_height(P), tope = H - vh; if (tope > vh * 14) tope = vh * 14;
    if (tope <= 0) { printf("SCROLL no cabe desplazarse\n"); return; }
    P->sy = 0; for (int i = 0; i < 40; i++) { wp_tick(P, web_now_ms()); publish(0); struct timespec z = { 0, 8000000 }; nanosleep(&z, 0); }
    int malos[3] = { 0 }, n = 0, turnos = 0, t16 = 0, racha = 0, peor_r = 0; double cp = 0, peor = 0, ct = 0; g_veces = g_enteras = 0; g_pfn = 0; const double t0 = ahora(), dur = tope * 1000.0 / vel; int prox = 0;
    for (;;) {
        /* lo que se ha visto en los refrescos que han pasado mientras el motor trabajaba (con lo anunciado antes de ponerse) */
        double t = ahora() - t0; if (t > 2 * dur) break;
        int sy = t < dur ? (int)(t * vel / 1000) : tope - (int)((t - dur) * vel / 1000); if (sy < 0) sy = 0;
        const int en = (int)(t / 16.667); if (prox < en) prox = en;
        P->sy = sy; double a = ahora(), c0 = cpu(); typeof(g_v) antes = g_v; const uint32_t g0 = P->gen; const int e0 = g_enteras; int x = wp_tick(P, web_now_ms()); double b = ahora(); publish(1); double f = ahora(); (void)x;
        if (P->sy != sy) sy = P->sy;
        cp += cpu() - c0; ct += b - a; turnos++; if (f - a > peor) peor = f - a; if (f - a > 16.7) t16++;
        if (det && f - a > det) fprintf(stderr, "TURNO en %d: %.1f ms (pagina %.1f, pintar %.1f)%s gen +%u fl %d [%d..%d)\n", sy, f - a, b - a, f - b, g_enteras > e0 ? " ENTERA" : "", P->gen - g0, g_v.fl, g_v.lo, g_v.lo + g_v.n);
        /* refrescos que caen de [a, f): con lo de antes; el siguiente, con lo nuevo */
        for (; t0 + (prox + 1) * 16.667 < f; prox++) { double q = (prox + 1) * 16.667; int s2 = q < dur ? (int)(q * vel / 1000) : tope - (int)((q - dur) * vel / 1000); typeof(g_v) d = g_v; g_v = antes; int r = ve(s2, vh); g_v = d; malos[r]++; n++; if (r) { if (++racha > peor_r) peor_r = racha; } else racha = 0; }
        { int r = ve(sy, vh); malos[r]++; n++; if (r) { if (++racha > peor_r) peor_r = racha; if (det) fprintf(stderr, "  NO en %d: %d\n", sy, r); } else racha = 0; prox++; }
        while (s_falta_margen && ahora() + 1 < t0 + prox * 16.667) { double q = ahora(), k0 = cpu(); wp_tick(P, web_now_ms()); publish(0); cp += cpu() - k0; q = ahora() - q; if (q > peor) peor = q; if (det && q > det) fprintf(stderr, "MARGEN en %d: %.1f ms\n", sy, q); if (now_falta() > 1) break; struct timespec w = { 0, 1000000 }; nanosleep(&w, 0); }
        double z = t0 + prox * 16.667 - ahora(); if (z > 0) { struct timespec w = { 0, (long)(z * 1e6) }; nanosleep(&w, 0); }
    }
    if (getenv("BANCO_SCROLL_MIRA")) { for (int k = 0; k <= 60; k++) { const int q = (int)((int64_t)tope * (k <= 30 ? k : 60 - k) / 30); P->sy = q; wp_tick(P, web_now_ms()); publish(1); comprueba(P->sy); for (int i = 0; i < 6; i++) publish(0); P->sy = q + (k <= 30 ? 90 : -90) < 0 ? 0 : q + 90 > tope ? tope : q + (k <= 30 ? 90 : -90); publish(1); comprueba(P->sy); }
        printf("SCROLL capas contra entera: %d vistas miradas, %d distintas (%d puntos)\n", g_mir, g_dif, g_px); }
    printf("SCROLL %d cuadros: bien %.1f %%, quieta %d, a medias %d, seguidos %d; motor %.0f %% ocupado, turno %.2f ms (pagina %.2f), peor %.1f, de mas de 16 ms: %d; enteras %d de %d%s%s\n", n, malos[0] * 100.0 / n, malos[1], malos[2], peor_r, cp * 100 / (2 * dur), cp / turnos, ct / turnos, peor, t16, g_enteras, g_veces, scan_flags() & 1 ? " fijos" : "", g_v.fl & W3F_CAPAS ? " capas" : "");
}
