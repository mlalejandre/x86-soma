/* SOMA_451_PARTITURAS: la aplicacion Partituras (ver partitura_gui.h). El modelo esta en partitura.c, el sonido en sinte.c, los
 * signos en partitura_glifos.c; aqui va la ventana: menus, paleta, el grabado de la partitura (partitura_dibujo.inc), el raton y el
 * teclado, deshacer, archivos y el hilo que toca (reproducir, metronomo y grabar en tiempo real). */
#include <stdint.h>
#include <stddef.h>
#include "partitura_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "partitura.h"
#include "partitura_glifos.h"
#include "sinte.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "thread.h"
#include "audio_sys.h"
#include "partitura_abc.h"          /* SOMA_463_PARTITURA_IA */
#include "partitura_ia.h"
#include "selector.h"                     /* SOMA_926_SELECTOR: abrir, guardar y exportar con el cuadro comun */

int keyboard_last_mods(void);

#define C_WIN   0x00080D18
#define C_BAR   0x000E1524
#define C_CARD  0x00151E30
#define C_LINE  0x0023304A
#define C_TXT   0x00E5EAF2
#define C_DIM   0x008B98AE
#define C_FAINT 0x00566379
#define C_ACC   0x0038BDF8
#define C_VERDE 0x0034D399
#define C_AMBAR 0x00FBBF24
#define C_ROJO  0x00F87171
#define C_FONDO 0x00303845
#define C_PAPEL 0x00FCFBF8
#define C_TINTA 0x00151515
#define C_SEL   0x001D5FD8
#define C_SUENA 0x00D9480F

#define FREC  48000
#define TROZO 240                                                         /* 5 ms */

/* ------------------------------------------------------------------------------------------------ utilidades */
static int s_len(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static void s_cpy(char *d, const char *s, int max) { int i = 0; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static void s_cat(char *d, const char *s, int max) { int i = s_len(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; d[i] = 0; }
static void s_num(char *d, int v, int max) { char b[16]; int k = 0; if (v < 0) { s_cat(d, "-", max); v = -v; } do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 15); while (k) { char c[2] = { b[--k], 0 }; s_cat(d, c, max); } }
static int s_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int termina(const char *s, const char *e) { int a = s_len(s), b = s_len(e); if (a < b) return 0; for (int i = 0; i < b; i++) if (minus(s[a - b + i]) != minus(e[i])) return 0; return 1; }
static int pref(const char *s, const char *p) { while (*p) { if (minus(*s) != minus(*p)) return 0; s++; p++; } return 1; }
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static int a_num(const char *s, int *v) { int n = 0, neg = 0, d = 0; s = salta(s); if (*s == '-' || *s == '+') { neg = *s == '-'; s++; } while (*s >= '0' && *s <= '9') { n = n * 10 + (*s - '0'); s++; d++; } *v = neg ? -n : n; return d > 0; }
static int32_t isq(int64_t v) { if (v <= 0) return 0; int64_t r = 1; while (r * r < v) r <<= 1; while (r * r > v) r = (r + v / r) / 2; while (r * r > v) r--; return (int32_t)r; }

static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int bold) { return has_wf() ? wf_width(s, (uint32_t)s_len(s), px, bold ? WF_BOLD : 0) : s_len(s) * 8; }
static void tx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold)
{
    int n = s_len(s); if (n <= 0) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, bold ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int w, int top, int h, const char *s, int px, uint32_t col, int bold) { tx(x + (w - tw(s, px, bold)) / 2, top, h, s, px, col, bold); }
/* texto de la partitura: tamano exacto (no el de la interfaz), sobre su linea base */
static int tpw(const char *s, int px, int fl) { return has_wf() ? wf_width(s, (uint32_t)s_len(s), px, fl | WF_RAW) : s_len(s) * 8; }
static void tp(int32_t x, int32_t base, const char *s, int px, uint32_t col, int fl)
{
    int n = s_len(s); if (n <= 0) return;
    if (has_wf()) wf_draw(x, base, s, (uint32_t)n, px, col, fl | WF_RAW, 255);
    else font_draw_string((uint32_t)x, (uint32_t)(base - 10), s, col, 1);
}
static void linea16(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g16, uint32_t rgb) { fb_line_aa(x0, y0, x1, y1, g16, 0xFF000000u | rgb); }

/* ------------------------------------------------------------------------------------------------ estado */
static int g_ini;
static struct pt_part g_P; static int g_hay;
static char g_ruta[160]; static int g_cambiada;
static uint32_t g_ver = 1, g_mod = 1;                                     /* g_ver: redibujar; g_mod: cambio la partitura (rehacer la maqueta) */
static int g_sp = 10, g_solo = -1;                                        /* tamano del espacio (zoom) y parte que se ve (-1 todas) */
static int g_s, g_m; static uint32_t g_t;                                 /* cursor de escritura */
static int g_sm = -1, g_ss, g_si;                                         /* figura elegida */
static int g_escr = 1, g_fig = PT_FIG_NEGRA, g_pun, g_tres, g_cuant = PT_FIG_SEMICORCHEA, g_metro_rep;
static int g_up[PT_MAXP], g_uo[PT_MAXP];                                  /* la ultima altura de cada pentagrama: la octava de la siguiente */
static int32_t g_scroll, g_hx = -10000, g_hy = -10000;
static char g_msg[400]; static uint32_t g_msg_col = C_DIM;
static int32_t g_wx, g_wy, g_ww, g_wh;                                    /* la ventana del ultimo pintado */

static void avisa(const char *s) { s_cpy(g_msg, s, sizeof g_msg); g_msg_col = C_DIM; g_ver++; }
static void error(const char *s) { s_cpy(g_msg, s, sizeof g_msg); g_msg_col = C_ROJO; g_ver++; }
static void cambio(void) { g_mod++; g_ver++; g_cambiada = 1; }

static int canal_de(int s) { return g_P.p[s].perc ? 9 : (s >= 9 ? s + 1 : s); }
static struct pt_fig *F(int m, int s, int i)
{
    if (!g_hay || m < 0 || (uint32_t)m >= g_P.nc || s < 0 || s >= g_P.np || i < 0 || i >= g_P.c[m].ne[s]) return 0;
    return &g_P.c[m].f[s][i];
}
static struct pt_fig *sel(void) { return g_sm >= 0 ? F(g_sm, g_ss, g_si) : 0; }
static void ajusta_cursor(void)
{
    if (!g_hay) return;
    if (g_s >= g_P.np) g_s = g_P.np - 1;
    if (g_s < 0) g_s = 0;
    if (g_m < 0) g_m = 0;
    if ((uint32_t)g_m >= g_P.nc) { g_m = (int)g_P.nc - 1; g_t = 0; }
    if (g_t >= pt_compas_ticks(&g_P.c[g_m])) g_t = 0;
    if (g_solo >= g_P.np) g_solo = -1;
    if (!sel()) g_sm = -1;
}
static void elige(int m, int s, int i)                                    /* elige la figura y pone el cursor en ella */
{
    if (!F(m, s, i)) { g_sm = -1; return; }
    g_sm = m; g_ss = s; g_si = i; g_m = m; g_s = s; g_t = pt_inicio(&g_P, m, s, i); g_ver++;
}

/* ------------------------------------------------------------------------------------------------ deshacer */
#define NDES 32
static struct pt_part *g_des[NDES], *g_reh[NDES]; static int g_ndes, g_nreh;
static void suelta(struct pt_part *p) { if (p) { pt_libera(p); kfree(p); } }
static struct pt_part *copia(void) { struct pt_part *c = (struct pt_part *)kmalloc(sizeof *c); if (!c) return 0; if (pt_copia(c, &g_P)) { kfree(c); return 0; } return c; }
static void para(void);
static void apunta(void)                                                  /* antes de cada cambio */
{
    para();
    struct pt_part *c = copia(); if (!c) return;
    if (g_ndes == NDES) { suelta(g_des[0]); for (int i = 1; i < NDES; i++) g_des[i - 1] = g_des[i]; g_ndes--; }
    g_des[g_ndes++] = c;
    while (g_nreh) suelta(g_reh[--g_nreh]);
}
static void deshace(int rehacer)
{
    struct pt_part **de = rehacer ? g_reh : g_des, **a = rehacer ? g_des : g_reh; int *nde = rehacer ? &g_nreh : &g_ndes, *na = rehacer ? &g_ndes : &g_nreh;
    if (!*nde) { avisa(rehacer ? "No hay nada que rehacer." : "No hay nada que deshacer."); return; }
    para();
    struct pt_part *c = copia();
    if (c) { if (*na == NDES) { suelta(a[0]); for (int i = 1; i < NDES; i++) a[i - 1] = a[i]; (*na)--; } a[(*na)++] = c; }
    struct pt_part *v = de[--(*nde)];
    pt_libera(&g_P); g_P = *v; kfree(v);
    ajusta_cursor(); cambio();
    avisa(rehacer ? "Rehecho." : "Deshecho.");
}
static void olvida_historia(void) { while (g_ndes) suelta(g_des[--g_ndes]); while (g_nreh) suelta(g_reh[--g_nreh]); }

/* ------------------------------------------------------------------------------------------------ el hilo que toca */
static struct sinte *g_sn;
static volatile int g_vivo, g_modo, g_parar, g_rec_hecho;                 /* g_modo: 0 nada, 1 reproduciendo, 2 grabando */
static struct pt_evento *g_ev; static int g_nev; static volatile int g_evi;
static volatile uint32_t g_pos_ms;                                        /* lo que ya ha sonado, en ms desde el principio */
static uint16_t g_mord[4096]; static uint32_t g_mms[4097]; static int g_nmord;   /* compases en el orden en que suenan y donde empiezan */
struct vivo { uint8_t tipo, canal, nota, vel; uint16_t ms; };
static struct vivo g_cola[64]; static volatile uint32_t g_ch, g_ct;
static void encola(int tipo, int canal, int nota, int vel, int ms)
{
    if (!g_vivo || g_ch - g_ct >= 64) return;
    struct vivo *v = &g_cola[g_ch % 64]; v->tipo = (uint8_t)tipo; v->canal = (uint8_t)canal; v->nota = (uint8_t)nota; v->vel = (uint8_t)vel; v->ms = (uint16_t)ms;
    g_ch++;
}
/* grabar: el teclado del ordenador es un piano (fila de A: teclas blancas; fila de Q: negras), Z / X bajan o suben una octava */
static const uint8_t TECLA_SC[17] = { 0x1E, 0x11, 0x1F, 0x12, 0x20, 0x21, 0x14, 0x22, 0x15, 0x23, 0x16, 0x24, 0x25, 0x18, 0x26, 0x19, 0x27 };
static struct pt_toque g_tq[4096]; static volatile int g_ntq;
static int g_rec_s, g_rec_m, g_rec_canal, g_rec_base = 60, g_rec_beats = 4; static uint32_t g_rec_cuenta, g_rec_beat_us;
static int g_rec_abierta[128];
static uint8_t g_tecla_ant[17], g_zx_ant[2];

static void suelta_todo(void) { if (g_sn) for (int c = 0; c < 16; c++) sn_evento(g_sn, 5, c, 0, 0); }
static void lee_teclas(int64_t ahora_ms)                                  /* hilo: las teclas pulsadas ahora (grabando) */
{
    for (int k = 0; k < 2; k++) { int p = teclado_pulsada(k ? 0x2D : 0x2C); if (p && !g_zx_ant[k]) { g_rec_base += k ? 12 : -12; if (g_rec_base < 24) g_rec_base = 24; if (g_rec_base > 96) g_rec_base = 96; } g_zx_ant[k] = (uint8_t)p; }
    for (int k = 0; k < 17; k++) {
        int p = teclado_pulsada(TECLA_SC[k]) ? 1 : 0; if (p == g_tecla_ant[k]) continue;
        g_tecla_ant[k] = (uint8_t)p;
        int nota = g_rec_base + k; if (nota > 127) continue;
        int64_t rel = ahora_ms - (int64_t)g_rec_cuenta; if (rel < 0) rel = rel > -200 ? 0 : -1;
        if (p) {
            sn_evento(g_sn, 1, g_rec_canal, nota, 100);
            if (rel >= 0 && g_ntq < 4096) { g_tq[g_ntq].on_ms = (uint32_t)rel; g_tq[g_ntq].off_ms = (uint32_t)rel + 1; g_tq[g_ntq].nota = (uint8_t)nota; g_tq[g_ntq].vel = 100; g_rec_abierta[nota] = g_ntq + 1; g_ntq++; }
        } else {
            sn_evento(g_sn, 0, g_rec_canal, nota, 0);
            int a = g_rec_abierta[nota]; if (a > 0 && rel >= 0) g_tq[a - 1].off_ms = (uint32_t)rel > g_tq[a - 1].on_ms ? (uint32_t)rel : g_tq[a - 1].on_ms + 1;
            g_rec_abierta[nota] = 0;
        }
    }
}
static void hilo(void *arg)
{
    (void)arg;
    int audio = 0, modo_ant = 0; uint64_t quieto = 0, muestras = 0, t0 = 0, click = 0; uint32_t lat = 0;
    struct { uint8_t canal, nota; uint64_t fin; } cortas[16]; for (int i = 0; i < 16; i++) cortas[i].fin = 0;
    static int16_t buf[TROZO * 2];
    while (g_vivo) {
        uint64_t ahora = timer_get_uptime_ms();
        int modo = g_modo;
        if (modo != modo_ant) {                                           /* empieza o acaba */
            suelta_todo(); muestras = 0; t0 = ahora; click = 0; g_evi = 0; g_pos_ms = 0;
            for (int k = 0; k < 17; k++) g_tecla_ant[k] = (uint8_t)(teclado_pulsada(TECLA_SC[k]) ? 1 : 0);
            for (int k = 0; k < 128; k++) g_rec_abierta[k] = 0;
            modo_ant = modo;
        }
        if (g_parar && modo) {
            if (modo == 2) { uint32_t fin = (uint32_t)(muestras * 1000u / FREC) > lat + g_rec_cuenta ? (uint32_t)(muestras * 1000u / FREC) - lat - g_rec_cuenta : 0; for (int k = 0; k < 128; k++) if (g_rec_abierta[k] > 0) { struct pt_toque *t = &g_tq[g_rec_abierta[k] - 1]; t->off_ms = fin > t->on_ms ? fin : t->on_ms + 1; g_rec_abierta[k] = 0; } g_rec_hecho = 1; }
            suelta_todo(); g_modo = 0; modo = 0; modo_ant = 0; g_parar = 0;
        } else if (g_parar) g_parar = 0;
        int hay = modo || g_ch != g_ct || sn_activas(g_sn) > 0;
        if (!hay) {
            if (audio && ahora - quieto > 4000) { audio_sys_close(0); audio = 0; }
            thread_sleep(8); continue;
        }
        quieto = ahora;
        if (!audio && audio_sys_available() && audio_sys_open(FREC, 0xFFFEu) == 0) audio = 1;
        while (g_ct != g_ch) {
            struct vivo v = g_cola[g_ct % 64]; g_ct++;
            if (v.tipo == 6) {                                            /* nota corta (al escribir) */
                sn_evento(g_sn, 1, v.canal, v.nota, v.vel);
                for (int i = 0; i < 16; i++) if (!cortas[i].fin) { cortas[i].canal = v.canal; cortas[i].nota = v.nota; cortas[i].fin = ahora + v.ms; break; }
            } else sn_evento(g_sn, v.tipo, v.canal, v.nota, v.vel);
        }
        for (int i = 0; i < 16; i++) if (cortas[i].fin && ahora >= cortas[i].fin) { sn_evento(g_sn, 0, cortas[i].canal, cortas[i].nota, 0); cortas[i].fin = 0; }
        uint32_t oido = (uint32_t)(muestras * 1000u / FREC); oido = oido > lat ? oido - lat : 0;
        if (modo == 2) lee_teclas((int64_t)oido);
        if (audio) {
            uint64_t st[3];
            if (audio_sys_status(st) == 0) {
                uint32_t fifo = audio_sys_fifo_bytes(); uint64_t cola = fifo > st[0] ? fifo - st[0] : 0;
                lat = (uint32_t)(cola * 1000u / (FREC * 4u));
                if (cola > (uint64_t)FREC * 4u * 40u / 1000u) { g_pos_ms = (uint32_t)(muestras * 1000u / FREC) > lat ? (uint32_t)(muestras * 1000u / FREC) - lat : 0; thread_sleep(1); continue; }
            }
        } else {                                                          /* sin tarjeta de sonido: al paso del reloj */
            lat = 0;
            if (muestras * 1000u / FREC > ahora - t0) { thread_sleep(2); continue; }
        }
        if (modo) {
            uint64_t hasta = muestras + TROZO;
            while (g_evi < g_nev && (uint64_t)g_ev[g_evi].t_ms * FREC / 1000u < hasta) {
                const struct pt_evento *e = &g_ev[g_evi++];
                if (e->tipo == 2) { sn_evento(g_sn, 2, e->canal, e->nota, 0); sn_evento(g_sn, 3, e->canal, e->vel, 0); }
                else sn_evento(g_sn, e->tipo, e->canal, e->nota, e->vel);
            }
            if (modo == 2) {                                              /* el metronomo de la grabacion, sin fin */
                while ((click * g_rec_beat_us / 1000u) * FREC / 1000u < hasta) { sn_evento(g_sn, 1, 9, 37, click % (uint64_t)g_rec_beats == 0 ? 120 : 70); click++; }
            } else if (g_evi >= g_nev && muestras * 1000u / FREC > (g_nev ? g_ev[g_nev - 1].t_ms : 0) + 600u) { g_modo = 0; modo_ant = 0; }
        }
        sn_mezcla(g_sn, buf, TROZO);
        muestras += TROZO;
        if (audio) (void)audio_sys_write(buf, TROZO * 4u);
        g_pos_ms = (uint32_t)(muestras * 1000u / FREC) > lat ? (uint32_t)(muestras * 1000u / FREC) - lat : 0;
        thread_yield();
    }
    if (audio) audio_sys_close(0);
}
static void arranca_hilo(void)
{
    if (g_vivo) return;
    if (!g_sn) { g_sn = (struct sinte *)kmalloc(sizeof *g_sn); if (!g_sn) return; sn_init(g_sn, FREC); g_sn->volumen = 400; }   /* algo mas fuerte (la mezcla comprime por encima de 20000) */
    g_vivo = 1;
    if (!thread_create("partituras", hilo, 0)) g_vivo = 0;
}
static void espera_quieto(void)
{
    for (int k = 0; k < 400 && g_vivo && (g_modo || g_parar); k++) thread_sleep(1);
    if (!g_vivo) { g_modo = 0; g_parar = 0; }
}
static void para(void)
{
    if (!g_modo) return;
    g_parar = 1; espera_quieto(); g_ver++;
}
static void suena_nota(int s, int midi)                                   /* al escribir: se oye la nota */
{
    if (!g_hay || s < 0 || s >= g_P.np) return;
    arranca_hilo();
    int c = canal_de(s);
    encola(2, c, g_P.p[s].programa, 0, 0); encola(3, c, g_P.p[s].volumen, 0, 0);
    int v = g_P.p[s].perc ? pt_bat_sonido(midi) : midi + g_P.p[s].transp;
    if (v >= 0 && v < 128) encola(6, c, v, 90, 450);
}
static int ticks_pulso(const struct pt_compas *c) { return c->den == 8 && c->num % 3 == 0 && c->num > 3 ? 3 * PT_REDONDA / 8 : PT_REDONDA / (c->den ? c->den : 4); }
static uint32_t ms_de(const struct pt_compas *c, uint32_t ticks) { return (uint32_t)((uint64_t)ticks * 60000u / ((uint64_t)(c->tempo ? c->tempo : 100) * PT_TPQ)); }
static void marcas(int m0, uint32_t desfase)
{
    g_nmord = pt_recorrido(&g_P, m0, g_mord, 4096);
    uint32_t t = desfase;
    for (int k = 0; k < g_nmord; k++) { g_mms[k] = t; t += ms_de(&g_P.c[g_mord[k]], pt_compas_ticks(&g_P.c[g_mord[k]])); }
    g_mms[g_nmord] = t;
}
static int prepara_eventos(int m0, int sin_canal, uint32_t desfase, int metro)
{
    if (g_ev) { kfree(g_ev); g_ev = 0; } g_nev = 0;
    int cap = 30000, n = -1;
    for (int intento = 0; intento < 3 && n < 0; intento++, cap *= 4) {
        g_ev = (struct pt_evento *)kmalloc((uint32_t)cap * sizeof *g_ev); if (!g_ev) return -1;
        n = pt_eventos(&g_P, m0, g_ev, cap, 0);
        if (n < 0) { kfree(g_ev); g_ev = 0; }
    }
    if (n < 0) return -1;
    int k = 0;                                                            /* quita el pentagrama que se graba y desplaza */
    for (int i = 0; i < n; i++) { if (sin_canal >= 0 && g_ev[i].canal == sin_canal && g_ev[i].tipo != 2) continue; g_ev[k] = g_ev[i]; g_ev[k].t_ms += desfase; k++; }
    n = k;
    if (metro) {                                                          /* el metronomo mezclado con las notas */
        marcas(m0, desfase);
        int nc = 0; for (int q = 0; q < g_nmord; q++) { const struct pt_compas *c = &g_P.c[g_mord[q]]; nc += (int)(pt_compas_ticks(c) / (uint32_t)ticks_pulso(c)) + 1; }
        struct pt_evento *e2 = (struct pt_evento *)kmalloc((uint32_t)(n + nc + 1) * sizeof *e2);
        if (e2) {
            int a = 0, o = 0;
            for (int q = 0; q < g_nmord; q++) {
                const struct pt_compas *c = &g_P.c[g_mord[q]]; uint32_t T = pt_compas_ticks(c), tp = (uint32_t)ticks_pulso(c);
                for (uint32_t b = 0; b * tp < T; b++) {
                    uint32_t t = g_mms[q] + ms_de(c, b * tp);
                    while (a < n && g_ev[a].t_ms <= t) e2[o++] = g_ev[a++];
                    e2[o].t_ms = t; e2[o].tipo = 1; e2[o].canal = 9; e2[o].nota = 37; e2[o].vel = b ? 70 : 120; o++;
                }
            }
            while (a < n) e2[o++] = g_ev[a++];
            kfree(g_ev); g_ev = e2; n = o;
        }
    }
    g_nev = n;
    return n;
}
static void reproduce(int desde_principio)
{
    if (!g_hay) return;
    if (g_modo) { para(); return; }
    arranca_hilo();
    if (!g_vivo) { error("No se pudo arrancar el sonido."); return; }
    int m0 = desde_principio ? 0 : (g_sm >= 0 ? g_sm : g_m);
    if (prepara_eventos(m0, -1, 0, g_metro_rep) < 0) { error("La partitura es demasiado larga para tocarla."); return; }
    marcas(m0, 0);
    g_evi = 0; g_pos_ms = 0; g_modo = 1; g_ver++;
    avisa(audio_sys_available() ? "Reproduciendo (Espacio para parar)." : "Reproduciendo sin sonido: no hay tarjeta de sonido.");
}
static void graba(void)
{
    if (!g_hay) return;
    if (g_modo) { para(); return; }
    arranca_hilo();
    if (!g_vivo) { error("No se pudo arrancar el sonido."); return; }
    int s = g_s, m = g_sm >= 0 ? g_sm : g_m;
    if (g_P.p[s].perc) { error("Para grabar, elige un pentagrama que no sea de percusi\303\263n."); return; }
    const struct pt_compas *c = &g_P.c[m];
    g_rec_s = s; g_rec_m = m; g_rec_canal = canal_de(s);
    g_rec_cuenta = ms_de(c, pt_compas_ticks(c));                          /* un compas de cuenta */
    g_rec_beat_us = (uint32_t)((uint64_t)ticks_pulso(c) * 60000000u / ((uint64_t)(c->tempo ? c->tempo : 100) * PT_TPQ));
    g_rec_beats = (int)(pt_compas_ticks(c) / (uint32_t)ticks_pulso(c)); if (g_rec_beats < 1) g_rec_beats = 1;
    g_rec_base = g_P.p[s].clave == PT_FA ? 48 : 60;
    if (prepara_eventos(m, g_rec_canal, g_rec_cuenta, 0) < 0) g_nev = 0;
    marcas(m, g_rec_cuenta);
    encola(2, g_rec_canal, g_P.p[s].programa, 0, 0); encola(3, g_rec_canal, 110, 0, 0);
    g_ntq = 0; g_rec_hecho = 0; g_evi = 0; g_pos_ms = 0; g_modo = 2; g_ver++;
    avisa("Grabando tras un comp\303\241s de cuenta: toca con A S D F G H J K L (blancas) y W E T Y U O P (negras); Z/X octava; Espacio para.");
}
static void fin_grabacion(void)
{
    g_rec_hecho = 0;
    int n = g_ntq;
    if (!n) { avisa("No se toc\303\263 ninguna nota."); return; }
    apunta();
    if (pt_graba(&g_P, g_rec_s, g_rec_m, g_tq, n, g_cuant) < 0) { error("No se pudo escribir lo tocado."); return; }
    cambio();
    char m[96] = "Grabadas "; s_num(m, n, sizeof m); s_cat(m, n == 1 ? " nota." : " notas.", sizeof m); avisa(m);
    g_m = g_rec_m; g_t = 0; g_s = g_rec_s; g_sm = -1;
}
/* donde va la reproduccion: compas y tick */
static int posicion_sonando(int *m, uint32_t *t)
{
    if (!g_modo || !g_nmord) return 0;
    uint32_t p = g_pos_ms; int k = 0;
    while (k + 1 < g_nmord && g_mms[k + 1] <= p) k++;
    if (p < g_mms[0]) return 0;
    const struct pt_compas *c = &g_P.c[g_mord[k]];
    uint64_t tk = (uint64_t)(p - g_mms[k]) * ((uint64_t)(c->tempo ? c->tempo : 100) * PT_TPQ) / 60000u;
    uint32_t T = pt_compas_ticks(c); if (tk >= T) tk = T ? T - 1 : 0;
    *m = g_mord[k]; *t = (uint32_t)tk;
    return 1;
}

/* ------------------------------------------------------------------------------------------------ partituras nuevas y archivos */
enum { NV_PIANO, NV_VOZ, NV_GUITARRA, NV_CUARTETO, NV_ROCK, NV_CORO, NV_SOLO };
static int nueva(int tipo, int programa)
{
    struct pt_part Q; uint8_t pr[PT_MAXP]; int np = 1; const char *tit = "Partitura nueva";
    switch (tipo) {
    case NV_PIANO: pr[0] = 0; pr[1] = 0; np = 2; break;
    case NV_VOZ: pr[0] = 52; pr[1] = 0; pr[2] = 0; np = 3; break;
    case NV_GUITARRA: pr[0] = 25; np = 1; break;
    case NV_CUARTETO: pr[0] = 40; pr[1] = 40; pr[2] = 41; pr[3] = 42; np = 4; break;
    case NV_ROCK: pr[0] = 26; pr[1] = 33; pr[2] = 128; np = 3; break;
    case NV_CORO: pr[0] = 52; pr[1] = 52; pr[2] = 52; pr[3] = 52; np = 4; break;
    default: pr[0] = (uint8_t)programa; np = 1; break;
    }
    if (pt_nueva(&Q, tit, np, pr, 4, 4, 0, 100, 16)) { error("No hay memoria para la partitura."); return -1; }
    if (tipo == NV_PIANO || tipo == NV_VOZ) { int b = tipo == NV_VOZ ? 1 : 0; Q.p[b + 1].clave = PT_FA; s_cpy(Q.p[b].nombre, "Piano", 24); s_cpy(Q.p[b + 1].nombre, "Piano (izq.)", 24); }
    if (tipo == NV_VOZ) s_cpy(Q.p[0].nombre, "Voz", 24);
    if (tipo == NV_GUITARRA) Q.p[0].tab = 1;
    if (tipo == NV_ROCK) { Q.p[0].tab = 1; Q.p[1].tab = 0; }
    if (tipo == NV_CUARTETO) { s_cpy(Q.p[0].nombre, "Viol\303\255n I", 24); s_cpy(Q.p[1].nombre, "Viol\303\255n II", 24); }
    if (tipo == NV_CORO) { static const char *const N[4] = { "Soprano", "Contralto", "Tenor", "Bajo" }; for (int s = 0; s < 4; s++) s_cpy(Q.p[s].nombre, N[s], 24); Q.p[2].clave = PT_SOL8; Q.p[3].clave = PT_FA; }
    para();
    if (g_hay) pt_libera(&g_P);
    g_P = Q; g_hay = 1; olvida_historia();
    g_ruta[0] = 0; g_cambiada = 0; g_m = 0; g_t = 0; g_s = 0; g_sm = -1; g_scroll = 0; g_solo = -1;
    for (int s = 0; s < PT_MAXP; s++) { g_up[s] = 0; g_uo[s] = 5; }
    for (int s = 0; s < g_P.np; s++) { int cl = g_P.p[s].clave; g_up[s] = cl == PT_FA ? 1 : cl == PT_DO3 ? 0 : 6; g_uo[s] = cl == PT_FA ? 3 : cl == PT_DO3 ? 4 : cl == PT_SOL8 ? 4 : 4; if (cl == PT_SOL) { g_up[s] = 6; g_uo[s] = 4; } }
    cambio(); g_cambiada = 0; g_msg[0] = 0;
    return 0;
}
static void carpeta(char *o, int cap)
{
    extern int acceso_carpeta(int tipo, char *out, uint32_t cap);
    o[0] = 0; (void)acceso_carpeta(0, o, (uint32_t)cap);
    if (!o[0]) s_cpy(o, "/usuario", cap);
    int n = s_len(o); if (n && o[n - 1] == '/') o[n - 1] = 0;
}
static int guarda_en(const char *ruta)
{
    if (!g_hay || !ruta || !ruta[0]) return -1;
    uint32_t nf = 0; for (uint32_t i = 0; i < g_P.nc; i++) for (int s = 0; s < g_P.np; s++) nf += g_P.c[i].ne[s];
    uint32_t cap = 16384 + nf * 400u; char *b = (char *)kmalloc(cap); if (!b) { error("No hay memoria para guardar."); return -1; }
    int n;
    if (termina(ruta, ".mid") || termina(ruta, ".midi")) n = pt_a_midi(&g_P, (uint8_t *)b, cap);
    else if (termina(ruta, ".abc")) n = pt_a_abc(&g_P, b, cap);                  /* SOMA_463_PARTITURA_IA */
    else if (termina(ruta, ".musicxml") || termina(ruta, ".xml")) n = pt_a_musicxml(&g_P, b, cap);
    else n = pt_guarda(&g_P, b, cap);
    int r = n > 0 ? vfs_write(ruta, b, (uint32_t)n) : -1;
    kfree(b);
    char m[220];
    if (r < 0) { s_cpy(m, "No se pudo guardar en ", sizeof m); s_cat(m, ruta, sizeof m); error(m); return -1; }
    s_cpy(m, "Guardado en ", sizeof m); s_cat(m, ruta, sizeof m); avisa(m);
    return 0;
}
static int abre_archivo(const char *ruta)
{
    uint32_t n = 0; char *b = vfs_read_alloc(ruta, &n);
    char m[220];
    if (!b) { s_cpy(m, "No encuentro ", sizeof m); s_cat(m, ruta, sizeof m); error(m); return -1; }
    struct pt_part Q; int r;
    { uint8_t *z = (uint8_t *)&Q; for (uint32_t k = 0; k < sizeof Q; k++) z[k] = 0; }   /* SOMA_463: pt_carga/pt_de_midi/pt_de_musicxml liberan lo que habia */
    if (n >= 4 && b[0] == 'M' && b[1] == 'T' && b[2] == 'h' && b[3] == 'd') r = pt_de_midi(&Q, (const uint8_t *)b, n, g_cuant);
    else if (n >= 14 && pref(b, "SOMA-PARTITURA")) r = pt_carga(&Q, b, n);
    else if (termina(ruta, ".abc") || (n >= 2 && b[0] == 'X' && b[1] == ':')) r = pt_de_abc(&Q, b, n, 0);   /* SOMA_463_PARTITURA_IA */
    else r = pt_de_musicxml(&Q, b, n);
    kfree(b);
    if (r) { s_cpy(m, "No entiendo ", sizeof m); s_cat(m, ruta, sizeof m); s_cat(m, " (partitura .spt, MIDI, MusicXML o ABC).", sizeof m); error(m); return -1; }
    para();
    if (g_hay) pt_libera(&g_P);
    g_P = Q; g_hay = 1; olvida_historia();
    if (termina(ruta, ".spt")) s_cpy(g_ruta, ruta, sizeof g_ruta);
    else {                                                                /* importado: se guardara como .spt al lado */
        s_cpy(g_ruta, ruta, sizeof g_ruta); int k = s_len(g_ruta); while (k > 0 && g_ruta[k - 1] != '.' && g_ruta[k - 1] != '/') k--;
        if (k > 0 && g_ruta[k - 1] == '.') g_ruta[k - 1] = 0;
        s_cat(g_ruta, ".spt", sizeof g_ruta);
        if (!g_P.titulo[0] || s_eq(g_P.titulo, "MIDI")) { const char *f = ruta; for (const char *q = ruta; *q; q++) if (*q == '/') f = q + 1; s_cpy(g_P.titulo, f, sizeof g_P.titulo); int z = s_len(g_P.titulo); while (z > 0 && g_P.titulo[z - 1] != '.') z--; if (z > 1) g_P.titulo[z - 1] = 0; }
    }
    g_m = 0; g_t = 0; g_s = 0; g_sm = -1; g_scroll = 0; g_solo = -1;
    for (int s = 0; s < PT_MAXP; s++) { g_up[s] = 6; g_uo[s] = g_P.p[s < g_P.np ? s : 0].clave == PT_FA ? 2 : 4; }
    cambio(); g_cambiada = 0;
    s_cpy(m, "Abierto ", sizeof m); s_cat(m, ruta, sizeof m); avisa(m);
    return 0;
}
static void ruta_por_defecto(char *r, int cap, const char *ext)
{
    if (g_ruta[0]) { s_cpy(r, g_ruta, cap); int k = s_len(r); while (k > 0 && r[k - 1] != '.' && r[k - 1] != '/') k--; if (k > 0 && r[k - 1] == '.') r[k - 1] = 0; }
    else {
        carpeta(r, cap); s_cat(r, "/", cap);
        /* SOMA_483_HZ_DATOS: el nombre como el titulo, con sus espacios y tildes (antes «Vals_de_la_manana»), y sin pisar otra */
        char t[64]; int j = 0; for (int i = 0; g_P.titulo[i] && j < 60; i++) { char c = g_P.titulo[i]; t[j++] = (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') ? ' ' : c; } t[j] = 0;
        while (j && ((uint8_t)t[j - 1] & 0xC0) == 0x80) { int q = j; while (q && ((uint8_t)t[q - 1] & 0xC0) == 0x80) q--; if (q && (uint8_t)t[q - 1] >= 0xC0) { uint8_t c0 = (uint8_t)t[q - 1]; int len = c0 >= 0xF0 ? 4 : c0 >= 0xE0 ? 3 : 2; if (j - (q - 1) < len) t[j = q - 1] = 0; } break; }
        int base = s_len(r);
        s_cat(r, t[0] ? t : "Partitura", cap);
        s_cat(r, ext, cap);
        if (vfs_size(r) >= 0) {
            for (int k = 2; k < 100; k++) {
                r[base] = 0; s_cat(r, t[0] ? t : "Partitura", cap); s_cat(r, " ", cap);
                char nb[4]; int q = 0; if (k >= 10) nb[q++] = (char)('0' + k / 10); nb[q++] = (char)('0' + k % 10); nb[q] = 0; s_cat(r, nb, cap);
                s_cat(r, ext, cap);
                if (vfs_size(r) < 0) break;
            }
        }
        return;
    }
    s_cat(r, ext, cap);
}

/* ------------------------------------------------------------------------------------------------ escribir */
static int alt_armadura(int paso, int arm)
{
    static const uint8_t SOS[7] = { 3, 0, 4, 1, 5, 2, 6 }, BEM[7] = { 6, 2, 5, 1, 4, 0, 3 };   /* fa do sol re la mi si / si mi la re sol do fa */
    for (int k = 0; k < (arm > 0 ? arm : -arm) && k < 7; k++) if ((arm > 0 ? SOS[k] : BEM[k]) == paso) return arm > 0 ? 1 : -1;
    return 0;
}
static int base_clave(int clave) { return clave == PT_FA ? 2 * 7 + 4 : clave == PT_DO3 ? 3 * 7 + 3 : 4 * 7 + 2; }   /* nota de la linea de abajo */
static struct pt_fig fig_nueva(int nn)
{
    struct pt_fig f; uint8_t *p = (uint8_t *)&f; for (unsigned k = 0; k < sizeof f; k++) p[k] = 0;
    f.fig = (uint8_t)g_fig; f.puntos = (uint8_t)g_pun; f.tres = (uint8_t)g_tres; f.dur = (uint16_t)pt_dur(g_fig, g_pun, g_tres); f.nn = (uint8_t)nn;
    return f;
}
static void pon(const struct pt_fig *f)
{
    if (!g_hay) return;
    ajusta_cursor();
    apunta();
    int m2 = g_m; uint32_t t2 = g_t;
    if (pt_pon(&g_P, g_m, g_s, g_t, f, &m2, &t2) < 0) { error("No cabe: la partitura ha llegado al m\303\241ximo de compases."); return; }
    int i = pt_busca(&g_P, g_m, g_s, g_t);
    g_sm = g_m; g_ss = g_s; g_si = i;
    g_m = m2; g_t = t2;
    cambio();
}
static void nota_en(int paso, int oct, int alt)
{
    struct pt_fig f = fig_nueva(1);
    f.n[0].paso = (uint8_t)paso; f.n[0].oct = (int8_t)oct; f.n[0].alt = (int8_t)alt;
    pon(&f);
    g_up[g_s] = paso; g_uo[g_s] = oct;
    suena_nota(g_ss, pt_midi(&f.n[0]));
}
static void nota_letra(int paso, int acorde)
{
    if (!g_hay) return;
    ajusta_cursor();
    int arm = g_P.c[g_m].arm;
    if (acorde) {                                                         /* Mayus+letra: la nota por encima de la mas aguda */
        struct pt_fig *f = sel();
        if (!f || !f->nn) { error("Para hacer un acorde, elige antes una nota."); return; }
        if (f->nn >= PT_MAXN) { error("El acorde ya tiene el m\303\241ximo de notas."); return; }
        const struct pt_nota *a = &f->n[f->nn - 1]; int da = a->oct * 7 + a->paso, oct = a->oct;
        while (oct * 7 + paso <= da) oct++;
        struct pt_nota n; n.paso = (uint8_t)paso; n.oct = (int8_t)oct; n.alt = (int8_t)alt_armadura(paso, g_P.c[g_sm].arm); n.liga = 0;
        apunta();
        if (pt_acorde_anade(&g_P, g_sm, g_ss, g_si, n) < 0) { error("No se pudo a\303\261adir la nota."); return; }
        cambio(); suena_nota(g_ss, pt_midi(&n));
        return;
    }
    int d0 = g_uo[g_s] * 7 + g_up[g_s], mejor = g_uo[g_s];
    for (int o = g_uo[g_s] - 1; o <= g_uo[g_s] + 1; o++) { int d = o * 7 + paso - d0, dm = mejor * 7 + paso - d0; if ((d < 0 ? -d : d) < (dm < 0 ? -dm : dm)) mejor = o; }
    if (mejor < 0) mejor = 0;
    if (mejor > 9) mejor = 9;
    nota_en(paso, mejor, alt_armadura(paso, arm));
}
static void silencio(void) { struct pt_fig f = fig_nueva(0); pon(&f); }
static void altura(int semitonos)
{
    struct pt_fig *f = sel(); if (!f || !f->nn) { error("Elige antes una nota."); return; }
    apunta();
    if (pt_altura(&g_P, g_sm, g_ss, g_si, semitonos) < 0) { error("Fuera del registro."); return; }
    f = sel(); cambio();
    if (f) { g_up[g_ss] = f->n[f->nn - 1].paso; g_uo[g_ss] = f->n[f->nn - 1].oct; for (int k = 0; k < f->nn; k++) suena_nota(g_ss, pt_midi(&f->n[k])); }
}
static void alteracion(int alt)                                           /* sostenido, bemol o becuadro a las notas elegidas */
{
    struct pt_fig *f = sel(); if (!f || !f->nn) { error("Elige antes una nota."); return; }
    apunta(); f = sel();
    for (int k = 0; k < f->nn; k++) f->n[k].alt = (int8_t)(f->n[k].alt == alt && alt ? 0 : alt);
    cambio(); for (int k = 0; k < f->nn; k++) suena_nota(g_ss, pt_midi(&f->n[k]));
}
static void cambia_figura(int fig, int puntos, int tres)                  /* nueva duracion para la figura elegida (fuera del modo escritura) */
{
    struct pt_fig *f = sel(); if (!f) return;
    struct pt_fig n = *f; n.fig = (uint8_t)fig; n.puntos = (uint8_t)puntos; n.tres = (uint8_t)tres; n.dur = (uint16_t)pt_dur(fig, puntos, tres); n.compas_entero = 0;
    for (int k = 0; k < n.nn; k++) n.n[k].liga = 0;
    int m = g_sm, s = g_ss; uint32_t t = pt_inicio(&g_P, m, s, g_si);
    apunta();
    int m2; uint32_t t2;
    if (pt_pon(&g_P, m, s, t, &n, &m2, &t2) < 0) { error("No se pudo cambiar la figura."); return; }
    g_sm = m; g_ss = s; g_si = pt_busca(&g_P, m, s, t);
    cambio();
}
static void liga(void)                                                    /* T: una nota igual a la elegida, ligada */
{
    struct pt_fig *f = sel(); if (!f || !f->nn) { error("Elige antes una nota."); return; }
    struct pt_fig n = fig_nueva(f->nn);
    for (int k = 0; k < f->nn; k++) { n.n[k] = f->n[k]; n.n[k].liga = 0; }
    int sm = g_sm, ss = g_ss, si = g_si;
    uint32_t fin = pt_inicio(&g_P, sm, ss, si) + f->dur; int mf = sm; if (fin >= pt_compas_ticks(&g_P.c[sm])) { mf++; fin = 0; }
    g_m = mf; g_t = fin; g_s = ss;
    pon(&n);
    struct pt_fig *a = F(sm, ss, si); if (a) for (int k = 0; k < a->nn; k++) a->n[k].liga = 1;
    cambio();
}
static void borra(void)
{
    struct pt_fig *f = sel(); if (!f) return;
    if (!f->nn && f->compas_entero) return;
    apunta();
    int m = g_sm, s = g_ss; uint32_t t = pt_inicio(&g_P, m, s, g_si);
    if (pt_silencio(&g_P, m, s, g_si) < 0) return;
    g_si = pt_busca(&g_P, m, s, t); if (g_si < 0) g_sm = -1;
    cambio();
}
static void art(int bit) { struct pt_fig *f = sel(); if (!f || !f->nn) { error("Elige antes una nota."); return; } apunta(); f = sel(); f->art ^= (uint8_t)bit; cambio(); }
static void dinamica(int d) { struct pt_fig *f = sel(); if (!f) { error("Elige antes una nota."); return; } apunta(); f = sel(); f->din = (uint8_t)(f->din == d ? 0 : d); cambio(); }
static void mueve(int dir, int compas)                                    /* flechas: figura o compas siguiente/anterior */
{
    if (!g_hay) return;
    ajusta_cursor();
    int m = g_sm >= 0 ? g_sm : g_m, s = g_sm >= 0 ? g_ss : g_s, i = g_sm >= 0 ? g_si : pt_busca(&g_P, g_m, g_s, g_t);
    if (compas) { m += dir; if (m < 0) m = 0; if ((uint32_t)m >= g_P.nc) m = (int)g_P.nc - 1; elige(m, s, 0); return; }
    if (i < 0) i = 0;
    i += dir;
    if (i < 0) { if (m == 0) i = 0; else { m--; i = g_P.c[m].ne[s] - 1; } }
    else if (i >= g_P.c[m].ne[s]) { if ((uint32_t)m + 1 < g_P.nc) { m++; i = 0; } else i = g_P.c[m].ne[s] - 1; }
    elige(m, s, i);
}

/* ------------------------------------------------------------------------------------------------ barras de texto y menus */
enum { BA_NADA, BA_ABRIR, BA_GUARDAR, BA_TITULO, BA_AUTOR, BA_TEMPO, BA_CIFRA, BA_LETRA, BA_COMPASES, BA_NOMBRE, BA_COMPAS_LIBRE, BA_IA };
static int g_barra; static struct tfield g_tb; static char g_bb[200];
static char g_ia_ultima[200];
static int g_ia_ctx;                                                      /* SOMA_463_PARTITURA_IA: se le paso la partitura (es un cambio) */
static void ia_lanza(const char *pet);
static char g_sug[8][160]; static int g_nsug;
static void lista(void)
{
    g_nsug = 0;
    static char l[8192]; char d[4][96]; int nd = 0;
    carpeta(d[nd++], 96); s_cpy(d[nd++], "/usuario", 96); s_cpy(d[nd++], "/usuario/Descargas", 96); s_cpy(d[nd++], "/tmp", 96);
    for (int k = 0; k < nd && g_nsug < 8; k++) {
        l[0] = 0; (void)vfs_format_list_ext(0, d[k], l, sizeof l);
        const char *s = l; if (s[0] == 'A') { while (*s && *s != ' ') s++; if (*s) s++; }
        while (*s && g_nsug < 8) {
            const char *e = s; while (*e && !(e[0] == ',' && e[1] == ' ')) e++;
            int L = (int)(e - s); if (L > 159) L = 159;
            char r[160]; for (int i = 0; i < L; i++) r[i] = s[i]; r[L] = 0;
            if (r[0] == '/' && (termina(r, ".spt") || termina(r, ".mid") || termina(r, ".midi") || termina(r, ".musicxml") || termina(r, ".xml") || termina(r, ".abc"))) {
                int rep = 0; for (int q = 0; q < g_nsug; q++) if (s_eq(g_sug[q], r)) rep = 1;
                if (!rep) s_cpy(g_sug[g_nsug++], r, 160);
            }
            s = *e ? e + 2 : e;
        }
    }
}
/* SOMA_926_SELECTOR: Abrir, Guardar como y Exportar van con el cuadro comun (antes, una barra donde escribir la ruta) */
static struct selector g_sel;
static uint32_t sel_ver930(void) { return selector_activo(&g_sel) ? selector_gen() * 31u + 1u : 0u; }   /* SOMA_930 */
static void sel_abre_pt(int guardar, const char *ext)               /* ext: ".spt", ".mid", ".musicxml" o ".abc" */
{
    char r[SEL_RUTA_MAX];
    if (!guardar) { carpeta(r, sizeof r); selector_abre(&g_sel, SEL_ABRIR, "Abrir una partitura", r, 0, "spt,mid,midi,musicxml,xml,mxl,abc"); g_ver++; return; }
    ruta_por_defecto(r, sizeof r, ext);
    char nb[SEL_NOMBRE_MAX]; const char *b = r; for (const char *q = r; *q; q++) if (*q == '/') b = q + 1;
    s_cpy(nb, b, sizeof nb); sel_sube(r);
    char ex[48]; s_cpy(ex, ext + 1, sizeof ex); s_cat(ex, ",spt,mid,musicxml,abc", sizeof ex);
    selector_abre(&g_sel, SEL_GUARDAR, s_eq(ext, ".spt") ? "Guardar la partitura como" : "Exportar la partitura", r, nb, ex);
    g_ver++;
}
static int sel_fin_pt(int res)
{
    if (res != SEL_LISTO) return 1;
    char v[SEL_RUTA_MAX]; s_cpy(v, selector_ruta(&g_sel), sizeof v);
    if (g_sel.modo == SEL_ABRIR) (void)abre_archivo(v);
    else if (guarda_en(v) == 0 && termina(v, ".spt")) { s_cpy(g_ruta, v, sizeof g_ruta); g_cambiada = 0; }
    g_ver++;
    return 1;
}
static void abre_barra(int tipo)
{
    if (tipo == BA_ABRIR || tipo == BA_GUARDAR) { sel_abre_pt(tipo == BA_GUARDAR, ".spt"); return; }   /* SOMA_926_SELECTOR */
    g_barra = tipo; g_nsug = 0;
    tf_init(&g_tb, g_bb, sizeof g_bb, 0);
    char r[200]; r[0] = 0;
    struct pt_fig *f = sel();
    switch (tipo) {
    case BA_ABRIR: carpeta(r, sizeof r); s_cat(r, "/", sizeof r); lista(); break;
    case BA_GUARDAR: ruta_por_defecto(r, sizeof r, ".spt"); break;
    case BA_TITULO: s_cpy(r, g_P.titulo, sizeof r); break;
    case BA_AUTOR: s_cpy(r, g_P.autor, sizeof r); break;
    case BA_TEMPO: s_num(r, g_P.c[g_sm >= 0 ? g_sm : g_m].tempo, sizeof r); break;
    case BA_CIFRA: if (f) s_cpy(r, f->cifra, sizeof r); break;
    case BA_LETRA: if (f) s_cpy(r, f->letra, sizeof r); break;
    case BA_COMPASES: s_cpy(r, "4", sizeof r); break;
    case BA_NOMBRE: s_cpy(r, g_P.p[g_s].nombre, sizeof r); break;
    case BA_COMPAS_LIBRE: s_cpy(r, "5/4", sizeof r); break;
    case BA_IA: s_cpy(r, g_ia_ultima, sizeof r); break;
    default: break;
    }
    tf_set(&g_tb, r); if (tipo != BA_ABRIR && tipo != BA_GUARDAR) tf_select_all(&g_tb);
    g_ver++;
}
static void cierra_barra(void) { g_barra = BA_NADA; g_nsug = 0; g_ver++; }
static void siguiente_nota(void)                                          /* letra y cifrado: pasa a la siguiente nota */
{
    int m = g_sm, s = g_ss, i = g_si;
    for (;;) {
        i++;
        if (i >= g_P.c[m].ne[s]) { m++; i = 0; if ((uint32_t)m >= g_P.nc) return; }
        if (g_P.c[m].f[s][i].nn) { elige(m, s, i); return; }
    }
}
static void barra_ok(void)
{
    const char *v = g_bb; int n = 0;
    switch (g_barra) {
    case BA_ABRIR: if (abre_archivo(v) == 0) cierra_barra(); return;
    case BA_IA: if (!v[0]) { error("Escribe lo que quieres que componga la IA."); return; } s_cpy(g_ia_ultima, v, sizeof g_ia_ultima); cierra_barra(); ia_lanza(v); return;
    case BA_GUARDAR: if (guarda_en(v) == 0) { if (termina(v, ".spt")) { s_cpy(g_ruta, v, sizeof g_ruta); g_cambiada = 0; } cierra_barra(); } return;
    case BA_TITULO: apunta(); s_cpy(g_P.titulo, v, sizeof g_P.titulo); cambio(); break;
    case BA_AUTOR: apunta(); s_cpy(g_P.autor, v, sizeof g_P.autor); cambio(); break;
    case BA_NOMBRE: apunta(); s_cpy(g_P.p[g_s].nombre, v, 24); cambio(); break;
    case BA_TEMPO:
        if (!a_num(v, &n) || n < 20 || n > 400) { error("El tempo va de 20 a 400 negras por minuto."); return; }
        apunta(); pt_pon_tempo(&g_P, g_sm >= 0 ? g_sm : g_m, n); cambio(); break;
    case BA_COMPASES:
        if (!a_num(v, &n) || n < 1 || n > 500) { error("Escribe cu\303\241ntos compases (1 a 500)."); return; }
        apunta(); if (pt_inserta_compases(&g_P, (int)g_P.nc, n) < 0) error("No caben m\303\241s compases."); cambio(); break;
    case BA_COMPAS_LIBRE: {
        int a = 0, b = 0; const char *q = v; if (!a_num(q, &a)) { error("Escribe el comp\303\241s as\303\255: 7/8"); return; }
        while (*q && *q != '/') q++;
        if (*q != '/' || !a_num(q + 1, &b) || pt_pon_compas(&g_P, g_sm >= 0 ? g_sm : g_m, a, b) < 0) { error("Ese comp\303\241s no vale (el de abajo: 1, 2, 4, 8, 16 o 32)."); return; }
        cambio(); break; }
    case BA_CIFRA: case BA_LETRA: {
        struct pt_fig *f = sel(); if (!f) { cierra_barra(); return; }
        apunta(); f = sel();
        if (g_barra == BA_CIFRA) s_cpy(f->cifra, v, sizeof f->cifra); else s_cpy(f->letra, v, sizeof f->letra);
        cambio();
        int tipo = g_barra; siguiente_nota();                             /* como en Encore: sigue con la nota siguiente */
        struct pt_fig *g = sel(); tf_set(&g_tb, g ? (tipo == BA_CIFRA ? g->cifra : g->letra) : ""); tf_select_all(&g_tb);
        return; }
    default: break;
    }
    cierra_barra();
}

/* menus */
enum {
    A_NADA, A_NV_PIANO, A_NV_VOZ, A_NV_GUIT, A_NV_CUART, A_NV_ROCK, A_NV_CORO, A_NV_SOLO, A_ABRIR, A_GUARDAR, A_GUARDAR_COMO, A_EXP_MIDI, A_EXP_XML, A_EXP_PARTE,
    A_DESHACER, A_REHACER, A_BORRAR, A_INS_COMPAS, A_BORRA_COMPAS, A_ANADE_COMPASES, A_SUBE, A_BAJA, A_SUBE8, A_BAJA8,
    A_FIG0, A_PUNTO = A_FIG0 + 7, A_TRES, A_SILENCIO, A_SOST, A_BEMOL, A_BECUADRO, A_LIGA, A_STACC, A_ACENTO, A_TENUTO, A_CALDERON,
    A_DIN0, A_CIFRA = A_DIN0 + 9, A_LETRA, A_ESCRITURA,
    A_COMPAS0, A_COMPAS_OTRO = A_COMPAS0 + 10, A_ARM0, A_TITULO = A_ARM0 + 15, A_AUTOR, A_TEMPO, A_TRANSP0, A_CPS0 = A_TRANSP0 + 8,
    A_REP_INI = A_CPS0 + 9, A_REP_FIN, A_DOBLE, A_TAB, A_NOMBRE, A_QUITA_PENTA, A_ADD0, A_INSTR0 = A_ADD0 + 24,
    A_TOCAR = A_INSTR0 + 24, A_TOCAR_INI, A_PARAR, A_GRABAR, A_METRO, A_CUANT0, A_VER_TODO = A_CUANT0 + 3, A_VER0, A_ZOOM_MAS = A_VER0 + PT_MAXP, A_ZOOM_MENOS, A_AYUDA,
    A_EXP_ABC, A_IA, A_IA0                                                /* SOMA_463_PARTITURA_IA: A_IA0..: las peticiones hechas */
};
/* SOMA_463_PARTITURA_IA: lo que se le puede pedir de un clic (las dos primeras abren la barra para cambiarlas) */
#define IA_N 7
static const char *const IA_PET[IA_N] = {
    "Crea una melod\303\255a allegro en do mayor, comp\303\241s de 3/4, de doce compases",
    "Comp\303\263n un vals para piano (melod\303\255a y acompa\303\261amiento) en sol mayor, de diecis\303\251is compases",
    "Contin\303\272a la partitura con ocho compases m\303\241s, en el mismo estilo, y term\303\255nala en la t\303\263nica",
    "A\303\261ade un acompa\303\261amiento de piano para la mano izquierda (clave de fa), sin cambiar la melod\303\255a",
    "Pon el cifrado de los acordes sobre la melod\303\255a (armon\303\255zala), sin cambiar las notas",
    "A\303\261ade una segunda voz que armonice la melod\303\255a (sobre todo en terceras y sextas)",
    "Haz una variaci\303\263n de la melod\303\255a con un ritmo m\303\241s animado, manteniendo la armon\303\255a" };
static const char *const IA_MENU[IA_N] = {
    "Componer una melod\303\255a nueva\342\200\246", "Componer un vals para piano\342\200\246", "Continuar la partitura (ocho compases m\303\241s)",
    "A\303\261adir un acompa\303\261amiento de piano", "Poner el cifrado de los acordes", "A\303\261adir una segunda voz", "Hacer una variaci\303\263n m\303\241s animada" };
static const char *const FIG_N[7] = { "Redonda", "Blanca", "Negra", "Corchea", "Semicorchea", "Fusa", "Semifusa" };
static const char *const DIN_N[9] = { "", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" };
static const uint8_t COMPASES[10][2] = { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 2, 2 }, { 3, 8 }, { 6, 8 }, { 9, 8 }, { 12, 8 }, { 5, 4 }, { 7, 8 } };
static const char *const ARM_N[15] = { "Do\342\231\255 mayor / La\342\231\255 menor (7 \342\231\255)", "Sol\342\231\255 mayor / Mi\342\231\255 menor (6 \342\231\255)", "Re\342\231\255 mayor / Si\342\231\255 menor (5 \342\231\255)",
    "La\342\231\255 mayor / Fa menor (4 \342\231\255)", "Mi\342\231\255 mayor / Do menor (3 \342\231\255)", "Si\342\231\255 mayor / Sol menor (2 \342\231\255)", "Fa mayor / Re menor (1 \342\231\255)", "Do mayor / La menor",
    "Sol mayor / Mi menor (1 \342\231\257)", "Re mayor / Si menor (2 \342\231\257)", "La mayor / Fa\342\231\257 menor (3 \342\231\257)", "Mi mayor / Do\342\231\257 menor (4 \342\231\257)", "Si mayor / Sol\342\231\257 menor (5 \342\231\257)",
    "Fa\342\231\257 mayor / Re\342\231\257 menor (6 \342\231\257)", "Do\342\231\257 mayor / La\342\231\257 menor (7 \342\231\257)" };
static const int8_t TRANSP[8] = { 1, -1, 2, -2, 5, -5, 12, -12 };
static const char *const TRANSP_N[8] = { "Subir un semitono", "Bajar un semitono", "Subir un tono", "Bajar un tono", "Subir una cuarta", "Bajar una cuarta", "Subir una octava", "Bajar una octava" };
static const uint8_t INSTR[24] = { 0, 4, 19, 52, 40, 41, 42, 43, 46, 48, 73, 71, 68, 70, 65, 66, 56, 60, 57, 58, 24, 26, 33, 128 };

#define MI_MAX 48
struct mitem { char t[80]; int a, marca; };
static struct mitem g_mi[MI_MAX]; static int g_nmi;
static int g_menu = -1, g_menu_x, g_menu_hover = -1;
#define NMENUS 9
static const char *const MENUS[NMENUS] = { "Archivo", "Editar", "Notas", "Comp\303\241s", "Armadura", "Partitura", "Pentagramas", "Reproducir", "IA" };
static void mi(const char *t, int a, int marca) { if (g_nmi < MI_MAX) { s_cpy(g_mi[g_nmi].t, t, 80); g_mi[g_nmi].a = a; g_mi[g_nmi].marca = marca; g_nmi++; } }
static void llena_menu(int k)
{
    g_nmi = 0;
    struct pt_fig *f = sel(); int mm = g_sm >= 0 ? g_sm : g_m; const struct pt_compas *c = g_hay ? &g_P.c[mm < (int)g_P.nc ? mm : 0] : 0;
    char t[80];
    switch (k) {
    case 0:
        mi("Nueva: piano", A_NV_PIANO, 0); mi("Nueva: voz y piano", A_NV_VOZ, 0); mi("Nueva: guitarra con tablatura", A_NV_GUIT, 0);
        mi("Nueva: cuarteto de cuerda", A_NV_CUART, 0); mi("Nueva: grupo de rock (guitarra, bajo y bater\303\255a)", A_NV_ROCK, 0); mi("Nueva: coro (soprano, contralto, tenor y bajo)", A_NV_CORO, 0);
        mi("Nueva: un instrumento (el del pentagrama elegido)", A_NV_SOLO, 0); mi("-", 0, 0);
        mi("Abrir\342\200\246  (Ctrl+O)  .spt, MIDI o MusicXML", A_ABRIR, 0); mi("Guardar  (Ctrl+S)", A_GUARDAR, 0); mi("Guardar como\342\200\246", A_GUARDAR_COMO, 0); mi("-", 0, 0);
        mi("Exportar MIDI (.mid)", A_EXP_MIDI, 0); mi("Exportar MusicXML (MuseScore, Finale, Sibelius)", A_EXP_XML, 0); mi("Exportar ABC (.abc, texto)", A_EXP_ABC, 0); mi("Exportar la parte del pentagrama elegido", A_EXP_PARTE, 0);
        break;
    case 1:
        mi("Deshacer  (Ctrl+Z)", A_DESHACER, 0); mi("Rehacer  (Ctrl+Y)", A_REHACER, 0); mi("-", 0, 0);
        mi("Borrar la figura  (Supr)", A_BORRAR, 0); mi("Subir un semitono  (\342\206\221)", A_SUBE, 0); mi("Bajar un semitono  (\342\206\223)", A_BAJA, 0);
        mi("Subir una octava  (Ctrl+\342\206\221)", A_SUBE8, 0); mi("Bajar una octava  (Ctrl+\342\206\223)", A_BAJA8, 0); mi("-", 0, 0);
        mi("Insertar un comp\303\241s aqu\303\255", A_INS_COMPAS, 0); mi("Quitar este comp\303\241s", A_BORRA_COMPAS, 0); mi("A\303\261adir compases al final\342\200\246", A_ANADE_COMPASES, 0);
        break;
    case 2:
        mi("Modo escritura  (N)", A_ESCRITURA, g_escr);
        for (int i = 0; i < 7; i++) { s_cpy(t, FIG_N[i], 80); s_cat(t, "  (", 80); s_num(t, 7 - i, 80); s_cat(t, ")", 80); mi(t, A_FIG0 + i, g_fig == i); }
        mi("Puntillo  (.)", A_PUNTO, g_pun); mi("Tresillo  (3 en el tiempo de 2)", A_TRES, g_tres); mi("Silencio  (0)", A_SILENCIO, 0); mi("-", 0, 0);
        mi("Sostenido  (+)", A_SOST, 0); mi("Bemol  (-)", A_BEMOL, 0); mi("Becuadro  (=)", A_BECUADRO, 0); mi("Ligadura con una nota igual  (T)", A_LIGA, 0);
        mi("Staccato", A_STACC, f && (f->art & PT_ART_STACCATO)); mi("Acento", A_ACENTO, f && (f->art & PT_ART_ACENTO)); mi("Tenuto", A_TENUTO, f && (f->art & PT_ART_TENUTO)); mi("Calder\303\263n", A_CALDERON, f && (f->art & PT_ART_CALDERON)); mi("-", 0, 0);
        mi("Cifrado de acorde encima\342\200\246  (K)", A_CIFRA, 0); mi("Letra de la canci\303\263n\342\200\246  (L)", A_LETRA, 0);
        for (int d = 1; d < 9; d++) { s_cpy(t, "Din\303\241mica ", 80); s_cat(t, DIN_N[d], 80); mi(t, A_DIN0 + d, f && f->din == d); }
        break;
    case 3:
        for (int i = 0; i < 10; i++) { t[0] = 0; s_num(t, COMPASES[i][0], 80); s_cat(t, "/", 80); s_num(t, COMPASES[i][1], 80); s_cat(t, "  desde este comp\303\241s", 80); mi(t, A_COMPAS0 + i, c && c->num == COMPASES[i][0] && c->den == COMPASES[i][1]); }
        mi("Otro\342\200\246", A_COMPAS_OTRO, 0); mi("-", 0, 0);
        mi("Repetici\303\263n: empieza aqu\303\255", A_REP_INI, c && c->rep_ini); mi("Repetici\303\263n: vuelve al acabar este comp\303\241s", A_REP_FIN, c && c->rep_fin >= 2); mi("Doble barra al final", A_DOBLE, c && c->doble);
        break;
    case 4:
        for (int i = 0; i < 15; i++) mi(ARM_N[i], A_ARM0 + i, c && c->arm == i - 7);
        break;
    case 5:
        mi("T\303\255tulo\342\200\246", A_TITULO, 0); mi("Autor\342\200\246", A_AUTOR, 0); mi("Tempo\342\200\246 (negras por minuto, desde aqu\303\255)", A_TEMPO, 0); mi("-", 0, 0);
        for (int i = 0; i < 8; i++) mi(TRANSP_N[i], A_TRANSP0 + i, 0);
        mi("-", 0, 0); mi("Compases por sistema: los que quepan", A_CPS0, g_hay && !g_P.cps);
        for (int i = 1; i <= 8; i++) { s_cpy(t, "Compases por sistema: ", 80); s_num(t, i, 80); mi(t, A_CPS0 + i, g_hay && g_P.cps == i); }
        break;
    case 6:
        mi("Ver la partitura completa", A_VER_TODO, g_solo < 0);
        if (g_hay) for (int s = 0; s < g_P.np; s++) { s_cpy(t, "Ver solo la parte: ", 80); s_cat(t, g_P.p[s].nombre[0] ? g_P.p[s].nombre : pt_instrumento(g_P.p[s].perc ? 128 : g_P.p[s].programa), 80); mi(t, A_VER0 + s, g_solo == s); }
        mi("-", 0, 0); mi("Nombre del pentagrama elegido\342\200\246", A_NOMBRE, 0); mi("Tablatura de guitarra bajo el pentagrama elegido", A_TAB, g_hay && g_P.p[g_s].tab); mi("Quitar el pentagrama elegido", A_QUITA_PENTA, 0);
        mi("-", 0, 0);
        for (int i = 0; i < 24; i++) { s_cpy(t, "A\303\261adir: ", 80); s_cat(t, pt_instrumento(INSTR[i]), 80); mi(t, A_ADD0 + i, 0); }
        break;
    case 7:
        mi(g_modo == 1 ? "Parar  (Espacio)" : "Reproducir desde aqu\303\255  (Espacio)", g_modo == 1 ? A_PARAR : A_TOCAR, 0); mi("Reproducir desde el principio", A_TOCAR_INI, 0);
        mi(g_modo == 2 ? "Parar la grabaci\303\263n" : "Grabar en tiempo real en el pentagrama elegido  (R)", A_GRABAR, g_modo == 2);
        mi("Metr\303\263nomo al reproducir", A_METRO, g_metro_rep); mi("-", 0, 0);
        mi("Al grabar, ajustar a corcheas", A_CUANT0, g_cuant == PT_FIG_CORCHEA); mi("Al grabar, ajustar a semicorcheas", A_CUANT0 + 1, g_cuant == PT_FIG_SEMICORCHEA); mi("Al grabar, ajustar a fusas", A_CUANT0 + 2, g_cuant == PT_FIG_FUSA);
        mi("-", 0, 0);
        for (int i = 0; i < 24 && g_hay; i++) { s_cpy(t, "Instrumento del pentagrama: ", 80); s_cat(t, pt_instrumento(INSTR[i]), 80); mi(t, A_INSTR0 + i, (INSTR[i] == 128 ? g_P.p[g_s].perc : !g_P.p[g_s].perc && g_P.p[g_s].programa == INSTR[i])); }
        break;
    case 8:                                                               /* SOMA_463_PARTITURA_IA */
        mi(partitura_ia_estado() == PT_IA_PENSANDO ? "La IA est\303\241 componiendo\342\200\246" : "Pedir a la IA\342\200\246  (I)", partitura_ia_estado() == PT_IA_PENSANDO ? 0 : A_IA, 0);
        mi("-", 0, 0);
        for (int i = 0; i < IA_N; i++) mi(IA_MENU[i], A_IA0 + i, 0);
        break;
    default: break;
    }
}
static void accion(int a)
{
    if (a == A_IA) { abre_barra(BA_IA); return; }                                       /* SOMA_463_PARTITURA_IA */
    if (a >= A_IA0 && a < A_IA0 + IA_N) { if (a - A_IA0 < 2) { abre_barra(BA_IA); tf_set(&g_tb, IA_PET[a - A_IA0]); tf_select_all(&g_tb); } else ia_lanza(IA_PET[a - A_IA0]); return; }
    if (a >= A_NV_PIANO && a <= A_NV_SOLO) { nueva(a - A_NV_PIANO, g_hay ? (g_P.p[g_s].perc ? 128 : g_P.p[g_s].programa) : 0); avisa("Partitura nueva: escribe con las letras A-G (o con clic) y las figuras con 1-7."); return; }
    if (!g_hay) return;
    char r[200];
    if (a >= A_FIG0 && a < A_FIG0 + 7) { g_fig = a - A_FIG0; if (!g_escr && sel()) cambia_figura(g_fig, g_pun, g_tres); g_ver++; return; }
    if (a > A_DIN0 && a < A_DIN0 + 9) { dinamica(a - A_DIN0); return; }
    if (a >= A_COMPAS0 && a < A_COMPAS0 + 10) { apunta(); if (pt_pon_compas(&g_P, g_sm >= 0 ? g_sm : g_m, COMPASES[a - A_COMPAS0][0], COMPASES[a - A_COMPAS0][1]) < 0) error("No se pudo cambiar el comp\303\241s."); ajusta_cursor(); cambio(); return; }
    if (a >= A_ARM0 && a < A_ARM0 + 15) { apunta(); pt_pon_armadura(&g_P, g_sm >= 0 ? g_sm : g_m, a - A_ARM0 - 7); cambio(); return; }
    if (a >= A_TRANSP0 && a < A_TRANSP0 + 8) { apunta(); if (pt_transporta(&g_P, TRANSP[a - A_TRANSP0]) < 0) error("No se puede: alguna nota se sale del registro."); else avisa("Partitura transportada."); cambio(); return; }
    if (a >= A_CPS0 && a <= A_CPS0 + 8) { apunta(); g_P.cps = (uint8_t)(a - A_CPS0); cambio(); return; }
    if (a >= A_ADD0 && a < A_ADD0 + 24) { apunta(); int s = pt_anade_penta(&g_P, INSTR[a - A_ADD0]); if (s < 0) error("Ya hay 8 pentagramas."); else { g_s = s; g_up[s] = 6; g_uo[s] = g_P.p[s].clave == PT_FA ? 2 : 4; } cambio(); return; }
    if (a >= A_INSTR0 && a < A_INSTR0 + 24) {
        int p = INSTR[a - A_INSTR0]; apunta(); struct pt_penta *q = &g_P.p[g_s];
        q->perc = p == 128; q->programa = (uint8_t)(p == 128 ? 0 : p); q->clave = (uint8_t)pt_programa_clave(p); q->nombre[0] = 0; cambio(); return;
    }
    if (a >= A_VER0 && a < A_VER0 + PT_MAXP) { g_solo = a - A_VER0; g_s = g_solo; g_mod++; g_ver++; return; }
    if (a >= A_CUANT0 && a < A_CUANT0 + 3) { g_cuant = PT_FIG_CORCHEA + (a - A_CUANT0); g_ver++; return; }
    int mm = g_sm >= 0 ? g_sm : g_m;
    switch (a) {
    case A_ABRIR: abre_barra(BA_ABRIR); break;
    case A_GUARDAR: if (g_ruta[0]) { if (guarda_en(g_ruta) == 0) g_cambiada = 0; } else abre_barra(BA_GUARDAR); break;
    case A_GUARDAR_COMO: abre_barra(BA_GUARDAR); break;
    case A_EXP_MIDI: sel_abre_pt(1, ".mid"); break;                     /* SOMA_926_SELECTOR */
    case A_EXP_XML: sel_abre_pt(1, ".musicxml"); break;
    case A_EXP_ABC: sel_abre_pt(1, ".abc"); break;
    case A_EXP_PARTE: {
        struct pt_part Q; if (pt_extrae(&Q, &g_P, g_s)) { error("No se pudo extraer la parte."); break; }
        char suf[48] = " ("; const char *nm = g_P.p[g_s].nombre[0] ? g_P.p[g_s].nombre : pt_instrumento(g_P.p[g_s].perc ? 128 : g_P.p[g_s].programa);   /* SOMA_483_HZ_DATOS: «Titulo (Violin).spt» */
        int j = 2; for (int i = 0; nm[i] && j < 40; i++) suf[j++] = nm[i] == '/' || nm[i] == ':' ? ' ' : nm[i]; suf[j++] = ')'; suf[j] = 0; s_cat(suf, ".spt", sizeof suf);
        ruta_por_defecto(r, sizeof r, suf);
        struct pt_part T = g_P; g_P = Q; (void)guarda_en(r);
        g_P = T; pt_libera(&Q);
        break; }
    case A_DESHACER: deshace(0); break;
    case A_REHACER: deshace(1); break;
    case A_BORRAR: borra(); break;
    case A_SUBE: altura(1); break;
    case A_BAJA: altura(-1); break;
    case A_SUBE8: altura(12); break;
    case A_BAJA8: altura(-12); break;
    case A_INS_COMPAS: apunta(); pt_inserta_compases(&g_P, mm, 1); g_sm = -1; cambio(); break;
    case A_BORRA_COMPAS: if (g_P.nc < 2) { error("La partitura necesita al menos un comp\303\241s."); break; } apunta(); pt_borra_compases(&g_P, mm, 1); g_sm = -1; ajusta_cursor(); cambio(); break;
    case A_ANADE_COMPASES: abre_barra(BA_COMPASES); break;
    case A_PUNTO: g_pun = g_pun ? 0 : 1; if (!g_escr && sel()) cambia_figura(sel()->fig, g_pun, sel()->tres); g_ver++; break;
    case A_TRES: g_tres = !g_tres; if (!g_escr && sel()) cambia_figura(sel()->fig, sel()->puntos, g_tres); g_ver++; break;
    case A_SILENCIO: if (g_escr) silencio(); else borra(); break;
    case A_SOST: alteracion(1); break;
    case A_BEMOL: alteracion(-1); break;
    case A_BECUADRO: alteracion(0); break;
    case A_LIGA: liga(); break;
    case A_STACC: art(PT_ART_STACCATO); break;
    case A_ACENTO: art(PT_ART_ACENTO); break;
    case A_TENUTO: art(PT_ART_TENUTO); break;
    case A_CALDERON: art(PT_ART_CALDERON); break;
    case A_CIFRA: if (sel()) abre_barra(BA_CIFRA); else error("Elige antes una nota."); break;
    case A_LETRA: if (sel()) abre_barra(BA_LETRA); else error("Elige antes una nota."); break;
    case A_ESCRITURA: g_escr = !g_escr; avisa(g_escr ? "Modo escritura: clic en el pentagrama o letras A-G para poner notas." : "Modo selecci\303\263n: clic en una nota para elegirla."); break;
    case A_COMPAS_OTRO: abre_barra(BA_COMPAS_LIBRE); break;
    case A_REP_INI: apunta(); g_P.c[mm].rep_ini = !g_P.c[mm].rep_ini; cambio(); break;
    case A_REP_FIN: apunta(); g_P.c[mm].rep_fin = g_P.c[mm].rep_fin >= 2 ? 0 : 2; cambio(); break;
    case A_DOBLE: apunta(); g_P.c[mm].doble = !g_P.c[mm].doble; cambio(); break;
    case A_TITULO: abre_barra(BA_TITULO); break;
    case A_AUTOR: abre_barra(BA_AUTOR); break;
    case A_TEMPO: abre_barra(BA_TEMPO); break;
    case A_NOMBRE: abre_barra(BA_NOMBRE); break;
    case A_TAB: apunta(); g_P.p[g_s].tab = !g_P.p[g_s].tab; cambio(); break;
    case A_QUITA_PENTA: if (g_P.np < 2) { error("Es el \303\272nico pentagrama."); break; } apunta(); pt_quita_penta(&g_P, g_s); g_sm = -1; g_solo = -1; ajusta_cursor(); cambio(); break;
    case A_TOCAR: reproduce(0); break;
    case A_TOCAR_INI: if (g_modo) para(); reproduce(1); break;
    case A_PARAR: para(); break;
    case A_GRABAR: graba(); break;
    case A_METRO: g_metro_rep = !g_metro_rep; g_ver++; break;
    case A_VER_TODO: g_solo = -1; g_mod++; g_ver++; break;
    case A_ZOOM_MAS: if (g_sp < 20) { g_sp += 2; g_mod++; g_ver++; } break;
    case A_ZOOM_MENOS: if (g_sp > 6) { g_sp -= 2; g_mod++; g_ver++; } break;
    case A_AYUDA: avisa("Teclas: A-G nota, Mayus+A-G acorde, 1-7 figura, . puntillo, 0 silencio, flechas mover/altura, T ligadura, Supr borrar, Espacio tocar, R grabar, I pedir a la IA, Ctrl+Z deshacer."); break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ SOMA_463_PARTITURA_IA */
static int hay_notas(void)
{
    if (!g_hay) return 0;
    for (uint32_t m = 0; m < g_P.nc; m++) for (int s = 0; s < g_P.np; s++) for (int i = 0; i < g_P.c[m].ne[s]; i++) if (g_P.c[m].f[s][i].nn) return 1;
    return 0;
}
static int habla_de_la_actual(const char *p)                              /* "continua", "anade un bajo", "armonizala"...: un cambio */
{
    static const char *const W[] = { "contin", "a\303\261ad", "anad", "armoniz", "cambia", "modific", "varia", "esta ", "la partitura", "la melod", "acompa",
        "segunda voz", "cifrado", "transp", "ritmo", "arregl", "orquest", "reescrib", "mejora", "alarga", "acorta", "quita", "otra voz", "el bajo", "un bajo", 0 };
    for (int i = 0; W[i]; i++) { int n = s_len(W[i]); for (const char *q = p; *q; q++) { int k = 0; while (k < n && q[k] && (q[k] | (q[k] >= 'A' && q[k] <= 'Z' ? 32 : 0)) == W[i][k]) k++; if (k == n) return 1; } }
    return 0;
}
static void ia_lanza(const char *pet)
{
    if (partitura_ia_estado() == PT_IA_PENSANDO) { error("La IA ya est\303\241 componiendo: espera a que acabe."); return; }
    char *abc = 0;
    g_ia_ctx = hay_notas() && habla_de_la_actual(pet);
    if (g_ia_ctx) {
        uint32_t nf = 0; for (uint32_t i = 0; i < g_P.nc; i++) for (int s = 0; s < g_P.np; s++) nf += g_P.c[i].ne[s];
        uint32_t cap = 4096 + nf * 64u; abc = (char *)kmalloc(cap);
        if (abc && pt_a_abc(&g_P, abc, cap) < 0) { kfree(abc); abc = 0; }
    }
    int r = partitura_ia_pide(pet, abc);
    if (abc) kfree(abc);
    if (r) { error("No se pudo pedir a la IA (sin memoria)."); return; }
    avisa(g_ia_ctx ? "La IA est\303\241 cambiando la partitura\342\200\246" : "La IA est\303\241 componiendo\342\200\246");
}
static int ia_tick(void)                                                  /* 1 si hay que repintar */
{
    int e = partitura_ia_estado();
    if (e == PT_IA_PENSANDO) {
        static uint32_t ult = 0xFFFFFFFFu, paso; uint32_t sg = partitura_ia_segundos(), p = (uint32_t)timer_get_uptime_ms() / 120u;
        int r = 0; if (p != paso) { paso = p; g_ver++; r = 1; }           /* las notas del pie se mueven */
        if (sg != ult) {
            ult = sg; char m[160]; s_cpy(m, "La IA est\303\241 ", sizeof m); s_cat(m, partitura_ia_fase(), sizeof m); s_cat(m, "\342\200\246  \302\267  ", sizeof m);
            s_num(m, (int)sg, sizeof m); s_cat(m, " s", sizeof m); avisa(m); return 1;
        }
        return r;
    }
    if (e != PT_IA_LISTA && e != PT_IA_FALLO) return 0;
    struct pt_part Q; char t[600];
    if (partitura_ia_toma(&Q, t, sizeof t)) { error(t[0] ? t : "La IA no ha podido."); return 1; }
    para();
    if (g_hay) { apunta(); pt_libera(&g_P); }
    g_P = Q; g_hay = 1;
    if (!g_ia_ctx) g_ruta[0] = 0;                                         /* una obra nueva: se guarda aparte */
    g_m = 0; g_t = 0; g_s = 0; g_sm = -1; g_scroll = 0; g_solo = -1;
    for (int s = 0; s < PT_MAXP; s++) { g_up[s] = 6; g_uo[s] = g_P.p[s < g_P.np ? s : 0].clave == PT_FA ? 2 : 4; }
    cambio();
    char m[700]; s_cpy(m, "IA: ", sizeof m); s_cat(m, t, sizeof m); s_cat(m, "  Espacio para o\303\255rla; Ctrl+Z la deshace.", sizeof m);
    avisa(m);
    return 1;
}

#include "partitura_dibujo.inc"

/* ------------------------------------------------------------------------------------------------ la ventana */
void partitura_gui_init(void)
{
    if (g_ini) return;
    g_ini = 1;
    if (!g_hay) nueva(NV_PIANO, 0);
}
static uint32_t sel_ver930(void);   /* SOMA_930_GRABADORA: el cuadro de abrir/guardar cuenta en la version */
uint32_t partitura_gui_version(void) { return sel_ver930() + g_ver; }
int partitura_gui_ocupada(void) { return g_modo != 0; }
void partitura_gui_cierra(void) { para(); }
void partitura_gui_abre(const char *ruta) { partitura_gui_init(); if (ruta && ruta[0]) (void)abre_archivo(ruta); }
int partitura_gui_tick(void)
{
    if (g_rec_hecho) { fin_grabacion(); return 1; }
    static int modo_ant; static uint32_t pos_ant;
    int r = 0;
    if (g_modo != modo_ant) { modo_ant = g_modo; g_ver++; r = 1; if (!g_modo) avisa("Parado."); }
    if (g_modo) {
        uint32_t p = g_pos_ms;
        if (p / 40 != pos_ant / 40) { pos_ant = p; g_ver++; r = 1; sigue_reproduccion(); }
    }
    return ia_tick() | r;                                                 /* SOMA_463_PARTITURA_IA (su aviso, el ultimo) */
}
int partitura_gui_clip_op(int op)
{
    if (g_barra) { int r = tf_clip(&g_tb, op); g_ver++; return r; }
    return 0;
}
int partitura_gui_key(char ch)
{
    int c = (uint8_t)ch, md = keyboard_last_mods(), ctrl = (md & 1) || keyboard_ctrl_held(), shift = (md & 2) || keyboard_shift_held();
    partitura_gui_init(); g_ver++;
    if (selector_activo(&g_sel)) return sel_fin_pt(selector_tecla(&g_sel, ch));   /* SOMA_926_SELECTOR */
    if (g_modo == 2) { if (c == ' ' || c == 27 || c == 13 || c == 10) para(); return 1; }   /* grabando: las teclas son el piano */
    if (g_menu >= 0) {
        if (c == 27) { g_menu = -1; return 1; }
        if (c == 2 || c == 6) { g_menu = (g_menu + (c == 6 ? 1 : NMENUS - 1)) % NMENUS; llena_menu(g_menu); g_menu_hover = -1; return 1; }
        if (c == 16 || c == 14) { int h = g_menu_hover; for (int k = 0; k < g_nmi; k++) { h = (h + (c == 14 ? 1 : g_nmi - 1) + g_nmi) % g_nmi; if (g_mi[h].a) break; } g_menu_hover = h; return 1; }
        if ((c == 13 || c == 10) && g_menu_hover >= 0 && g_menu_hover < g_nmi) { int a = g_mi[g_menu_hover].a; g_menu = -1; accion(a); return 1; }
        g_menu = -1;
    }
    if (g_barra) {
        if (c == 27) { cierra_barra(); return 1; }
        int r = tf_key(&g_tb, ch, ctrl, shift);
        if (r == TF_ENTER) barra_ok();
        else if (g_barra == BA_ABRIR) { g_nsug = 0; lista(); }
        return 1;
    }
    if (c == 27) { if (g_modo) { para(); return 1; } if (g_sm >= 0) { g_sm = -1; return 1; } return 0; }
    if (ctrl) {
        switch (c) {
        case 26: deshace(shift); return 1;
        case 25: deshace(1); return 1;
        case 19: accion(A_GUARDAR); return 1;
        case 15: accion(A_ABRIR); return 1;
        case 16: accion(A_SUBE8); return 1;                               /* Ctrl+flechas (comparten codigo con Ctrl+P/N/B/F) */
        case 14: accion(A_BAJA8); return 1;
        case 2: mueve(-1, 1); return 1;
        case 6: mueve(1, 1); return 1;
        case '+': case '=': accion(A_ZOOM_MAS); return 1;
        case '-': accion(A_ZOOM_MENOS); return 1;
        default: return 1;
        }
    }
    if (c >= 'a' && c <= 'g') { nota_letra((c - 'a' + 5) % 7, 0); asegura_visible(); return 1; }
    if (c >= 'A' && c <= 'G') { nota_letra((c - 'A' + 5) % 7, 1); return 1; }
    if (c >= '1' && c <= '7') { accion(A_FIG0 + ('7' - c)); return 1; }
    switch (c) {
    case '.': accion(A_PUNTO); return 1;
    case '0': silencio(); asegura_visible(); return 1;
    case '+': accion(A_SOST); return 1;
    case '-': accion(A_BEMOL); return 1;
    case '=': accion(A_BECUADRO); return 1;
    case 't': case 'T': liga(); asegura_visible(); return 1;
    case 'n': case 'N': accion(A_ESCRITURA); return 1;
    case 'r': case 'R': graba(); return 1;
    case 'k': case 'K': accion(A_CIFRA); return 1;
    case 'l': case 'L': accion(A_LETRA); return 1;
    case 'h': case 'H': accion(A_AYUDA); return 1;
    case 'i': case 'I': accion(A_IA); return 1;                           /* SOMA_463_PARTITURA_IA */
    case ' ': if (g_modo) para(); else reproduce(0); return 1;
    case 16: accion(A_SUBE); return 1;
    case 14: accion(A_BAJA); return 1;
    case 2: mueve(-1, 0); asegura_visible(); return 1;
    case 6: mueve(1, 0); asegura_visible(); return 1;
    case 4: case 127: accion(A_BORRAR); return 1;
    case 8: if (g_sm >= 0) { borra(); mueve(-1, 0); } return 1;
    case 9: if (g_hay) { int n = g_P.np; do { g_s = (g_s + (shift ? n - 1 : 1)) % n; } while (g_solo >= 0 && g_s != g_solo); g_sm = -1; g_t = 0; } return 1;
    case 1: g_m = 0; g_t = 0; g_sm = -1; g_scroll = 0; return 1;
    case 5: if (g_hay) { g_m = (int)g_P.nc - 1; g_t = 0; g_sm = -1; asegura_visible(); } return 1;
    default: return 1;
    }
}
int partitura_cmd(const char *args, char *out, uint32_t max)
{
    partitura_gui_init();
    args = salta(args ? args : "");
    out[0] = 0;
    char t[320];
    if (pref(args, "ia ")) {                                              /* SOMA_463_PARTITURA_IA: partitura ia <peticion> */
        const char *pet = salta(args + 3);
        if (!*pet) { s_cpy(out, "Uso: partitura ia <lo que quieres que componga>\n", (int)max); return 0; }
        char *abc = 0; int ctx = hay_notas() && habla_de_la_actual(pet);
        if (ctx) { uint32_t cap = 4096; for (uint32_t i = 0; i < g_P.nc; i++) for (int s = 0; s < g_P.np; s++) cap += g_P.c[i].ne[s] * 64u; abc = (char *)kmalloc(cap); if (abc && pt_a_abc(&g_P, abc, cap) < 0) { kfree(abc); abc = 0; } }
        struct pt_part Q; char tt[600];
        int r = pt_ia_compone(pet, abc, &Q, tt, sizeof tt);
        if (abc) kfree(abc);
        if (r) { s_cpy(out, tt, (int)max); s_cat(out, "\n", (int)max); return 0; }
        para(); if (g_hay) { apunta(); pt_libera(&g_P); }
        g_P = Q; g_hay = 1; if (!ctx) g_ruta[0] = 0;
        g_m = 0; g_t = 0; g_s = 0; g_sm = -1; g_scroll = 0; g_solo = -1;
        cambio();
        s_cpy(out, tt, (int)max); s_cat(out, "\n", (int)max); avisa(tt);
        return 1;
    }
    if (pref(args, "toca")) { reproduce(0); s_cpy(out, g_modo ? "Reproduciendo.\n" : "No se pudo reproducir.\n", (int)max); return 1; }
    if (pref(args, "para")) { para(); s_cpy(out, "Parado.\n", (int)max); return 1; }
    if (pref(args, "abre ")) { int r = abre_archivo(salta(args + 5)); s_cpy(out, g_msg, (int)max); s_cat(out, "\n", (int)max); return r == 0; }
    if (pref(args, "guarda ")) { int r = guarda_en(salta(args + 7)); s_cpy(out, g_msg, (int)max); s_cat(out, "\n", (int)max); return r == 0; }
    if (pref(args, "transporta ")) { int n = 0; if (!a_num(args + 11, &n) || n < -24 || n > 24) { s_cpy(out, "Uso: partitura transporta <semitonos>\n", (int)max); return 0; } apunta(); int r = pt_transporta(&g_P, n); cambio(); s_cpy(out, r < 0 ? "No se puede: alguna nota se sale del registro.\n" : "Transportada.\n", (int)max); return r == 0; }
    if (pref(args, "nueva")) {
        const char *q = salta(args + 5); int tipo = pref(q, "voz") ? NV_VOZ : pref(q, "guitarra") ? NV_GUITARRA : pref(q, "cuarteto") ? NV_CUARTETO : pref(q, "rock") ? NV_ROCK : pref(q, "coro") ? NV_CORO : NV_PIANO;
        nueva(tipo, 0); s_cpy(out, "Partitura nueva.\n", (int)max); return 1;
    }
    /* sin argumentos (o info): lo que hay */
    s_cpy(t, "Partitura: ", sizeof t); s_cat(t, g_P.titulo[0] ? g_P.titulo : "(sin t\303\255tulo)", sizeof t);
    if (g_P.autor[0]) { s_cat(t, " \342\200\224 ", sizeof t); s_cat(t, g_P.autor, sizeof t); }
    s_cat(t, "\n  ", sizeof t); s_num(t, (int)g_P.nc, sizeof t); s_cat(t, " compases, ", sizeof t); s_num(t, g_P.np, sizeof t); s_cat(t, " pentagramas:", sizeof t);
    for (int s = 0; s < g_P.np; s++) { s_cat(t, s ? ", " : " ", sizeof t); s_cat(t, g_P.p[s].nombre[0] ? g_P.p[s].nombre : pt_instrumento(g_P.p[s].perc ? 128 : g_P.p[s].programa), sizeof t); }
    s_cat(t, "\n  ", sizeof t); s_cat(t, g_ruta[0] ? g_ruta : "(sin guardar)", sizeof t); s_cat(t, g_modo == 1 ? "  \342\200\224 reproduciendo\n" : g_modo == 2 ? "  \342\200\224 grabando\n" : "\n", sizeof t);
    s_cat(t, "Uso: partitura [nueva piano|voz|guitarra|cuarteto|rock|coro] | abre <ruta> | guarda <ruta.spt|.mid|.musicxml|.abc> | toca | para | transporta <semitonos> | ia <petici\303\263n>\n", sizeof t);
    s_cpy(out, t, (int)max);
    return 1;
}
/* SOMA_953_A_SALVO */
int partitura_gui_cambiada(void) { return g_hay && g_cambiada; }
const char *partitura_gui_ruta(void) { return g_ruta; }
int partitura_gui_salva(const char *ruta)
{
    if (guarda_en(ruta) != 0) return -1;
    if (ruta != g_ruta) s_cpy(g_ruta, ruta, sizeof g_ruta);
    g_cambiada = 0; return 0;
}
