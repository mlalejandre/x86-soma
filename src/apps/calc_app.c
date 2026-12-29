/* SOMA_373_MATEMATICO: ver calc_app.h */
#include <stdint.h>
#include <stddef.h>
#include "calc_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "mate.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "fs.h"
#include "thread.h"
#include "idt.h"

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_ACC   0x00FACC15u          /* amarillo: el color del matematico */
#define K_ACC2  0x0038BDF8u
#define K_RED   0x00F87171u
#define K_OK    0x0034D399u
#define TB_H 46
#define CONF "/etc/calculadora.conf"

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }

/* ---------------------------------------------------------------- estado */
#define HIST 80
struct entrada { char expr[480]; char res[1600]; char aprox[400]; char nota[240]; int ok;
                 int graf, nf, ns; char gfun[600], gvar[16]; f64 gx0, gx1, gy0, gy1; f64 *ys; };   /* SOMA_376_GRAFICAS: una grafica en el historial */
static struct entrada *g_h; static int g_nh, g_scroll;
static struct mate_sesion *g_ses;
static struct tfield g_tf; static char g_buf[1200];
static int g_init, g_modo = 1, g_hpos = -1;          /* 0 basica, 1 cientifica, 2 matematicas, 3 grafica (SOMA_376), 4 problemas (SOMA_464) */
static uint32_t g_ver = 1;
static char g_msg[200];
/* el calculo, en un hilo */
static volatile int g_estado;                          /* 0 libre, 1 calculando, 2 hecho */
static char g_pend[1200];
static struct mate_res *g_res;
static uint64_t g_t0;

static void guarda_conf(void)
{
    char b[64]; b[0] = 0;
    cat(b, "modo=", sizeof b); char m[2] = { (char)('0' + g_modo), 0 }; cat(b, m, sizeof b);
    cat(b, "\ngrados=", sizeof b); cat(b, g_ses && g_ses->grados ? "1" : "0", sizeof b); cat(b, "\n", sizeof b);
    (void)vfs_write(CONF, b, sl(b));
}
static void lee_conf(void)
{
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (!b) return;
    for (uint32_t i = 0; i + 6 < n; i++) {
        if (b[i] == 'm' && b[i + 1] == 'o' && b[i + 2] == 'd' && b[i + 3] == 'o' && b[i + 4] == '=' && b[i + 5] >= '0' && b[i + 5] <= '4') g_modo = b[i + 5] - '0';
        if (b[i] == 'g' && b[i + 1] == 'r' && b[i + 6] == '=' && i + 7 < n && g_ses) g_ses->grados = b[i + 7] == '1';
    }
    kfree(b);
}
void calc_app_init(void)
{
    if (g_init) return;
    g_h = (struct entrada *)kmalloc(sizeof(struct entrada) * HIST);
    g_ses = (struct mate_sesion *)kmalloc(sizeof *g_ses);
    g_res = (struct mate_res *)kmalloc(sizeof *g_res);
    if (!g_h || !g_ses || !g_res) return;
    for (uint32_t i = 0; i < sizeof *g_ses; i++) ((uint8_t *)g_ses)[i] = 0;
    g_nh = 0;
    tf_init(&g_tf, g_buf, sizeof g_buf, 0);
    g_init = 1;
    lee_conf();
}
uint32_t calc_app_version(void) { return g_ver; }
int problema_ocupado(void);
int calc_app_ocupada(void) { return g_estado == 1 || problema_ocupado(); }   /* SOMA_464: o resolviendo un problema */

static void calcula_hilo(void *a)
{
    (void)a;
    mate_evalua(g_ses, g_pend, g_res);
    g_estado = 2;
}
static void lanza(const char *texto)
{
    if (!g_init || g_estado == 1) return;
    while (*texto == ' ') texto++;
    if (!*texto) return;
    mate_coma_decimal(texto, g_pend, sizeof g_pend);
    g_estado = 1; g_t0 = timer_get_uptime_ms();
    cpy(g_msg, "Calculando...", sizeof g_msg);
    if (!thread_create("calculadora", calcula_hilo, 0)) {
        /* sin hilo: aqui mismo */
        mate_evalua(g_ses, g_pend, g_res); g_estado = 2;
    }
    ++g_ver;
}
/* ---------------------------------------------------------------- SOMA_376_GRAFICAS: las curvas */
#define GNS 360                                        /* muestras de una grafica del historial */
#define GMAXF 4
/* SOMA_404_GRAFICA_FLUIDA: hasta 3 muestras por pixel (sin(x) en [-1000, 1000] son 318 periodos: con 1 muestra cada 2 pixeles
 * se dibujaba una onda falsa mucho mas lenta). Mientras se arrastra o se hace zoom se muestrea como antes (1 cada 2 pixeles) y al
 * parar se afina. La rejilla, las etiquetas y las curvas se pintan en una imagen aparte y solo se rehacen si cambia la vista:
 * mover el raton por encima ya no las vuelve a pintar (eran 13-17 ms en cada movimiento). */
#define GNS_MAX 4800
static uint64_t g_gtoque;                               /* la ultima vez que se movio o se hizo zoom (ms) */
static uint32_t *g_gcache; static int g_gc_w, g_gc_h, g_gc_ns, g_gc_nf; static f64 g_gc_v[4]; static uint32_t g_gc_dat, g_gdat;
static int graf_ns_obj(int w);
static const uint32_t GCOL[GMAXF] = { K_ACC, K_ACC2, 0x00F472B6u, 0x0034D399u };
static f64 Dv(const char *t) { return f64_parse(t, 0); }
/* el estado del modo Grafica */
static char g_gfun[600], g_gvar[16] = "x", g_ganal[1600];
static int g_gnf, g_gns, g_gsucio, g_gmx = -1, g_gmy = -1, g_garr, g_garr_x, g_garr_y;
static f64 g_vx0, g_vx1, g_vy0, g_vy1, g_hx0, g_hx1, g_hy0, g_hy1;     /* vista y vista inicial */
static f64 *g_gys;
static int g_lx, g_ly, g_lw, g_lh;                                      /* el lienzo (para el raton) */
/* separa "f; g; h" en hasta 4 funciones */
static int parte_funs(const char *s, char out[GMAXF][200])
{
    int n = 0, k = 0, prof = 0;
    for (const char *p = s; ; p++) {
        if (*p == '(' || *p == '[') prof++;
        if (*p == ')' || *p == ']') prof--;
        if (!*p || (*p == ';' && prof <= 0)) {
            while (k && out[n][k - 1] == ' ') k--;
            out[n][k] = 0;
            if (k && n < GMAXF) n++;
            k = 0;
            if (!*p || n >= GMAXF) break;
            continue;
        }
        if (n < GMAXF && k < 199 && !(k == 0 && *p == ' ')) out[n][k++] = *p;
    }
    return n;
}
/* muestrea las funciones (ys: nf * ns) entre x0 y x1; 1 si el motor estaba ocupado */
static int muestrea(const char *funs, const char *var, f64 x0, f64 x1, int ns, f64 *ys, int *nf)
{
    char fs[GMAXF][200]; int n = parte_funs(funs, fs); *nf = n;
    for (int i = 0; i < n; i++) {
        char err[120];
        int r = mate_muestrea(g_ses, fs[i], var, x0, x1, ns, ys + i * ns, 0, err, sizeof err);
        if (r == 1) return 1;
        if (r) for (int k = 0; k < ns; k++) ys[i * ns + k] = F64_NAN;
    }
    return 0;
}
/* el rango de y que se ve bien: del percentil 3 al 97 de las muestras (los polos no aplastan la curva), con margen; el 0 si esta cerca */
static void rango_y(const f64 *ys, int n, f64 *y0, f64 *y1)
{
    static f64 v[GMAXF * GNS_MAX]; int m = 0;                          /* SOMA_404: GNS_MAX (antes 1600) */
    for (int i = 0; i < n && m < (int)(sizeof v / sizeof v[0]); i++) if (f64_is_finite(ys[i])) v[m++] = ys[i];
    if (!m) { *y0 = Dv("-10"); *y1 = Dv("10"); return; }
    /* ordenar (shell sort) */
    for (int g = m / 2; g > 0; g /= 2) for (int i = g; i < m; i++) { f64 t = v[i]; int j = i; while (j >= g && f64_lt(t, v[j - g])) { v[j] = v[j - g]; j -= g; } v[j] = t; }
    f64 lo = v[(m * 3) / 100], hi = v[m - 1 - (m * 3) / 100];
    if (m < 40) { lo = v[0]; hi = v[m - 1]; }
    f64 r = f64_sub(hi, lo);
    if (f64_lt(r, Dv("1e-9"))) { lo = f64_sub(lo, F64_ONE); hi = f64_add(hi, F64_ONE); r = Dv("2"); }
    /* el eje X a la vista si no queda muy lejos */
    if (f64_lt(F64_ZERO, lo) && f64_lt(lo, f64_mul(r, Dv("0.6")))) lo = 0;
    if (f64_lt(hi, F64_ZERO) && f64_lt(f64_neg(hi), f64_mul(r, Dv("0.6")))) hi = 0;
    r = f64_sub(hi, lo);
    *y0 = f64_sub(lo, f64_mul(r, Dv("0.12"))); *y1 = f64_add(hi, f64_mul(r, Dv("0.12")));
}
/* el paso de la cuadricula (1, 2 o 5 por 10^k) para unas 8 divisiones; dec = decimales de las etiquetas */
static f64 paso_rejilla(f64 r, int *dec, int div)
{
    f64 D8 = f64_from_i64(div < 3 ? 3 : div > 10 ? 10 : div);
    f64 s = F64_ONE; int d = 0;
    if (!f64_is_finite(r) || !f64_lt(F64_ZERO, r)) { *dec = 0; return F64_ONE; }
    for (int i = 0; i < 40 && f64_lt(f64_mul(s, Dv("10")), f64_div(r, D8)); i++) s = f64_mul(s, Dv("10"));
    for (int i = 0; i < 40 && f64_lt(f64_div(r, D8), s); i++) { s = f64_div(s, Dv("10")); d++; }
    f64 q = f64_div(r, s);
    if (f64_lt(f64_mul(D8, Dv("5")), q)) s = f64_mul(s, Dv("5"));
    else if (f64_lt(f64_mul(D8, Dv("2")), q)) s = f64_mul(s, Dv("2"));
    *dec = d;
    return s;
}
static void prec6(f64 v, char *b)          /* 6 cifras sin ceros de mas */
{
    f64_to_precision(v, 6, b);
    int e = 0, pt = 0, n = 0; for (; b[n]; n++) { if (b[n] == 'e') e = 1; if (b[n] == '.') pt = 1; }
    if (pt && !e) { while (n && b[n - 1] == '0') b[--n] = 0; if (n && b[n - 1] == '.') b[--n] = 0; }
}
static void num_eti(f64 v, int dec, char *o)
{
    char b[F64_STR_MAX];
    if (f64_lt(f64_abs(v), Dv("1e-12"))) v = 0;
    if (f64_lt(Dv("1e7"), f64_abs(v)) || (dec > 6)) f64_to_precision(v, 4, b); else f64_to_fixed(v, dec, b);
    cpy(o, b, 40);
}
static void graf_activa(const struct entrada *e);
static void apunta_resultado(void)
{
    if (g_nh == HIST) { if (g_h[0].ys) kfree(g_h[0].ys); for (int i = 1; i < HIST; i++) g_h[i - 1] = g_h[i]; g_nh--; }
    struct entrada *e = &g_h[g_nh++];
    e->ys = 0;
    cpy(e->expr, g_pend, sizeof e->expr);
    e->ok = g_res->ok;
    cpy(e->res, g_res->ok ? g_res->txt : g_res->err, sizeof e->res);
    e->aprox[0] = 0;
    if (g_res->ok && g_res->aprox[0]) { cpy(e->aprox, g_res->aprox_exacta ? "= " : "\xE2\x89\x88 ", sizeof e->aprox); cat(e->aprox, g_res->aprox, sizeof e->aprox); }
    cpy(e->nota, g_res->nota, sizeof e->nota);
    if (e->ys) { kfree(e->ys); e->ys = 0; }
    e->graf = 0;
    if (g_res->ok && g_res->graf[0]) {                    /* SOMA_376_GRAFICAS */
        e->graf = 1; cpy(e->gfun, g_res->graf, sizeof e->gfun); cpy(e->gvar, g_res->gvar, sizeof e->gvar);
        e->gx0 = g_res->gx0; e->gx1 = g_res->gx1; e->ns = GNS;
        e->ys = (f64 *)kmalloc(sizeof(f64) * GNS * GMAXF);
        if (e->ys) {
            int r = muestrea(e->gfun, e->gvar, e->gx0, e->gx1, GNS, e->ys, &e->nf);
            if (r) { kfree(e->ys); e->ys = 0; } else rango_y(e->ys, e->nf * GNS, &e->gy0, &e->gy1);
        }
        graf_activa(e);
    }
    g_scroll = 0; g_hpos = -1;
    if (g_res->ok && !(g_modo == 3 && g_res->graf[0])) tf_set(&g_tf, "");
    else if (g_res->ok && g_modo == 3) tf_set(&g_tf, g_res->graf);     /* SOMA_376: en el modo Grafica quedan las funciones ("x^2 - 4; sin(x)") */
    g_msg[0] = 0;
}
/* SOMA_376_GRAFICAS: en el modo Grafica, "f; g" se dibuja con grafica([f, g], x, desde, hasta) (la vista actual si ya hay una) */
static void lanza_grafica(const char *t)
{
    while (*t == ' ') t++;
    if (!*t) return;
    char b[1200];
    const char *q = t; int ya = 0; { const char *g = "grafica("; int k = 0; while (g[k] && (q[k] | 32) == g[k]) k++; ya = !g[k]; }
    if (ya) cpy(b, t, sizeof b);
    else {
        char fs[GMAXF][200]; int n = parte_funs(t, fs);
        cpy(b, "grafica([", sizeof b);
        for (int i = 0; i < n; i++) { if (i) cat(b, ", ", sizeof b); cat(b, fs[i], sizeof b); }
        cat(b, "]", sizeof b);
        if (g_gfun[0] && f64_lt(g_vx0, g_vx1)) {
            char v[F64_STR_MAX]; cat(b, ", x, ", sizeof b); f64_to_precision(g_vx0, 10, v); cat(b, v, sizeof b); cat(b, ", ", sizeof b); f64_to_precision(g_vx1, 10, v); cat(b, v, sizeof b);
        }
        cat(b, ")", sizeof b);
    }
    lanza(b);
}
static int p_tick(void);                                  /* SOMA_464_PROBLEMAS (calc_problema.inc) */
int calc_app_tick(void)
{
    if (!g_init) return 0;
    if (g_estado == 2) { apunta_resultado(); g_estado = 0; ++g_ver; return 1; }
    if (g_modo == 4) { if (p_tick()) { ++g_ver; return 1; } return 0; }    /* SOMA_464_PROBLEMAS */
    if (g_modo == 3 && g_gsucio && g_estado == 0) { ++g_ver; return 1; }   /* SOMA_376_GRAFICAS: el motor estaba ocupado al dibujar */
    if (g_modo == 3 && g_gfun[0] && g_lw > 1 && g_gns && g_gns != graf_ns_obj(g_lw) && g_estado == 0) { ++g_ver; return 1; }   /* SOMA_404: afinar al parar */
    if (g_estado == 1) {
        static uint64_t ult;
        uint64_t t = timer_get_uptime_ms();
        if (t - ult > 500) { ult = t; ++g_ver; return 1; }               /* "Calculando... 3 s" */
    }
    return 0;
}
void calc_app_pon(const char *expr, int calcula)
{
    calc_app_init(); if (!g_init) return;
    if (expr) { const char *q = expr; while (*q == ' ') q++; static const char *const G[] = { "grafica(", "dibuja(", "representa(", 0 };   /* SOMA_376: se abre en Grafica */
                for (int i = 0; G[i]; i++) { int k = 0; while (G[i][k] && (q[k] | 32) == G[i][k]) k++; if (!G[i][k]) { g_modo = 3; guarda_conf(); } } }
    tf_set(&g_tf, expr ? expr : "");
    if (calcula) lanza(g_buf);
    ++g_ver;
}

/* ---------------------------------------------------------------- dibujo */
struct hit { int x, y, w, h, tipo, val; };
enum { H_BOTON = 1, H_TECLA, H_HIST, H_HIST_EXPR, H_CAMPO, H_GRAF, H_LIENZO, H_PBTN, H_PEJ, H_PCAMPO };   /* SOMA_464: las tres ultimas, Problemas */
#define MAXH 160
static struct hit g_hit[MAXH]; static int g_nhit;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nhit < MAXH) { struct hit *t = &g_hit[g_nhit++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int fl) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, fl) : n * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255); return; }
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), s, col, 1);
}
static void txn(int x, int top, int h, const char *s, uint32_t n, int px, uint32_t col, int fl)
{
    if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, n, px, col, fl, 255); return; }
    char b[256]; uint32_t k = n < 255 ? n : 255; for (uint32_t i = 0; i < k; i++) b[i] = s[i]; b[k] = 0; tx(x, top, h, b, px, col, fl);
}
static int twn(const char *s, uint32_t n, int px, int fl) { return has_wf() ? wf_width(s, n, px, fl) : (int)n * 8; }
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }
enum { A_BASICA = 1, A_CIENT, A_MATE, A_GRADOS, A_COPIAR, A_LIMPIAR, A_VARS, A_GRAF, A_G_MAS, A_G_MENOS, A_G_INICIO, A_PROB };
static int boton(int x, int y, int w, const char *t, int on, int val)
{
    if (!w) w = tw(t, 13, 0) + 22;
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF3A3410u : 0xFF151E2Eu);
    tx(x + (w - tw(t, 13, 0)) / 2, y, 30, t, 13, on ? K_ACC : K_TXT, 0);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}
/* teclas: etiqueta, texto que inserta ('|' = donde queda el cursor), tipo */
enum { T_INS = 0, T_IGUAL, T_BORRA, T_ATRAS, T_SIGNO, T_ANS };
struct tecla { const char *etq, *ins; uint8_t tipo, estilo; };     /* estilo: 0 numero, 1 operador, 2 funcion, 3 igual, 4 control */
static const struct tecla T_BAS[] = {
    { "C", "", T_BORRA, 4 }, { "\xE2\x8C\xAB", "", T_ATRAS, 4 }, { "%", "%", T_INS, 1 }, { "\xC3\xB7", "/", T_INS, 1 },
    { "7", "7", T_INS, 0 }, { "8", "8", T_INS, 0 }, { "9", "9", T_INS, 0 }, { "\xC3\x97", "*", T_INS, 1 },
    { "4", "4", T_INS, 0 }, { "5", "5", T_INS, 0 }, { "6", "6", T_INS, 0 }, { "\xE2\x88\x92", "-", T_INS, 1 },
    { "1", "1", T_INS, 0 }, { "2", "2", T_INS, 0 }, { "3", "3", T_INS, 0 }, { "+", "+", T_INS, 1 },
    { "\xC2\xB1", "", T_SIGNO, 1 }, { "0", "0", T_INS, 0 }, { ".", ".", T_INS, 0 }, { "=", "", T_IGUAL, 3 },
};
static const struct tecla T_CIE[] = {
    { "sin", "sin(|)", T_INS, 2 }, { "cos", "cos(|)", T_INS, 2 }, { "tan", "tan(|)", T_INS, 2 }, { "(", "(", T_INS, 2 }, { ")", ")", T_INS, 2 },
    { "asin", "asin(|)", T_INS, 2 }, { "acos", "acos(|)", T_INS, 2 }, { "atan", "atan(|)", T_INS, 2 }, { "x\xC2\xB2", "^2", T_INS, 2 }, { "x\xCA\xB8", "^", T_INS, 2 },
    { "ln", "ln(|)", T_INS, 2 }, { "log", "log(|)", T_INS, 2 }, { "e\xCB\xA3", "e^(|)", T_INS, 2 }, { "\xE2\x88\x9A", "sqrt(|)", T_INS, 2 }, { "\xCA\xB8\xE2\x88\x9Ax", "raiz(|, 3)", T_INS, 2 },
    { "\xCF\x80", "pi", T_INS, 2 }, { "e", "e", T_INS, 2 }, { "n!", "!", T_INS, 2 }, { "1/x", "1/(|)", T_INS, 2 }, { "|x|", "abs(|)", T_INS, 2 },
    { "mod", " mod ", T_INS, 2 }, { "\xC3\x97" "10\xCB\xA3", "*10^", T_INS, 2 }, { "ans", "ans", T_ANS, 2 }, { "a:=", " := ", T_INS, 2 }, { "\xE2\x89\x88", "aprox(|)", T_INS, 2 },
};
static const struct tecla T_MAT[] = {
    { "d/dx", "deriva(|, x)", T_INS, 2 }, { "\xE2\x88\xAB", "integra(|, x)", T_INS, 2 }, { "\xE2\x88\xAB\xE2\x82\x90\xE1\xB5\x87", "integra(|, x, 0, 1)", T_INS, 2 }, { "l\xC3\xADm", "limite(|, x, 0)", T_INS, 2 }, { "\xCE\xA3", "sumatorio(|, k, 1, n)", T_INS, 2 },
    { "resolver", "resuelve(| = 0, x)", T_INS, 2 }, { "sistema", "resuelve([|, ], [x, y])", T_INS, 2 }, { "factor", "factoriza(|)", T_INS, 2 }, { "simplif.", "simplifica(|)", T_INS, 2 }, { "expandir", "expande(|)", T_INS, 2 },
    { "matriz", "[[|1, 2], [3, 4]]", T_INS, 2 }, { "det", "det(|)", T_INS, 2 }, { "inversa", "inversa(|)", T_INS, 2 }, { "autoval.", "autovalores(|)", T_INS, 2 }, { "EDO", "edo(y'' + y = 0, y(0) = 1, y'(0) = 0|)", T_INS, 2 },
    { "x", "x", T_INS, 2 }, { "y", "y", T_INS, 2 }, { "=", "=", T_INS, 2 }, { ",", ", ", T_INS, 2 }, { "taylor", "taylor(|, x, 0, 5)", T_INS, 2 },
    { "primo?", "esprimo(|)", T_INS, 2 }, { "factores", "factores(|)", T_INS, 2 }, { "mcd", "mcd(|, )", T_INS, 2 }, { "fracci\xC3\xB3n", "fraccion(|)", T_INS, 2 }, { "50 cifras", "aprox(|, 50)", T_INS, 2 },
};
static int g_hover = -1;
static void tecla(int x, int y, int w, int h, const struct tecla *t, int id)
{
    uint32_t fondo = t->estilo == 0 ? 0xFF1C2638u : t->estilo == 1 ? 0xFF1A2A44u : t->estilo == 3 ? 0xFF8A6D0Au : t->estilo == 4 ? 0xFF3A1F25u : 0xFF151E2Eu;
    if (g_hover == id) fondo += 0x00101010u;
    fb_fill_rrect_aa(x, y, w, h, 8, fondo);
    int px = t->estilo == 0 || t->estilo == 3 ? 18 : t->estilo == 1 ? 18 : 13;
    uint32_t col = t->estilo == 3 ? 0x00FFFFFFu : t->estilo == 1 ? K_ACC : t->estilo == 4 ? 0x00FCA5A5u : K_TXT;
    int ww = tw(t->etq, px, 0);
    if (ww > w - 6) { px = 11; ww = tw(t->etq, px, 0); }
    tx(x + (w - ww) / 2, y, h, t->etq, px, col, t->estilo == 3 ? WF_BOLD : 0);
    hit(x, y, w, h, H_TECLA, id);
}
#include "calc_problema.inc"                           /* SOMA_464_PROBLEMAS */
/* ---------------------------------------------------------------- SOMA_376_GRAFICAS: dibujo */
static int a_px(f64 v, f64 v0, f64 v1, int p0, int len, int inv)
{
    f64 t = f64_div(f64_sub(v, v0), f64_sub(v1, v0));
    if (inv) t = f64_sub(F64_ONE, t);
    f64 q = f64_mul(t, f64_from_i64(len));
    if (f64_lt(q, Dv("-100000"))) return p0 - 100000;
    if (f64_lt(Dv("100000"), q)) return p0 + 100000;
    return p0 + (int)f64_to_i64(f64_round(q));
}
/* ejes, cuadricula con etiquetas y las curvas (ys: nf * ns muestras entre x0 y x1) */
static void pinta_curvas(int x, int y, int w, int h, const f64 *ys, int nf, int ns, f64 x0, f64 x1, f64 y0, f64 y1, int etiquetas)
{
    rect(x, y, w, h, 0x00070A12u);
    if (w < 20 || h < 20) return;
    fb_set_clip(x, y, w, h);
    int dx, dy;
    f64 sx = paso_rejilla(f64_sub(x1, x0), &dx, w / 90), sy = paso_rejilla(f64_sub(y1, y0), &dy, h / 45);
    /* rejilla */
    int64_t kx0 = f64_to_i64(f64_floor(f64_div(x0, sx))), kx1 = f64_to_i64(f64_ceil(f64_div(x1, sx)));
    int64_t ky0 = f64_to_i64(f64_floor(f64_div(y0, sy))), ky1 = f64_to_i64(f64_ceil(f64_div(y1, sy)));
    if (kx1 - kx0 > 200) kx1 = kx0 + 200;
    if (ky1 - ky0 > 200) ky1 = ky0 + 200;
    for (int64_t k = kx0; k <= kx1; k++) { int px = a_px(f64_mul(f64_from_i64(k), sx), x0, x1, x, w, 0); if (px >= x && px < x + w) rect(px, y, 1, h, k ? 0x00141C2Cu : 0x00141C2Cu); }
    for (int64_t k = ky0; k <= ky1; k++) { int py = a_px(f64_mul(f64_from_i64(k), sy), y0, y1, y, h, 1); if (py >= y && py < y + h) rect(x, py, w, 1, 0x00141C2Cu); }
    /* ejes */
    int ax = a_px(0, x0, x1, x, w, 0), ay = a_px(0, y0, y1, y, h, 1);
    int ejex = ay >= y && ay < y + h, ejey = ax >= x && ax < x + w;
    if (ejex) rect(x, ay, w, 1, 0x00526079u);
    if (ejey) rect(ax, y, 1, h, 0x00526079u);
    if (etiquetas) {
        int ly = ejex ? ay + 3 : y + h - 18; if (ly > y + h - 18) ly = ay - 17;
        int lx = ejey ? ax + 4 : x + 4;
        for (int64_t k = kx0; k <= kx1; k++) {
            if (!k) continue;
            int px = a_px(f64_mul(f64_from_i64(k), sx), x0, x1, x, w, 0); if (px < x + 8 || px > x + w - 30) continue;
            char b[40]; num_eti(f64_mul(f64_from_i64(k), sx), dx, b);
            tx(px - tw(b, 10, 0) / 2, ly, 14, b, 10, K_DIM, 0);
        }
        for (int64_t k = ky0; k <= ky1; k++) {
            if (!k) continue;
            int py = a_px(f64_mul(f64_from_i64(k), sy), y0, y1, y, h, 1); if (py < y + 10 || py > y + h - 10) continue;
            char b[40]; num_eti(f64_mul(f64_from_i64(k), sy), dy, b);
            int bx = lx; if (bx + tw(b, 10, 0) > x + w - 2) bx = x + w - 2 - tw(b, 10, 0);
            tx(bx, py - 7, 14, b, 10, K_DIM, 0);
        }
    }
    /* curvas: tramos entre muestras definidas; se cortan en los saltos (asintotas) */
    for (int f = 0; f < nf; f++) {
        const f64 *v = ys + f * ns;
        if (ns > w + w / 2) {                                           /* SOMA_404_GRAFICA_FLUIDA: varias muestras por columna */
            int ok_ant = 0, x_ant = 0, y_ant = 0;
            for (int c = 0; c < w; c++) {
                int i0 = (int)(((int64_t)c * ns) / w), i1 = (int)(((int64_t)(c + 1) * ns) / w);
                if (i1 <= i0) i1 = i0 + 1;
                if (i1 > ns) i1 = ns;
                int lo = 0x7FFFFFFF, hi = -0x7FFFFFFF, n = 0, pri = 0, ult = 0, arriba = 0, abajo = 0, corte = 0;
                for (int i = i0; i < i1; i++) {
                    if (!f64_is_finite(v[i])) { corte = 1; continue; }
                    int py = a_px(v[i], y0, y1, y, h, 1);
                    if (py < y - h) arriba = 1;
                    if (py > y + 2 * h) abajo = 1;
                    if (py < y - 4 * h) py = y - 4 * h;
                    if (py > y + 5 * h) py = y + 5 * h;
                    if (!n) pri = py;
                    ult = py; n++;
                    if (py < lo) lo = py;
                    if (py > hi) hi = py;
                }
                if (!n || (arriba && abajo)) { ok_ant = 0; continue; }     /* sin valores o una asintota dentro de la columna */
                int px = x + c;
                if (ok_ant && !corte) {
                    int salto = (y_ant < y - h && pri > y + 2 * h) || (pri < y - h && y_ant > y + 2 * h);
                    int fuera = (y_ant < y && pri < y) || (y_ant > y + h && pri > y + h);
                    if (!salto && !fuera) fb_line_aa(x_ant * 16, y_ant * 16, px * 16, pri * 16, 32, 0xFF000000u | GCOL[f]);
                }
                if (hi - lo >= 2) {                                         /* oscila dentro de la columna: la banda que cubre */
                    int a0 = lo < y ? y : lo, a1 = hi > y + h - 1 ? y + h - 1 : hi;
                    if (a1 >= a0) rect(px, a0, 1, a1 - a0 + 1, GCOL[f]);
                }
                ok_ant = 1; x_ant = px; y_ant = ult;
            }
            continue;
        }
        int px_ant = 0, py_ant = 0, hay = 0;
        for (int i = 0; i < ns; i++) {
            if (!f64_is_finite(v[i])) { hay = 0; continue; }
            int px = x + (int)(((int64_t)i * (w - 1)) / (ns > 1 ? ns - 1 : 1));
            int py = a_px(v[i], y0, y1, y, h, 1);
            if (hay) {
                int salto = (py_ant < y - h && py > y + 2 * h) || (py < y - h && py_ant > y + 2 * h);
                int fuera = (py_ant < y && py < y) || (py_ant > y + h && py > y + h);
                if (!salto && !fuera) {
                    int a0 = py_ant < y - 4 * h ? y - 4 * h : py_ant > y + 5 * h ? y + 5 * h : py_ant;
                    int a1 = py < y - 4 * h ? y - 4 * h : py > y + 5 * h ? y + 5 * h : py;
                    fb_line_aa(px_ant * 16, a0 * 16, px * 16, a1 * 16, 32, 0xFF000000u | GCOL[f]);
                }
            }
            px_ant = px; py_ant = py; hay = 1;
        }
    }
    fb_reset_clip();
}
static void graf_activa(const struct entrada *e)
{
    cpy(g_gfun, e->gfun, sizeof g_gfun); cpy(g_gvar, e->gvar[0] ? e->gvar : "x", sizeof g_gvar); cpy(g_ganal, e->res, sizeof g_ganal);
    g_vx0 = g_hx0 = e->gx0; g_vx1 = g_hx1 = e->gx1;
    if (e->ys) { g_vy0 = g_hy0 = e->gy0; g_vy1 = g_hy1 = e->gy1; } else { g_vy0 = g_hy0 = Dv("-10"); g_vy1 = g_hy1 = Dv("10"); }
    g_gsucio = 2;                                                       /* 2: muestrear y ajustar y */
}
static void graf_muestrea(int ns)
{
    if (!g_gfun[0] || ns < 2) return;
    if (ns > GNS_MAX) ns = GNS_MAX;                                     /* SOMA_404_GRAFICA_FLUIDA (antes 1600) */
    if (!g_gys) g_gys = (f64 *)kmalloc(sizeof(f64) * GNS_MAX * GMAXF);
    if (!g_gys) return;
    int nf = 0;
    if (muestrea(g_gfun, g_gvar, g_vx0, g_vx1, ns, g_gys, &nf)) return;          /* ocupado: se reintenta en el siguiente tick */
    g_gnf = nf; g_gns = ns; ++g_gdat;                                  /* SOMA_404: datos nuevos (rehacer la imagen) */
    if (g_gsucio == 2) { rango_y(g_gys, nf * ns, &g_vy0, &g_vy1); g_hy0 = g_vy0; g_hy1 = g_vy1; }
    g_gsucio = 0;
}
/* SOMA_404_GRAFICA_FLUIDA: las muestras que tocan para un lienzo de w pixeles (pocas mientras se mueve la vista) */
static int graf_ns_obj(int w)
{
    int ns = (g_garr || timer_get_uptime_ms() - g_gtoque < 350u) ? w / 2 : w * 3;
    if (ns < 2) ns = 2;
    return ns > GNS_MAX ? GNS_MAX : ns;
}
/* zoom alrededor de (fx, fy) en [0,1]: factor > 1 aleja */
static void graf_zoom(f64 fac, f64 fx, f64 fy)
{
    f64 cx = f64_add(g_vx0, f64_mul(fx, f64_sub(g_vx1, g_vx0))), cy = f64_add(g_vy0, f64_mul(fy, f64_sub(g_vy1, g_vy0)));
    f64 nx = f64_mul(f64_sub(g_vx1, g_vx0), fac), ny = f64_mul(f64_sub(g_vy1, g_vy0), fac);
    if (f64_lt(nx, Dv("1e-9")) || f64_lt(Dv("1e9"), nx) || f64_lt(ny, Dv("1e-9")) || f64_lt(Dv("1e12"), ny)) return;
    g_vx0 = f64_sub(cx, f64_mul(fx, nx)); g_vx1 = f64_add(g_vx0, nx);
    g_vy0 = f64_sub(cy, f64_mul(fy, ny)); g_vy1 = f64_add(g_vy0, ny);
    if (!g_gsucio) g_gsucio = 1;
    g_gtoque = timer_get_uptime_ms();                                    /* SOMA_404_GRAFICA_FLUIDA */
}
static void pinta_lienzo(int x, int y, int w, int h)
{
    g_lx = x; g_ly = y; g_lw = w; g_lh = h;
    if (!g_gfun[0]) {
        rect(x, y, w, h, 0x00070A12u);
        tx(x + 24, y + 20, 26, "Gr\xC3\xA1" "ficas de funciones", 17, K_TXT, WF_BOLD);
        static const char *const EJ[] = { "Escribe una o varias funciones separadas por ;  y pulsa Intro:", "x^2 - 4        sin(x); cos(x)        1/x        e^(-x^2)",
            "ln(x)        sqrt(4 - x^2)        x^3 - 3x        tan(x)", "Rueda: acercar y alejar \xC2\xB7 arrastrar: mover \xC2\xB7 el an\xC3\xA1lisis (cortes, extremos, as\xC3\xADntotas) sale abajo.",
            "Tambi\xC3\xA9n desde el orbe: \xC2\xAB" "dibuja x^2 - 4\xC2\xBB." };
        for (int i = 0; i < 5; i++) tx(x + 24, y + 58 + i * 26, 24, EJ[i], 13, i == 1 || i == 2 ? 0x00A5B4CBu : K_DIM, i == 1 || i == 2 ? WF_MONO : 0);
        hit(x, y, w, h, H_LIENZO, 0);
        return;
    }
    hit(x, y, w, h, H_LIENZO, 0);                                       /* primero: los botones de encima ganan el clic */
    int ns = graf_ns_obj(w);                                            /* SOMA_404_GRAFICA_FLUIDA */
    if (g_gsucio || ns != g_gns) graf_muestrea(ns);
    if (g_gys && g_gns) {
        f64 v[4] = { g_vx0, g_vx1, g_vy0, g_vy1 };
        int igual = g_gcache && g_gc_w == w && g_gc_h == h && g_gc_ns == g_gns && g_gc_nf == g_gnf && g_gc_dat == g_gdat;
        for (int k = 0; igual && k < 4; k++) { const uint8_t *a = (const uint8_t *)&v[k], *b = (const uint8_t *)&g_gc_v[k]; for (uint32_t j = 0; j < sizeof v[k]; j++) if (a[j] != b[j]) igual = 0; }
        if (!igual) {
            if (!g_gcache || g_gc_w != w || g_gc_h != h) {
                if (g_gcache) kfree(g_gcache);
                g_gcache = (uint32_t *)kmalloc((uint32_t)w * (uint32_t)h * 4u); g_gc_w = g_gcache ? w : 0; g_gc_h = g_gcache ? h : 0;
            }
            if (g_gcache) {
                fb_target_begin(g_gcache, (uint32_t)w, (uint32_t)h);
                pinta_curvas(0, 0, w, h, g_gys, g_gnf, g_gns, g_vx0, g_vx1, g_vy0, g_vy1, 1);
                fb_target_end();
                g_gc_ns = g_gns; g_gc_nf = g_gnf; g_gc_dat = g_gdat; for (int k = 0; k < 4; k++) g_gc_v[k] = v[k];
            }
        }
        if (g_gcache) fb_blit(x, y, g_gcache, w, h, w);
        else pinta_curvas(x, y, w, h, g_gys, g_gnf, g_gns, g_vx0, g_vx1, g_vy0, g_vy1, 1);
    }
    else rect(x, y, w, h, 0x00070A12u);
    /* leyenda */
    {
        char fs[GMAXF][200]; int n = parte_funs(g_gfun, fs); int ly = y + 10;
        for (int i = 0; i < n; i++) {
            char b[230]; cpy(b, "y = ", sizeof b); cat(b, fs[i], sizeof b);
            int bw = tw(b, 13, WF_MONO) + 30; if (bw > w - 140) bw = w - 140;
            fb_fill_rrect_aa(x + 10, ly, bw, 24, 6, 0xD0101828u);
            rect(x + 18, ly + 11, 12, 3, GCOL[i]);
            fb_set_clip(x + 36, ly, bw - 30, 24); tx(x + 36, ly, 24, b, 13, K_TXT, WF_MONO); fb_reset_clip();
            ly += 28;
        }
    }
    /* el cursor: linea guia y el valor de cada curva */
    if (g_gmx >= x && g_gmx < x + w && g_gmy >= y && g_gmy < y + h && g_gys && g_gns > 1) {
        rect(g_gmx, y, 1, h, 0x00243045u);
        int i = (int)(((int64_t)(g_gmx - x) * (g_gns - 1) + (w - 1) / 2) / (w - 1 > 0 ? w - 1 : 1));
        if (i >= g_gns) i = g_gns - 1;
        for (int f = 0; f < g_gnf; f++) { f64 v = g_gys[f * g_gns + i]; if (!f64_is_finite(v)) continue; int py = a_px(v, g_vy0, g_vy1, y, h, 1); if (py >= y && py < y + h) fb_fill_circle(g_gmx, py, 4, GCOL[f]); }
    }
    /* botones */
    int bx = x + w - 10 - 2 * 40 - 70 - 2 * 6, by = y + 10;
    boton(bx, by, 40, "+", 0, A_G_MAS); boton(bx + 46, by, 40, "\xE2\x88\x92", 0, A_G_MENOS); boton(bx + 92, by, 70, "Inicio", 0, A_G_INICIO);
}
/* parte un texto largo en lineas que caben en w (corta tras ", " o un espacio si puede) */
static int lineas(const char *s, int w, int px, int fl, uint32_t *ini, uint32_t *len, int max)
{
    uint32_t n = sl(s), i = 0; int nl = 0;
    while (i < n && nl < max) {
        uint32_t k = i, ult_corte = 0;
        while (k < n && s[k] != '\n') {
            uint32_t k2 = k + 1; while (k2 < n && ((uint8_t)s[k2] & 0xC0) == 0x80) k2++;
            if (twn(s + i, k2 - i, px, fl) > w) break;
            if (s[k] == ' ' || s[k] == ',') ult_corte = k2;
            k = k2;
        }
        if (k < n && s[k] != '\n' && ult_corte > i && k - ult_corte < 40) k = ult_corte;
        if (k == i) k = i + 1;
        ini[nl] = i; len[nl] = k - i; nl++;
        i = k; if (i < n && s[i] == '\n') i++;
    }
    return nl;
}
static void pinta_historial(int x, int y, int w, int h)
{
    rect(x, y, w, h, 0x00090D16u);
    if (!g_nh) {
        tx(x + 18, y + 14, 22, "Calculadora exacta de SOMA", 16, K_TXT, WF_BOLD);
        static const char *const EJ[] = { "2^100        1/3 + 1/6        30!        sqrt(8)", "sin(pi/6)    ln(e^3)    log(1000)    15% * 80",
            "deriva(x^3*sin(x), x)        integra(x*e^x, x)", "resuelve(x^2 - 5x + 6 = 0, x)        limite(sin(x)/x, x, 0)",
            "det([[1, 2], [3, 4]])        edo(y'' + y = 0, y(0) = 1, y'(0) = 0)", "a := 3        f(x) := x^2 + 1        f(a)        ans * 2",
            "El mismo motor que la hoja de c\xC3\xA1lculo (=MATE(\"...\")) y que el matem\xC3\xA1tico de SOMA." };
        for (int i = 0; i < 7; i++) tx(x + 18, y + 46 + i * 24, 22, EJ[i], 13, i == 6 ? K_DIM : 0x00A5B4CBu, i == 6 ? 0 : WF_MONO);
        return;
    }
    fb_set_clip(x, y, w, h);
    int yy = y + h - 8;
    int salta = g_scroll;
    for (int i = g_nh - 1; i >= 0 && yy > y; i--) {
        struct entrada *e = &g_h[i];
        if (e->graf) {                                            /* SOMA_376_GRAFICAS: la grafica y su analisis */
            uint32_t ri[24], rl[24];
            int nr = lineas(e->res, w - 40, 13, 0, ri, rl, 24);
            int gh = h > 420 ? 190 : 130;
            int alto = 24 + gh + 8 + nr * 20 + 12;
            if (salta > 0) { salta--; continue; }
            int top = yy - alto;
            if (top >= y) { fb_set_clip(x + 14, top, w - 28, 24); tx(x + 16, top + 2, 22, e->expr, 13, K_DIM, WF_MONO); fb_set_clip(x, y, w, h); hit(x, top, w, 24, H_HIST_EXPR, i); }
            int gy = top + 24;
            if (e->ys) {
                int cx = x + 16, cw = w - 32;
                int c0 = gy < y ? y : gy, c1 = gy + gh > y + h ? y + h : gy + gh;
                if (c1 > c0) { fb_set_clip(cx, c0, cw, c1 - c0); pinta_curvas(cx, gy, cw, gh, e->ys, e->nf, e->ns, e->gx0, e->gx1, e->gy0, e->gy1, 1); fb_set_clip(x, y, w, h);
                               tx(cx + cw - tw("Abrir en Gr\xC3\xA1" "fica \xC2\xBB", 11, 0) - 8, gy + 4 < y ? y : gy + 4, 18, "Abrir en Gr\xC3\xA1" "fica \xC2\xBB", 11, K_ACC, 0);
                               hit(cx, c0, cw, c1 - c0, H_GRAF, i); }
            }
            int ly = gy + gh + 8;
            for (int k = 0; k < nr; k++) { if (ly >= y) txn(x + 18, ly, 20, e->res + ri[k], rl[k], 13, K_TXT, 0); ly += 20; }
            rect(x + 14, yy - 1, w - 28, 1, 0x00182234u);
            yy = top;
            continue;
        }
        uint32_t ri[24], rl[24]; int px = 20;
        int fl = e->ok ? WF_BOLD : 0;
        int nr = lineas(e->res, w - 48, px, fl, ri, rl, 24);
        if (nr > 3) { px = 15; nr = lineas(e->res, w - 48, px, fl, ri, rl, 24); }
        uint32_t ai[6], al[6]; int na = e->aprox[0] ? lineas(e->aprox, w - 40, 13, 0, ai, al, 6) : 0;
        int alto = 24 + nr * (px + 8) + na * 20 + (e->nota[0] ? 20 : 0) + 10;
        if (salta > 0) { salta--; continue; }
        int top = yy - alto;
        /* la orden, a la izquierda y tenue */
        if (top >= y) {
            fb_set_clip(x + 14, top, w - 28, 24);
            tx(x + 16, top + 2, 22, e->expr, 13, K_DIM, WF_MONO);
            fb_set_clip(x, y, w, h);
        }
        if (top >= y) hit(x, top, w, 24, H_HIST_EXPR, i);
        int ly = top + 24;
        for (int k = 0; k < nr; k++) {
            int ww = twn(e->res + ri[k], rl[k], px, e->ok ? WF_BOLD : 0);
            txn(x + w - 20 - ww, ly, px + 8, e->res + ri[k], rl[k], px, e->ok ? K_TXT : K_RED, e->ok ? WF_BOLD : 0);
            ly += px + 8;
        }
        for (int k = 0; k < na; k++) { int ww = twn(e->aprox + ai[k], al[k], 13, 0); txn(x + w - 20 - ww, ly, 20, e->aprox + ai[k], al[k], 13, K_ACC2, 0); ly += 20; }
        if (e->nota[0]) { int ww = tw(e->nota, 11, WF_ITALIC); tx(x + w - 20 - (ww < w - 40 ? ww : w - 40), ly, 20, e->nota, 11, K_DIM, WF_ITALIC); ly += 20; }
        { int hy0 = top + 24 < y ? y : top + 24; if (top + alto > hy0) hit(x, hy0, w, top + alto - hy0, H_HIST, i); }
        rect(x + 14, yy - 1, w - 28, 1, 0x00182234u);
        yy = top;
    }
    fb_reset_clip();
}
static void pinta_barra(int x, int y, int w)
{
    rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    bx += boton(bx, by, 0, "B\xC3\xA1sica", g_modo == 0, A_BASICA) + 6;
    bx += boton(bx, by, 0, "Cient\xC3\xAD" "fica", g_modo == 1, A_CIENT) + 6;
    bx += boton(bx, by, 0, "Matem\xC3\xA1ticas", g_modo == 2, A_MATE) + 6;
    bx += boton(bx, by, 0, "Gr\xC3\xA1" "fica", g_modo == 3, A_GRAF) + 6;    /* SOMA_376_GRAFICAS */
    bx += boton(bx, by, 0, "Problemas", g_modo == 4, A_PROB) + 14;         /* SOMA_464_PROBLEMAS */
    if (g_modo == 4) return;
    int ex = x + w - 10;
    ex -= 80; boton(ex, by, 80, "Limpiar", 0, A_LIMPIAR); ex -= 6;
    ex -= 56; boton(ex, by, 56, g_ses && g_ses->grados ? "DEG" : "RAD", g_ses && g_ses->grados, A_GRADOS); ex -= 6;
    if (ex - 74 > bx) { ex -= 74; boton(ex, by, 74, "Copiar", 0, A_COPIAR); ex -= 6; }
    if (ex - 84 > bx) { ex -= 84; boton(ex, by, 84, "Variables", 0, A_VARS); }
}
void calc_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    calc_app_init();
    g_nhit = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    if (!g_init) { tx(x + 20, y + 20, 30, "Sin memoria para la calculadora.", 14, K_RED, 0); return; }
    pinta_barra(x, y, w);
    if (g_modo == 4) { p_render(x, y + TB_H, w, h - TB_H, focused); return; }   /* SOMA_464_PROBLEMAS */
    if (g_modo == 3) {                                    /* SOMA_376_GRAFICAS: el lienzo, la entrada y el analisis */
        int pie = 46, campo_h = 44;
        int lh = h - TB_H - campo_h - pie - 6;
        pinta_lienzo(x + 10, y + TB_H + 6, w - 20, lh - 6);
        int cy = y + TB_H + lh + 2;
        tf_render(&g_tf, x + 12, cy + 4, w - 24, 36, focused, "Funciones separadas por ;  (x^2 - 4; sin(x)) e Intro", K_TXT);
        hit(x + 12, cy + 4, w - 24, 36, H_CAMPO, 0);
        int py = y + h - pie;
        rect(x, py, w, pie, K_BAR);
        char m[1700]; m[0] = 0;
        if (g_estado == 1) cpy(m, "Calculando...", sizeof m);
        else if (g_gmx >= g_lx && g_gmx < g_lx + g_lw && g_gmy >= g_ly && g_gmy < g_ly + g_lh && g_gfun[0]) {
            f64 vx = f64_add(g_vx0, f64_div(f64_mul(f64_from_i64(g_gmx - g_lx), f64_sub(g_vx1, g_vx0)), f64_from_i64(g_lw > 1 ? g_lw - 1 : 1)));
            char b[F64_STR_MAX]; prec6(vx, b); cpy(m, g_gvar, sizeof m); cat(m, " = ", sizeof m); cat(m, b, sizeof m);
            if (g_gys && g_gns > 1) {
                int i = (int)(((int64_t)(g_gmx - g_lx) * (g_gns - 1) + (g_lw - 1) / 2) / (g_lw - 1 > 0 ? g_lw - 1 : 1)); if (i >= g_gns) i = g_gns - 1;
                for (int f = 0; f < g_gnf; f++) { f64 v = g_gys[f * g_gns + i]; cat(m, "   \xC2\xB7   y", sizeof m); if (g_gnf > 1) { char d[2] = { (char)('1' + f), 0 }; cat(m, d, sizeof m); } cat(m, " = ", sizeof m); if (f64_is_finite(v)) { prec6(v, b); cat(m, b, sizeof m); } else cat(m, "\xE2\x80\x94", sizeof m); }
            }
        } else if (g_msg[0]) cpy(m, g_msg, sizeof m);
        else if (g_ganal[0]) cpy(m, g_ganal, sizeof m);
        else cpy(m, "Rueda: acercar o alejar \xC2\xB7 arrastrar: mover \xC2\xB7 Inicio: vista inicial", sizeof m);
        fb_set_clip(x, py, w, pie);
        uint32_t ri[3], rl[3]; int nl = lineas(m, w - 28, 12, 0, ri, rl, 2);
        for (int k = 0; k < nl; k++) txn(x + 14, py + 3 + k * 20, 20, m + ri[k], rl[k], 12, g_estado == 1 ? K_ACC : K_DIM, 0);
        fb_reset_clip();
        return;
    }
    /* teclado abajo */
    int cols_f = g_modo == 0 ? 0 : 5, cols_b = 4;
    int filas = 5;
    int kh = h < 560 ? 40 : 46, gap = 6;
    int teclado_h = filas * (kh + gap) + gap;
    int pie = 26;
    int campo_h = 44;
    int hist_h = h - TB_H - teclado_h - campo_h - pie - 8;
    if (hist_h < 80) { kh = 34; teclado_h = filas * (kh + gap) + gap; hist_h = h - TB_H - teclado_h - campo_h - pie - 8; }
    int hy = y + TB_H;
    pinta_historial(x, hy, w, hist_h);
    /* la entrada */
    int cy = hy + hist_h + 4;
    tf_render(&g_tf, x + 12, cy + 4, w - 24, 36, focused, "Escribe una expresi\xC3\xB3n o usa las teclas (Intro = calcular)", K_TXT);
    hit(x + 12, cy + 4, w - 24, 36, H_CAMPO, 0);
    /* teclas */
    int ty = cy + campo_h + 2;
    int cols = cols_f + cols_b;
    int kw_tot = w - 24 - gap * (cols - 1) - (cols_f ? 10 : 0);
    int kw = kw_tot / cols;
    int kx = x + 12;
    const struct tecla *TF = g_modo == 2 ? T_MAT : T_CIE;
    for (int f = 0; f < filas; f++) {
        int xx = kx;
        for (int c = 0; c < cols_f; c++) { tecla(xx, ty + gap + f * (kh + gap), kw, kh, &TF[f * 5 + c], 100 + f * 5 + c); xx += kw + gap; }
        if (cols_f) xx += 10;
        for (int c = 0; c < cols_b; c++) { tecla(xx, ty + gap + f * (kh + gap), kw, kh, &T_BAS[f * 4 + c], f * 4 + c); xx += kw + gap; }
    }
    /* pie */
    int py = y + h - pie;
    rect(x, py, w, pie, K_BAR);
    char m[240]; m[0] = 0;
    if (g_estado == 1) {
        cpy(m, "Calculando... ", sizeof m);
        uint64_t s = (timer_get_uptime_ms() - g_t0) / 1000; char d[12]; int k = 0; char r[12]; do { r[k++] = (char)('0' + s % 10); s /= 10; } while (s && k < 10); int j = 0; while (k) d[j++] = r[--k]; d[j] = 0;
        cat(m, d, sizeof m); cat(m, " s", sizeof m);
    } else if (g_msg[0]) cpy(m, g_msg, sizeof m);
    else cpy(m, g_ses && g_ses->grados ? "Motor exacto de SOMA \xC2\xB7 \xC3\xA1ngulos en grados \xC2\xB7 clic en un resultado para reutilizarlo" : "Motor exacto de SOMA \xC2\xB7 \xC3\xA1ngulos en radianes \xC2\xB7 clic en un resultado para reutilizarlo", sizeof m);
    fb_set_clip(x, py, w, pie); tx(x + 14, py, pie, m, 12, g_estado == 1 ? K_ACC : K_DIM, 0); fb_reset_clip();
}

/* ---------------------------------------------------------------- acciones */
static void inserta(const char *s)
{
    /* '|' marca donde queda el cursor */
    uint32_t n = sl(s), k = 0; int marca = -1;
    char a[200]; uint32_t na = 0;
    for (k = 0; k < n && na + 1 < sizeof a; k++) { if (s[k] == '|' && marca < 0) { marca = (int)na; continue; } a[na++] = s[k]; }
    a[na] = 0;
    /* si hay seleccion, se mete dentro de la funcion: sin(seleccion) */
    uint32_t sa = g_tf.anc < g_tf.cur ? g_tf.anc : g_tf.cur, sb = g_tf.anc < g_tf.cur ? g_tf.cur : g_tf.anc;
    char sel[600]; sel[0] = 0;
    if (sb > sa && marca >= 0 && sb - sa < sizeof sel) { for (uint32_t i = sa; i < sb; i++) sel[i - sa] = g_buf[i]; sel[sb - sa] = 0; }
    uint32_t base = sa;
    if (marca >= 0) {
        char pre[200]; for (int i = 0; i < marca; i++) pre[i] = a[i]; pre[marca] = 0;
        tf_insert(&g_tf, pre, (uint32_t)marca);
        uint32_t pos = base + (uint32_t)marca;
        if (sel[0]) { tf_insert(&g_tf, sel, sl(sel)); pos += sl(sel); }
        tf_insert(&g_tf, a + marca, na - (uint32_t)marca);
        g_tf.cur = g_tf.anc = pos;
    } else tf_insert(&g_tf, a, na);
}
static void pulsa(const struct tecla *t)
{
    switch (t->tipo) {
    case T_INS: inserta(t->ins); break;
    case T_ANS: inserta("ans"); break;
    case T_BORRA: tf_set(&g_tf, ""); g_hpos = -1; break;
    case T_ATRAS: tf_key(&g_tf, 8, 0, 0); break;
    case T_SIGNO: {
        char b[1200]; cpy(b, "-(", sizeof b); cat(b, g_buf, sizeof b); cat(b, ")", sizeof b);
        if (g_buf[0] == '-' && g_buf[1] == '(' && sl(g_buf) > 3 && g_buf[sl(g_buf) - 1] == ')') { cpy(b, g_buf + 2, sizeof b); b[sl(b) - 1] = 0; }
        tf_set(&g_tf, g_buf[0] ? b : "-");
        break;
    }
    case T_IGUAL:
        if (!g_buf[0] && g_nh) { tf_set(&g_tf, g_h[g_nh - 1].expr); }
        lanza(g_buf);
        break;
    }
}
static void accion(int a)
{
    switch (a) {
    case A_BASICA: g_modo = 0; guarda_conf(); break;
    case A_CIENT: g_modo = 1; guarda_conf(); break;
    case A_MATE: g_modo = 2; guarda_conf(); break;
    case A_GRAF: g_modo = 3; guarda_conf(); if (g_gfun[0] && !g_gsucio) g_gsucio = 1; break;           /* SOMA_376_GRAFICAS */
    case A_PROB: g_modo = 4; guarda_conf(); g_pfoco = 1; break;                                         /* SOMA_464_PROBLEMAS */
    case A_G_MAS: graf_zoom(Dv("0.8"), Dv("0.5"), Dv("0.5")); break;
    case A_G_MENOS: graf_zoom(Dv("1.25"), Dv("0.5"), Dv("0.5")); break;
    case A_G_INICIO: if (g_gfun[0]) { g_vx0 = g_hx0; g_vx1 = g_hx1; g_vy0 = g_hy0; g_vy1 = g_hy1; g_gsucio = 1; } break;
    case A_GRADOS: if (g_ses && g_estado != 1) { g_ses->grados = !g_ses->grados; guarda_conf(); } break;
    case A_LIMPIAR: if (g_estado == 1) break; for (int i = 0; i < g_nh; i++) if (g_h[i].ys) { kfree(g_h[i].ys); g_h[i].ys = 0; } g_nh = 0; g_scroll = 0; if (g_ses) { int gr = g_ses->grados; mate_sesion_limpia(g_ses); g_ses->grados = gr; } cpy(g_msg, "Historial y variables borrados.", sizeof g_msg); break;
    case A_COPIAR:
        if (g_nh) { struct entrada *e = &g_h[g_nh - 1]; clip_set_text(e->res, 0); cpy(g_msg, "Resultado copiado.", sizeof g_msg); }
        break;
    case A_VARS: {
        char *b = (char *)kmalloc(4096); if (!b) break;
        mate_sesion_lista(g_ses, b, 4096);
        if (g_nh == HIST) { if (g_h[0].ys) kfree(g_h[0].ys); for (int i = 1; i < HIST; i++) g_h[i - 1] = g_h[i]; g_nh--; }
        struct entrada *e = &g_h[g_nh++]; e->ys = 0; e->graf = 0; cpy(e->expr, "variables", sizeof e->expr); cpy(e->res, b[0] ? b : "(ninguna: a := 3 guarda una)", sizeof e->res); e->aprox[0] = 0; e->nota[0] = 0; e->ok = 1;
        kfree(b); g_scroll = 0;
        break;
    }
    }
}
int calc_app_clip_op(int op)
{
    calc_app_init(); if (!g_init) return 1;
    if (g_modo == 4) { if (p_mem()) tf_clip(&g_tp, op); ++g_ver; return 1; }   /* SOMA_464_PROBLEMAS */
    if (op == CLIP_OP_COPY && g_tf.cur == g_tf.anc && g_nh) { clip_set_text(g_h[g_nh - 1].res, 0); cpy(g_msg, "Resultado copiado.", sizeof g_msg); ++g_ver; return 1; }
    tf_clip(&g_tf, op); ++g_ver;
    return 1;
}
int calc_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    calc_app_init(); if (!g_init) return 0;
    ++g_ver;
    for (int i = g_nhit - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i];
        if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->tipo == H_BOTON) { accion(t->val); return 0; }
        if (t->tipo == H_TECLA) { const struct tecla *tab = g_modo == 2 ? T_MAT : T_CIE; pulsa(t->val >= 100 ? tab + (t->val - 100) : T_BAS + t->val); return 0; }
        if (t->tipo == H_HIST && t->val < g_nh && g_h[t->val].ok) { inserta(g_h[t->val].res); return 0; }
        if (t->tipo == H_HIST_EXPR && t->val < g_nh) { tf_set(&g_tf, g_h[t->val].expr); return 0; }
        if (t->tipo == H_CAMPO) { tf_press(&g_tf, mx, my, keyboard_shift_held()); return 0; }
        if (t->tipo == H_GRAF && t->val < g_nh && g_h[t->val].graf) { graf_activa(&g_h[t->val]); g_modo = 3; guarda_conf(); tf_set(&g_tf, g_h[t->val].gfun); return 0; }
        if (t->tipo == H_LIENZO) { g_garr = 1; g_garr_x = mx; g_garr_y = my; return 0; }
        if (t->tipo == H_PBTN) { p_accion(t->val); return 0; }                                            /* SOMA_464_PROBLEMAS */
        if (t->tipo == H_PEJ && t->val < P_NEJ) { tf_set(&g_tp, P_EJ[t->val]); g_pfoco = 1; return 0; }
        if (t->tipo == H_PCAMPO) { g_pfoco = 1; tf_press(&g_tp, mx, my, keyboard_shift_held()); return 0; }
    }
    if (g_modo == 4) g_pfoco = 0;                                          /* clic en el cuaderno: las flechas lo mueven */
    return 0;
}
static int g_held_ant;
int calc_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0;
    if (!g_init) return 0;
    if (g_modo == 4) {                                                     /* SOMA_464_PROBLEMAS */
        if (held && g_tp.dragging && tf_drag(&g_tp, mx, my, held)) r = 1;
        if (!held && g_held_ant) tf_drag(&g_tp, mx, my, 0);
        g_held_ant = held;
        if (wheel && mx >= g_pcx && mx < g_pcx + g_pcw && my >= g_pcy && my < g_pcy + g_pch) {
            int maxsc = g_ph + 40 - g_pch; if (maxsc < 0) maxsc = 0;
            g_psc -= rueda_px(wheel, 60); if (g_psc < 0) g_psc = 0;
            g_pauto = g_psc >= maxsc; if (g_psc > maxsc) g_psc = maxsc;
            r = 1;
        }
        if (r) ++g_ver;
        return r;
    }
    if (held && g_tf.dragging && tf_drag(&g_tf, mx, my, held)) r = 1;
    if (!held && g_held_ant) tf_drag(&g_tf, mx, my, 0);
    g_held_ant = held;
    int hov = -1;
    for (int i = g_nhit - 1; i >= 0; i--) { struct hit *t = &g_hit[i]; if (t->tipo == H_TECLA && mx >= t->x && mx < t->x + t->w && my >= t->y && my < t->y + t->h) { hov = t->val; break; } }
    if (hov != g_hover) { g_hover = hov; r = 1; }
    if (g_modo == 3) {                                    /* SOMA_376_GRAFICAS */
        int dentro_l = mx >= g_lx && mx < g_lx + g_lw && my >= g_ly && my < g_ly + g_lh;
        if (dentro_l && (mx != g_gmx || my != g_gmy)) r = 1;
        if (!dentro_l && g_gmx >= 0) r = 1;
        g_gmx = dentro_l ? mx : -1; g_gmy = dentro_l ? my : -1;
        if (!held) g_garr = 0;
        if (held && g_garr && g_gfun[0] && g_lw > 1 && g_lh > 1 && (mx != g_garr_x || my != g_garr_y)) {
            f64 ddx = f64_div(f64_mul(f64_from_i64(mx - g_garr_x), f64_sub(g_vx1, g_vx0)), f64_from_i64(g_lw));
            f64 ddy = f64_div(f64_mul(f64_from_i64(my - g_garr_y), f64_sub(g_vy1, g_vy0)), f64_from_i64(g_lh));
            g_vx0 = f64_sub(g_vx0, ddx); g_vx1 = f64_sub(g_vx1, ddx); g_vy0 = f64_add(g_vy0, ddy); g_vy1 = f64_add(g_vy1, ddy);
            g_garr_x = mx; g_garr_y = my; if (!g_gsucio) g_gsucio = 1; r = 1;
            g_gtoque = timer_get_uptime_ms();                            /* SOMA_404_GRAFICA_FLUIDA */
        }
        if (wheel && !rueda_pasos(wheel) && dentro_l && g_gfun[0]) wheel = 0;
        if (wheel && dentro_l && g_gfun[0]) {
            f64 fx = f64_div(f64_from_i64(mx - g_lx), f64_from_i64(g_lw)), fy = f64_sub(F64_ONE, f64_div(f64_from_i64(my - g_ly), f64_from_i64(g_lh)));
            graf_zoom(wheel > 0 ? Dv("0.8") : Dv("1.25"), fx, fy); r = 1;
            wheel = 0;
        }
        if (r) ++g_ver;
        return r;
    }
    if (wheel) { g_scroll += rueda_filas(wheel, 1); if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_nh - 1) g_scroll = g_nh > 0 ? g_nh - 1 : 0; r = 1; }
    if (r) ++g_ver;
    return r;
}
int calc_app_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    calc_app_init(); if (!g_init) return 0;
    ++g_ver;
    if (g_modo == 4) return p_mem() ? p_key(ch, ctrl, shift) : 0;          /* SOMA_464_PROBLEMAS */
    if (c == 27) { if (!g_buf[0]) return 0; tf_set(&g_tf, ""); g_hpos = -1; return 1; }
    if ((c == 13 || c == 10) && g_modo == 3) { lanza_grafica(g_buf); return 1; }   /* SOMA_376_GRAFICAS */
    if (c == 13 || c == 10) { if (!g_buf[0] && g_nh) tf_set(&g_tf, g_h[g_nh - 1].expr); lanza(g_buf); return 1; }
    if (c == 16 || c == 14) {                                     /* arriba / abajo: el historial */
        if (!g_nh) return 1;
        if (c == 16) g_hpos = g_hpos < 0 ? g_nh - 1 : (g_hpos > 0 ? g_hpos - 1 : 0);
        else { if (g_hpos < 0) return 1; g_hpos++; if (g_hpos >= g_nh) { g_hpos = -1; tf_set(&g_tf, ""); return 1; } }
        tf_set(&g_tf, g_h[g_hpos].expr);
        return 1;
    }
    if (c == '=' && ctrl) { lanza(g_buf); return 1; }
    tf_key(&g_tf, ch, ctrl, shift);
    return 1;
}
