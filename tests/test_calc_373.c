/* SOMA_373_MATEMATICO: la Calculadora pintada en el anfitrion con el motor de verdad: teclas, Intro, historial (flechas y clic),
 * modos basica / cientifica / matematicas, plantillas con el cursor dentro, grados, variables, copiar, errores y el hilo de calculo.
 *   ./build/tests/test_calc_373 [CARPETA]   (con carpeta: capturas PNG) */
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
void fb_line_aa(int32_t a, int32_t b, int32_t c, int32_t d, int32_t w, uint32_t col) { (void)a; (void)b; (void)c; (void)d; (void)w; (void)col; }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t c) { (void)cx; (void)cy; (void)r; (void)c; }   /* SOMA_376: el cursor de la grafica */

#include "../src/apps/calc_app.c"
/* SOMA_404_GRAFICA_FLUIDA: la grafica se pinta en una imagen aparte (fb_target_begin/end del nucleo) */
static uint32_t *s404_fb; static int s404_w, s404_h; static int32_t s404_c[4];
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h) { s404_fb = g_fb; s404_w = g_fbw; s404_h = g_fbh; fb_get_clip(&s404_c[0], &s404_c[1], &s404_c[2], &s404_c[3]); g_fb = buf; g_fbw = (int)w; g_fbh = (int)h; fb_set_clip(0, 0, (int32_t)w, (int32_t)h); }
void fb_target_end(void) { g_fb = s404_fb; g_fbw = s404_w; g_fbh = s404_h; fb_set_clip(s404_c[0], s404_c[1], s404_c[2] - s404_c[0], s404_c[3] - s404_c[1]); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
static int WW = 900, HH = 760;
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); calc_app_render(0, 0, (uint32_t)WW, (uint32_t)HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    /* solo la ventana */
    int ow = g_fbw, oh = g_fbh; uint32_t *rec = malloc((size_t)WW * HH * 4);
    for (int y = 0; y < HH; y++) memcpy(rec + (size_t)y * WW, g_fb + (size_t)y * ow, (size_t)WW * 4);
    size_t n = png_encode_rgb(rec, WW, HH, out, cap, wk); (void)oh;
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); g_shots++; }
    free(out); free(wk); free(rec);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nhit - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int clic(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; calc_app_click(x, y, 0, 0, (uint32_t)WW, (uint32_t)HH); pinta(); return 1; }
/* la tecla con esa etiqueta, en el teclado que se ve */
static int tecla_etq(const char *etq)
{
    pinta();
    for (int i = 0; i < g_nhit; i++) {
        if (g_hit[i].tipo != H_TECLA) continue;
        int v = g_hit[i].val; const struct tecla *tab = g_modo == 2 ? T_MAT : T_CIE; const struct tecla *t = v >= 100 ? tab + (v - 100) : T_BAS + v;
        if (!strcmp(t->etq, etq)) { calc_app_click(g_hit[i].x + 3, g_hit[i].y + 3, 0, 0, (uint32_t)WW, (uint32_t)HH); return 1; }
    }
    printf("   (no veo la tecla '%s')\n", etq);
    return 0;
}
static void teclea(const char *s) { for (; *s; s++) calc_app_key(*s); }
/* Intro y esperar al hilo */
static void calcula(void) { calc_app_key(13); CK(calc_app_ocupada(), "calcula en un hilo"); corre_hilo(); CK(calc_app_tick() == 1, "al terminar pide redibujar"); }
static const char *ultimo(void) { return g_nh ? g_h[g_nh - 1].res : ""; }
static const char *ultimo_aprox(void) { return g_nh ? g_h[g_nh - 1].aprox : ""; }
#define RES(esp) do { checks++; if (strcmp(ultimo(), esp)) { fails++; printf("FALLO %d: resultado '%s' (esperaba '%s')\n", __LINE__, ultimo(), esp); } } while (0)

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = 1400; g_fbh = 900; g_fb = calloc((size_t)g_fbw * g_fbh, 4);
    calc_app_init();
    foto("calc_373_inicio");
    /* ---- teclado de la basica: 12 + 7 * 3 = */
    clic(H_BOTON, A_BASICA);
    tecla_etq("1"); tecla_etq("2"); tecla_etq("+"); tecla_etq("7"); tecla_etq("\xC3\x97"); tecla_etq("3");
    CK(!strcmp(g_buf, "12+7*3"), "las teclas escriben la expresion");
    tecla_etq("="); corre_hilo(); calc_app_tick();
    RES("33");
    CK(g_buf[0] == 0, "la entrada se vacia tras calcular");
    /* fracciones exactas, con decimal exacto al lado */
    teclea("1/3+1/6"); calcula(); RES("1/2"); CK(!strcmp(ultimo_aprox(), "= 0.5"), "1/2 = 0.5 (decimal exacto)");
    teclea("2/3"); calcula(); RES("2/3"); CK(!strcmp(ultimo_aprox(), "\xE2\x89\x88 0.666666666666667"), "2/3 aproximado");
    /* coma decimal */
    teclea("2,5*4"); calcula(); RES("10");
    /* signo y retroceso */
    teclea("57"); tecla_etq("\xC2\xB1"); CK(!strcmp(g_buf, "-(57)"), "cambiar el signo"); tecla_etq("\xC2\xB1"); CK(!strcmp(g_buf, "57"), "y quitarlo");
    tecla_etq("\xE2\x8C\xAB"); CK(!strcmp(g_buf, "5"), "retroceso"); tecla_etq("C"); CK(!g_buf[0], "C borra la entrada");
    /* enteros enormes */
    teclea("2^200"); calcula(); RES("1606938044258990275541962092341162602522202993782792835301376");
    teclea("30!"); calcula(); RES("265252859812191058636308480000000");
    foto("calc_373_basica");
    /* ---- cientifica: plantillas con el cursor dentro */
    clic(H_BOTON, A_CIENT);
    tecla_etq("\xE2\x88\x9A"); teclea("8"); CK(!strcmp(g_buf, "sqrt(8)"), "sqrt( con el cursor dentro");
    calcula(); RES("2*sqrt(2)"); CK(strstr(ultimo_aprox(), "2.82842712474619") != 0, "aproximacion de 2*sqrt(2)");
    tecla_etq("sin"); tecla_etq("\xCF\x80"); teclea("/6"); CK(!strcmp(g_buf, "sin(pi/6)"), "sin(pi/6)"); calcula(); RES("1/2");
    teclea("ln(e^3)+log(1000)"); calcula(); RES("6");
    /* seleccion + funcion: la funcion envuelve lo seleccionado */
    teclea("x+1"); g_tf.anc = 0; g_tf.cur = 3; tecla_etq("ln"); CK(!strcmp(g_buf, "ln(x+1)"), "la funcion envuelve la seleccion"); tecla_etq("C");
    /* grados */
    clic(H_BOTON, A_GRADOS); CK(g_ses->grados == 1, "modo grados");
    teclea("sin(30)"); calcula(); RES("1/2");
    teclea("cos(60)+tan(45)"); calcula(); RES("3/2");
    teclea("asin(1)"); calcula(); RES("90");
    clic(H_BOTON, A_GRADOS); CK(g_ses->grados == 0, "vuelta a radianes");
    teclea("sin(30)"); calcula(); CK(!strcmp(ultimo(), "sin(30)") && strstr(ultimo_aprox(), "-0.988031624092862"), "sin(30) en radianes");
    /* variables, funciones y ans */
    teclea("a := 7"); calcula(); RES("a = 7");
    teclea("f(x) := x^2 + 1"); calcula(); RES("f(x) = x^2 + 1");
    teclea("f(a)"); calcula(); RES("50");
    tecla_etq("ans"); teclea("*2"); calcula(); RES("100");
    clic(H_BOTON, A_VARS); CK(strstr(ultimo(), "a = 7") && strstr(ultimo(), "f(x) = x^2 + 1"), "lista de variables");
    foto("calc_373_cientifica");
    /* ---- matematicas */
    clic(H_BOTON, A_MATE);
    tecla_etq("d/dx"); teclea("x^3*sin(x)"); CK(!strcmp(g_buf, "deriva(x^3*sin(x), x)"), "plantilla de la derivada"); calcula(); RES("x^3*cos(x) + 3*x^2*sin(x)");
    tecla_etq("\xE2\x88\xAB"); teclea("x*e^x"); calcula(); RES("x*e^x - e^x + C");
    tecla_etq("\xE2\x88\xAB\xE2\x82\x90\xE1\xB5\x87"); teclea("4/(1+x^2)"); calcula(); RES("pi");
    tecla_etq("resolver"); teclea("x^2-5x+6"); CK(!strcmp(g_buf, "resuelve(x^2-5x+6 = 0, x)"), "plantilla de resolver"); calcula(); RES("[x = 2, x = 3]");
    tecla_etq("l\xC3\xADm"); teclea("sin(x)/x"); calcula(); RES("1");
    tecla_etq("\xCE\xA3"); teclea("k^2"); calcula(); RES("n^3/3 + n^2/2 + n/6");
    tecla_etq("det"); teclea("[[1,2],[3,4]]"); calcula(); RES("-2");
    tecla_etq("EDO"); calcula(); RES("y = cos(x)");
    teclea("factoriza(x^4-1)"); calcula(); RES("(x - 1)*(x + 1)*(x^2 + 1)");
    teclea("aprox(pi, 40)"); calcula(); RES("3.141592653589793238462643383279502884197");
    foto("calc_373_matematicas");
    /* ---- errores claros */
    teclea("1/0"); calcula(); CK(!g_h[g_nh - 1].ok && strstr(ultimo(), "division por cero"), "error: division por cero");
    CK(!strcmp(g_buf, "1/0"), "con error la entrada se queda para corregirla");
    tecla_etq("C"); teclea("sin(("); calcula(); CK(!g_h[g_nh - 1].ok, "error de sintaxis");
    tecla_etq("C");
    /* ---- historial: flechas y clic */
    calc_app_key(16); CK(!strcmp(g_buf, "sin(("), "flecha arriba: la ultima orden");
    calc_app_key(16); CK(!strcmp(g_buf, "1/0"), "otra mas");
    calc_app_key(14); calc_app_key(14); CK(!g_buf[0], "abajo hasta vaciar");
    /* clic en un resultado lo inserta */
    int idx = -1; for (int i = 0; i < g_nh; i++) if (!strcmp(g_h[i].res, "[x = 2, x = 3]")) idx = i;
    pinta(); g_scroll = 0;
    { int x, y; pinta(); if (busca_hit(H_HIST, g_nh - 3, &x, &y)) { calc_app_click(x, y, 0, 0, (uint32_t)WW, (uint32_t)HH); } }
    CK(strstr(g_buf, "3.141592653589793238462643383279502884197") != 0, "clic en un resultado del historial lo copia a la entrada");
    (void)idx;
    tecla_etq("C");
    /* rueda */
    calc_app_mouse(200, 200, 0, 0, (uint32_t)WW, (uint32_t)HH, 3, 0, 0); CK(g_scroll > 0, "la rueda sube por el historial"); g_scroll = 0;
    /* copiar */
    teclea("6*7"); calcula(); g_clip[0] = 0; calc_app_clip_op(CLIP_OP_COPY); CK(!strcmp(g_clip, "42"), "Ctrl+C sin seleccion copia el resultado");
    /* Esc: borra; vacia, cierra */
    teclea("123"); CK(calc_app_key(27) == 1 && !g_buf[0], "Esc borra la entrada"); CK(calc_app_key(27) == 0, "Esc con la entrada vacia cierra");
    /* resultados largos se parten en lineas */
    teclea("2^2000"); calcula(); CK(strlen(ultimo()) == 603, "2^2000 entero"); foto("calc_373_largo");
    /* ventana estrecha */
    WW = 540; HH = 620; clic(H_BOTON, A_CIENT); foto("calc_373_estrecha");
    { int x, y; CK(busca_hit(H_TECLA, 19, &x, &y) && x < WW && y < HH, "con la ventana estrecha se ve la tecla ="); }
    WW = 900; HH = 760;
    /* la expresion que llega de fuera (orden calculadora <expr>) */
    calc_app_pon("integra(sin(x)^2, x, 0, pi)", 1); corre_hilo(); calc_app_tick(); RES("pi/2");
    /* la configuracion se guarda */
    CK(busca_f(CONF) >= 0 && strstr(F[busca_f(CONF)].d, "modo=1"), "se guarda el modo");
    printf("calculadora: %d/%d bien, %d capturas, %d hilos de calculo\n", checks - fails, checks, g_shots, g_hilos);
    return fails ? 1 : 0;
}
