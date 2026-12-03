/* SOMA_464_PROBLEMAS: el modo Problemas de la Calculadora pintado de verdad en el anfitrion (fuentes reales, formulas con el motor
 * LaTeX de SOMA): el enunciado, la linea de tiempo de las siete fases, el cuaderno que se escribe mientras la IA (aqui, una falsa)
 * plantea y la calculadora calcula, el pie con lo que se esta haciendo, los ejemplos, copiar, la rueda y Esc.
 *   ./build/tests/test_calc_problema_464 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "png_enc.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t g_ms = 1000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
int keyboard_last_mods(void) { return 0; }
static char g_clip[65536]; static int g_clipseq;
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; g_clipseq++; return 0; }
uint32_t clip_seq(void) { return (uint32_t)g_clipseq; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
#define NF 16
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { if (nf >= NF) return -1; i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo_f; static void *g_hilo_arg; static int g_hilos;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; g_hilo_f = f; g_hilo_arg = a; g_hilos++; return (struct tcb *)1; }
static void (*g_al_dormir)(void);
void thread_sleep(uint32_t ms) { g_ms += ms; if (g_al_dormir) g_al_dormir(); }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t b, int32_t o, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)b; (void)o; (void)c; }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w16, uint32_t col)
{
    double ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, r = w16 / 32.0; if (r < 0.5) r = 0.5;
    int minx = (int)(ax < bx ? ax : bx) - (int)r - 2, maxx = (int)(ax > bx ? ax : bx) + (int)r + 2, miny = (int)(ay < by ? ay : by) - (int)r - 2, maxy = (int)(ay > by ? ay : by) + (int)r + 2;
    double dx = bx - ax, dy = by - ay, L2 = dx * dx + dy * dy;
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
        double px = x + 0.5, py = y + 0.5, t = L2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / L2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
        double qx = ax + t * dx - px, qy = ay + t * dy - py, d = qx * qx + qy * qy;
        double cov = r + 0.5 - __builtin_sqrt(d); if (cov <= 0) continue; if (cov > 1) cov = 1;
        fb_fill_rect_alpha(x, y, 1, 1, ((uint32_t)(cov * ((col >> 24) & 255)) << 24) | (col & 0xFFFFFF));
    }
}
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t c) { (void)cx; (void)cy; (void)r; (void)c; }

#include "../src/apps/calc_app.c"
static uint32_t *s404_fb; static int s404_w, s404_h; static int32_t s404_c[4];
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h) { s404_fb = g_fb; s404_w = g_fbw; s404_h = g_fbh; fb_get_clip(&s404_c[0], &s404_c[1], &s404_c[2], &s404_c[3]); g_fb = buf; g_fbw = (int)w; g_fbh = (int)h; fb_set_clip(0, 0, (int32_t)w, (int32_t)h); }
void fb_target_end(void) { g_fb = s404_fb; g_fbw = s404_w; g_fbh = s404_h; fb_set_clip(s404_c[0], s404_c[1], s404_c[2] - s404_c[0], s404_c[3] - s404_c[1]); }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *g_cap; static int g_shots;
static int WW = 1000, HH = 860;
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); calc_app_render(0, 0, (uint32_t)WW, (uint32_t)HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    uint32_t *rec = malloc((size_t)WW * HH * 4);
    for (int y = 0; y < HH; y++) memcpy(rec + (size_t)y * WW, g_fb + (size_t)y * g_fbw, (size_t)WW * 4);
    size_t n = png_encode_rgb(rec, WW, HH, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); g_shots++; }
    free(out); free(wk); free(rec);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nhit - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int clic(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; calc_app_click(x, y, 0, 0, (uint32_t)WW, (uint32_t)HH); pinta(); return 1; }
static void corre_hilo(void) { if (g_hilo_f) { thread_func_t f = g_hilo_f; g_hilo_f = 0; f(g_hilo_arg); } }
/* cuantos pixeles de un color (aprox.) hay en un rectangulo */
static int pixeles(int x, int y, int w, int h, uint32_t col)
{
    int n = 0;
    for (int j = y; j < y + h && j < g_fbh; j++) for (int i = x; i < x + w && i < g_fbw; i++) {
        uint32_t p = g_fb[(size_t)j * g_fbw + i];
        int dr = (int)((p >> 16) & 255) - (int)((col >> 16) & 255), dg = (int)((p >> 8) & 255) - (int)((col >> 8) & 255), db = (int)(p & 255) - (int)(col & 255);
        if (dr * dr + dg * dg + db * db < 900) n++;
    }
    return n;
}

/* ---------------------------------------------------------------- la IA falsa (pinta mientras "escribe") */
static const char *PLAN =
    "TIPO: F\303\255sica - Cinem\303\241tica, ca\303\255da libre\n"
    "OBJETIVO: el tiempo de ca\303\255da y la velocidad al llegar al suelo\n"
    "PLANTEAMIENTO: Es un movimiento uniformemente acelerado que parte del reposo: la altura es h = g t^2/2 y la velocidad v = g t.\n"
    "DATO: h | altura desde la que cae | 20 | m\n"
    "DATO: g | aceleraci\303\263n de la gravedad (constante) | 9.8 | m/s^2\n"
    "INCOGNITA: t | tiempo de ca\303\255da | s\n"
    "INCOGNITA: v | velocidad al llegar | m/s\n"
    "PASO: t | tiempo de ca\303\255da (de h = g t^2/2) | sqrt(2*h/g) | s\n"
    "PASO: v | velocidad al llegar (v = g t) | g*t | m/s\n"
    "COMPRUEBA: la altura recorrida en ese tiempo es la de partida | g*t^2/2 = h\n"
    "COMPRUEBA: por energ\303\255a | v^2 = 2*g*h\n";
/* SOMA_465: con una grafica (que usa los resultados) y una figura */
static const char *PLAN_FIG =
    "TIPO: F\303\255sica - Cinem\303\241tica, ca\303\255da libre\n"
    "OBJETIVO: el tiempo de ca\303\255da\n"
    "DATO: h | altura desde la que cae | 20 | m\n"
    "DATO: g | aceleraci\303\263n de la gravedad (constante) | 9.8 | m/s^2\n"
    "PASO: t | tiempo de ca\303\255da | sqrt(2*h/g) | s\n"
    "COMPRUEBA: la altura | g*t^2/2 = h\n"
    "GRAFICA: h - g*x^2/2 | 0 | t | altura frente al tiempo\n"
    "FIGURA: pol\303\255gono | A(0, 0), B(t, 0), C(t, h) | un tri\303\241ngulo cualquiera\n";
static int g_con_fig;
static char g_abierto[300];
static void abre(const char *r) { snprintf(g_abierto, sizeof g_abierto, "%s", r); }
static int g_vista_plan, g_llam;
static int falso(const char *sis, const char *pet, char *r, uint32_t cap)
{
    (void)pet; g_llam++;
    if (sis == PB_SIS_PLAN) {
        /* mientras llega: la mitad del plan en el streaming */
        uint32_t n = (uint32_t)strlen(PLAN) * 55 / 100; memcpy(pb_vivo_txt, PLAN, n); pb_vivo_txt[n] = 0; pb_vivo_n = n;
        calc_app_tick(); foto("464_2_llegando_el_plan");
        { int st[7]; p_fases(g_pv, st); g_vista_plan = g_pv->nd == 2 && g_pv->np == 0 && st[0] == 2 && st[1] == 1; }
        pb_vivo_n = 0;
        snprintf(r, cap, "%s", g_con_fig ? PLAN_FIG : PLAN); return 1;
    }
    snprintf(r, cap, "La piedra tarda {t} en llegar al suelo y llega a {v}. El resultado no depende de la masa de la piedra.");
    return 1;
}
static int g_fotos_calc;
static void al_dormir(void)                                              /* la pausa entre paso y paso: se ve avanzar */
{
    calc_app_tick();
    if (g_pv && g_pv->fase == PB_CALCULANDO && g_pv->actual == 1 && !g_fotos_calc) { g_fotos_calc = 1; foto("464_3_calculando"); }
}

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = 1400; g_fbh = 1000; g_fb = calloc((size_t)g_fbw * g_fbh, 4);
    calc_app_init();
    pb_modelo = falso; pb_pausa_ms = 300; g_al_dormir = al_dormir;
    /* --- el modo Problemas, vacio: los ejemplos --- */
    CK(clic(H_BOTON, A_PROB) && g_modo == 4, "boton Problemas");
    foto("464_1_vacio");
    int ex, ey; CK(busca_hit(H_PEJ, 0, &ex, &ey) && busca_hit(H_PEJ, 5, &ex, &ey), "se ven los ejemplos");
    CK(clic(H_PEJ, 0) && strstr(g_pbuf, "20 m"), "clic en un ejemplo: al enunciado");
    CK(busca_f(CONF) >= 0 && strstr(F[busca_f(CONF)].d, "modo=4"), "se recuerda el modo");
    /* --- resolver: Intro --- */
    calc_app_key(13);
    CK(problema_ocupado() && calc_app_ocupada(), "resolviendo en un hilo");
    corre_hilo();
    CK(g_vista_plan, "mientras llega el plan se ven los datos y la fase 2 late");
    CK(g_fotos_calc, "se ha visto calcular paso a paso");
    CK(!problema_ocupado() && calc_app_tick() == 1, "al acabar, a redibujar");
    pinta();
    CK(g_pv->fase == PB_HECHO && g_llam == 2, "resuelto con dos llamadas (fase %d, %d)", g_pv->fase, g_llam);
    { int st[7]; p_fases(g_pv, st); int t = 0; for (int i = 0; i < 7; i++) t += st[i] == 2; CK(t == 7, "las siete fases hechas"); }
    CK(strstr(g_pmd, "\\frac{10\\sqrt{2}}{7}") && strstr(g_pmd, "**se cumple**"), "el cuaderno tiene las formulas");
    CK(g_po.maths >= 8 && g_ph > 900, "formulas maquetadas: %d, alto %d", g_po.maths, g_ph);
    CK(pixeles(0, TB_H + 100, WW, 54, 0x00FACC15u) > 500, "la linea de tiempo en amarillo");
    foto("464_4_resuelto");
    /* --- la rueda sube; abajo del todo vuelve a seguir --- */
    calc_app_mouse(g_pcx + 50, g_pcy + 50, 0, 0, (uint32_t)WW, (uint32_t)HH, 3, 0, 0);
    CK(!g_pauto && g_psc > 0, "rueda: sube (%d)", g_psc);
    calc_app_mouse(g_pcx + 50, g_pcy + 50, 0, 0, (uint32_t)WW, (uint32_t)HH, 30, 0, 0);
    CK(g_psc == 0, "arriba del todo");
    foto("464_5_arriba");
    calc_app_mouse(g_pcx + 50, g_pcy + 50, 0, 0, (uint32_t)WW, (uint32_t)HH, -100, 0, 0);
    CK(g_pauto, "abajo del todo: sigue");
    /* --- copiar el cuaderno --- */
    CK(clic(H_PBTN, 4) && strstr(g_clip, "**Problema.** Se deja caer") && strstr(g_clip, "### 5 \302\267 C\303\241lculo"), "Copiar: Markdown con LaTeX");
    /* --- otro ejemplo con el boton, y uno que falla --- */
    CK(clic(H_PBTN, 3) && strlen(g_pbuf) > 20, "boton Ejemplo");
    pb_modelo = 0;
    calc_app_key(13); corre_hilo(); calc_app_tick(); pinta();
    CK(g_pv->fase == PB_FALLO, "sin IA: falla (%d)", g_pv->fase);
    { int st[7]; p_fases(g_pv, st); CK(st[0] == 3, "la primera fase en rojo"); }
    char m[700]; p_estado(m, sizeof m); CK(strstr(m, "No se ha podido"), "el pie lo dice: %s", m);
    foto("464_6_fallo");
    /* --- Esc borra el enunciado; con el vacio, cierra --- */
    CK(calc_app_key(27) == 1 && g_pbuf[0] == 0, "Esc borra");
    CK(calc_app_key(27) == 0, "Esc con el enunciado vacio: cerrar la ventana");
    /* --- SOMA_465: graficas y figuras en el cuaderno, y al Maquetador --- */
    {
        g_abierto[0] = 0;
        calc_app_pon_maquetador(abre);
        pb_modelo = falso; g_con_fig = 1; g_fotos_calc = 1;
        tf_set(&g_tp, "Se deja caer una piedra desde una altura de 20 m. \302\277Cu\303\241nto tarda en llegar al suelo?");
        calc_app_key(13); corre_hilo(); calc_app_tick(); pinta();
        CK(g_pv->fase == PB_HECHO && g_pv->g[0].ok && g_pv->fg[0].ok, "resuelto con grafica y figura (%d, %d, %d)", g_pv->fase, g_pv->g[0].ok, g_pv->fg[0].ok);
        CK(g_po.images == 2, "dos imagenes en el cuaderno (%d)", g_po.images);
        calc_app_mouse(g_pcx + 50, g_pcy + 50, 0, 0, (uint32_t)WW, (uint32_t)HH, 6, 0, 0);
        foto("465_1_graficas");
        CK(clic(H_PBTN, 5), "Maquetar");
        int t = busca_f("/usuario/Documentos/Problemas/problema_se_deja_caer_una_piedra.tex");
        int p1 = busca_f("/usuario/Documentos/Problemas/problema_se_deja_caer_una_piedra_fig1.png");
        int p2 = busca_f("/usuario/Documentos/Problemas/problema_se_deja_caer_una_piedra_fig2.png");
        CK(t >= 0 && p1 >= 0 && p2 >= 0, "el .tex y dos PNG (%d %d %d)", t, p1, p2);
        CK(t >= 0 && strstr(F[t].d, "\\includegraphics[width=0.8\\textwidth]{problema_se_deja_caer_una_piedra_fig1.png}") && strstr(F[t].d, "\\section*{5. C\303\241lculo"), "el documento enlaza las figuras");
        CK(p1 >= 0 && F[p1].n > 2000 && !memcmp(F[p1].d, "\x89PNG", 4), "PNG de la grafica (%u bytes)", p1 >= 0 ? F[p1].n : 0);
        CK(!strcmp(g_abierto, "/usuario/Documentos/Problemas/problema_se_deja_caer_una_piedra.tex"), "se abre en el Maquetador: %s", g_abierto);
        char m2[700]; pinta(); CK(strstr(g_pmsg, "Guardado en") && strstr(g_pmsg, "2 figuras") && strstr(g_pmsg, "PDF"), "el pie lo dice: %s", g_pmsg); (void)m2;
        foto("465_2_exportado");
        if (g_cap && p1 >= 0) { char r[300]; snprintf(r, sizeof r, "%s/465_3_figura1.png", g_cap); FILE *f = fopen(r, "wb"); if (f) { fwrite(F[p1].d, 1, F[p1].n, f); fclose(f); } snprintf(r, sizeof r, "%s/465_4_figura2.png", g_cap); f = fopen(r, "wb"); if (f && p2 >= 0) { fwrite(F[p2].d, 1, F[p2].n, f); } if (f) fclose(f); }
        g_con_fig = 0; calc_app_pon_maquetador(0);
    }
    /* --- desde el orbe: se abre en Problemas con el enunciado --- */
    clic(H_BOTON, A_CIENT);
    calc_app_problema("Un coche va a 72 km/h durante 5 minutos.");
    CK(g_modo == 4 && strstr(g_pbuf, "72 km/h"), "calc_app_problema");
    /* --- ventana estrecha --- */
    WW = 640; HH = 600; foto("464_7_estrecha"); WW = 1000; HH = 860;
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
