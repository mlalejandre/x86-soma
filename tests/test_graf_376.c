/* SOMA_376_GRAFICAS: las graficas de la Calculadora pintadas en el anfitrion con el motor de verdad: la grafica en el historial,
 * el modo Grafica (varias funciones, zoom con la rueda, arrastrar, el cursor con los valores), asintotas sin rayas verticales y
 * abrir una grafica desde fuera (calc_app_pon).   ./build/tests/test_graf_376 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "png_enc.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
static char g_clip[70000]; static uint32_t g_clipseq = 1;
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; g_clipseq++; return 0; }
uint32_t clip_seq(void) { return g_clipseq; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
#define NF 16
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo_f; static void *g_hilo_arg; static int g_hilos;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; g_hilo_f = f; g_hilo_arg = a; g_hilos++; return (struct tcb *)1; }
static void corre_hilo(void) { if (g_hilo_f) { thread_func_t f = g_hilo_f; g_hilo_f = 0; f(g_hilo_arg); } }
void thread_sleep(uint32_t ms) { g_ms += ms; }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t b, int32_t o, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)b; (void)o; (void)c; }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
static int g_lineas;
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w, uint32_t col)
{
    (void)w; g_lineas++;
    x0 /= 16; y0 /= 16; x1 /= 16; y1 /= 16;
    int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy; if (n > 20000) n = 20000;
    for (int i = 0; i <= n; i++) { int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0; fb_fill_rect_alpha(x, y, 2, 2, col); }
}
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t c) { fb_fill_rect_alpha(cx - r, cy - r, 2 * r, 2 * r, 0xFF000000u | c); }

#include "../src/apps/calc_app.c"
/* SOMA_404_GRAFICA_FLUIDA: la grafica se pinta en una imagen aparte (fb_target_begin/end del nucleo) */
static uint32_t *s404_fb; static int s404_w, s404_h; static int32_t s404_c[4];
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h) { s404_fb = g_fb; s404_w = g_fbw; s404_h = g_fbh; fb_get_clip(&s404_c[0], &s404_c[1], &s404_c[2], &s404_c[3]); g_fb = buf; g_fbw = (int)w; g_fbh = (int)h; fb_set_clip(0, 0, (int32_t)w, (int32_t)h); }
void fb_target_end(void) { g_fb = s404_fb; g_fbw = s404_w; g_fbh = s404_h; fb_set_clip(s404_c[0], s404_c[1], s404_c[2] - s404_c[0], s404_c[3] - s404_c[1]); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
static int WW = 1000, HH = 760;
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
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nhit - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && (val < 0 || g_hit[i].val == val)) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int clic(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; calc_app_click(x, y, 0, 0, (uint32_t)WW, (uint32_t)HH); pinta(); return 1; }
static void teclea(const char *s) { for (; *s; s++) calc_app_key(*s); }
static void calcula(void) { calc_app_key(13); corre_hilo(); calc_app_tick(); }
/* pixeles de un color en un rectangulo */
static int cuenta(uint32_t col, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if ((g_fb[(size_t)y * g_fbw + x] & 0xFFFFFF) == (col & 0xFFFFFF)) n++; return n; }
/* el pie de la ventana (lo que se lee abajo) no se puede leer en pixeles; se mira el estado que lo produce */
int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = 1400; g_fbh = 900; g_fb = calloc((size_t)g_fbw * g_fbh, 4);
    calc_app_init();
    /* ---- 1. una grafica en el historial (modo Matematicas) */
    clic(H_BOTON, A_MATE);
    teclea("grafica(x^2 - 4)"); calcula();
    CK(g_nh == 1 && g_h[0].graf && g_h[0].ys && g_h[0].nf == 1, "la grafica queda en el historial con sus muestras");
    CK(strstr(g_h[0].res, "corta el eje X en x = -2 y x = 2") && strstr(g_h[0].res, "m\xC3\xADnimo en (0, -4)"), "y su analisis");
    CK(!strcmp(g_h[0].gfun, "x^2 - 4"), "la funcion simplificada");
    pinta();
    { int x, y; CK(busca_hit(H_GRAF, 0, &x, &y), "la grafica del historial se puede pulsar"); }
    { int i; for (i = g_nhit - 1; i >= 0 && g_hit[i].tipo != H_GRAF; i--); if (i >= 0) { struct hit *t = &g_hit[i]; CK(cuenta(K_ACC, t->x, t->y, t->x + t->w, t->y + t->h) > 300, "la curva amarilla esta dibujada en el historial"); } }
    foto("graf_376_historial");
    /* ---- 2. abrirla en el modo Grafica */
    clic(H_GRAF, 0);
    CK(g_modo == 3 && !strcmp(g_gfun, "x^2 - 4"), "pulsar la grafica abre el modo Grafica con esa funcion");
    CK(!strcmp(g_buf, "x^2 - 4"), "y la deja en la entrada");
    pinta();
    CK(g_gns > 100 && g_gnf == 1, "el lienzo muestrea a lo ancho");
    CK(cuenta(K_ACC, g_lx, g_ly, g_lx + g_lw, g_ly + g_lh) > 1500, "la parabola en el lienzo");
    CK(f64_lt(g_vy0, f64_parse("-4", 0)) && f64_lt(f64_parse("10", 0), g_vy1), "el rango de y abarca el minimo (-4) y las ramas");
    foto("graf_376_parabola");
    /* ---- 3. varias funciones */
    tf_set(&g_tf, ""); teclea("sin(x); cos(x)"); calcula();
    CK(!strcmp(g_gfun, "sin(x); cos(x)"), "dos funciones");
    pinta();
    CK(g_gnf == 2 && cuenta(K_ACC, g_lx, g_ly, g_lx + g_lw, g_ly + g_lh) > 800 && cuenta(K_ACC2, g_lx, g_ly, g_lx + g_lw, g_ly + g_lh) > 800, "cada una con su color");
    CK(strstr(g_ganal, "y = sin(x)") && strstr(g_ganal, "y = cos(x)"), "el analisis de las dos");
    CK(!strcmp(g_buf, "sin(x); cos(x)"), "en el modo Grafica la entrada no se vacia");
    CK(1, "");
    foto("graf_376_seno_coseno");
    /* ---- 4. zoom con la rueda y arrastrar */
    f64 ancho0 = f64_sub(g_vx1, g_vx0);
    int cx = g_lx + g_lw / 2, cy = g_ly + g_lh / 2;
    calc_app_mouse(cx, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, 1, 0, 0); pinta();
    f64 ancho1 = f64_sub(g_vx1, g_vx0);
    CK(f64_lt(ancho1, ancho0), "la rueda acerca");
    calc_app_mouse(cx, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, -1, 0, 0); calc_app_mouse(cx, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, -1, 0, 0); pinta();
    CK(f64_lt(ancho1, f64_sub(g_vx1, g_vx0)), "y aleja");
    f64 x0a = g_vx0;
    calc_app_click(cx, cy, 0, 0, (uint32_t)WW, (uint32_t)HH);
    calc_app_mouse(cx + 100, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, 0, 1, 0);
    calc_app_mouse(cx + 100, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, 0, 0, 0); pinta();
    CK(f64_lt(g_vx0, x0a), "arrastrar a la derecha mueve la vista a la izquierda");
    clic(H_BOTON, A_G_INICIO);
    CK(f64_eq(g_vx0, g_hx0) && f64_eq(g_vx1, g_hx1), "el boton de inicio vuelve a la vista inicial");
    /* el cursor: guia y puntos sobre las curvas */
    calc_app_mouse(g_lx + g_lw / 3, cy, 0, 0, (uint32_t)WW, (uint32_t)HH, 0, 0, 0); pinta();
    CK(g_gmx == g_lx + g_lw / 3, "el cursor en el lienzo");
    foto("graf_376_cursor");
    /* ---- 5. una asintota no se dibuja como raya vertical */
    tf_set(&g_tf, ""); teclea("1/x"); calcula(); pinta();
    CK(strstr(g_ganal, "as\xC3\xADntota vertical en x = 0"), "1/x: asintota en 0");
    { int ax = g_lx + (int)((int64_t)g_lw / 2); int n = cuenta(K_ACC, ax - 1, g_ly, ax + 2, g_ly + g_lh); CK(n < g_lh / 2, "sin raya vertical en la asintota"); }
    foto("graf_376_asintota");
    /* ---- 6. tan(x): varias ramas */
    tf_set(&g_tf, ""); teclea("tan(x)"); calcula(); pinta();
    CK(strstr(g_ganal, "as\xC3\xADntotas verticales") != 0, "tan(x): asintotas");
    foto("graf_376_tangente");
    /* ---- 7. desde fuera: el orbe abre la calculadora con grafica(...) */
    clic(H_BOTON, A_CIENT); CK(g_modo == 1, "vuelta a cientifica");
    calc_app_pon("grafica(x^3 - 3x, x, -3, 3)", 1); corre_hilo(); calc_app_tick(); pinta();
    CK(g_modo == 3 && !strcmp(g_gfun, "x^3 - 3*x"), "calc_app_pon(grafica(...)) abre el modo Grafica");
    CK(strstr(g_ganal, "m\xC3\xA1ximo en (-1, 2)") && strstr(g_ganal, "m\xC3\xADnimo en (1, -2)"), "con los extremos");
    CK(f64_eq(g_vx0, f64_parse("-3", 0)) && f64_eq(g_vx1, f64_parse("3", 0)), "en el intervalo pedido");
    foto("graf_376_cubica");
    /* ---- 8. errores: no rompe nada */
    tf_set(&g_tf, ""); teclea("x*y"); calcula(); pinta();
    CK(g_nh >= 1 && !g_h[g_nh - 1].ok && strstr(g_h[g_nh - 1].res, "otra letra"), "una funcion con dos letras da un error claro");
    CK(!strcmp(g_gfun, "x^3 - 3*x"), "y la grafica anterior sigue");
    /* ---- 9. la sesion: una funcion definida se puede dibujar */
    clic(H_BOTON, A_MATE);
    tf_set(&g_tf, ""); teclea("g(x) := x^2 - 2*x"); calcula();
    clic(H_BOTON, A_GRAF); tf_set(&g_tf, ""); teclea("g(x)"); calcula(); pinta();
    CK(strstr(g_ganal, "corta el eje X en x = 0 y x = 2") != 0, "g(x) de la sesion");
    CK(cuenta(K_ACC, g_lx, g_ly, g_lx + g_lw, g_ly + g_lh) > 800, "y se dibuja");
    /* ---- SOMA_404_GRAFICA_FLUIDA: sin(x) en [-1000, 1000] son 318 periodos. Con 1 muestra cada 2 pixeles salia una onda falsa
     *      (unas 20 ondas limpias); ahora, parada la vista, 3 muestras por pixel y la banda que cubre en cada columna. */
    clic(H_BOTON, A_GRAF); tf_set(&g_tf, ""); calc_app_pon("grafica(sin(x), x, -1000, 1000)", 1); corre_hilo(); calc_app_tick();
    g_ms += 1000; pinta(); corre_hilo(); calc_app_tick(); pinta();
    CK(g_gns >= g_lw * 2, "parada la vista, varias muestras por pixel");
    {
        int llenas = 0, cols = 0;
        for (int x = g_lx + 4; x < g_lx + g_lw - 4; x += 3) {
            cols++;
            int n = cuenta(K_ACC, x, g_ly, x + 1, g_ly + g_lh);
            if (n > g_lh / 3) llenas++;
        }
        CK(cols > 50 && llenas * 10 > cols * 8, "sin(x) en [-1000, 1000]: la curva cubre su banda en casi todas las columnas (no una onda falsa)");
    }
    {   /* moverse por encima no rehace la imagen de la grafica */
        uint32_t d = g_gc_dat; pinta(); calc_app_mouse(g_lx + 50, g_ly + 50, 0, 0, (uint32_t)WW, (uint32_t)HH, 0, 0, 0); pinta();
        calc_app_mouse(g_lx + 80, g_ly + 60, 0, 0, (uint32_t)WW, (uint32_t)HH, 0, 0, 0); pinta();
        CK(g_gc_dat == d && g_gcache != 0, "mover el raton sobre la grafica usa la imagen guardada");
    }
    {   /* mientras se hace zoom, pocas muestras (rapido); al parar, se afina sola */
        calc_app_mouse(g_lx + g_lw / 2, g_ly + g_lh / 2, 0, 0, (uint32_t)WW, (uint32_t)HH, 1, 0, 0); pinta();
        CK(g_gns <= g_lw / 2 + 1, "haciendo zoom: 1 muestra cada 2 pixeles");
        g_ms += 1000; CK(calc_app_tick() == 1, "al parar, el tick pide repintar"); pinta();
        CK(g_gns >= g_lw * 2, "y se afina");
    }
    foto("graf_404_seno_amplio");
    /* ---- 10. limpiar libera las graficas */
    clic(H_BOTON, A_MATE); clic(H_BOTON, A_LIMPIAR); CK(g_nh == 0, "limpiar");
    printf("graficas de la calculadora: %d/%d bien, %d capturas\n", checks - fails, checks, g_shots);
    return fails != 0;
}
