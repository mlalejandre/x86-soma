/* SOMA_456_INDICE: el indice en la ventana del procesador de textos, pintada en el anfitrion: el boton Indice lo pone en el cursor
 * con las paginas de los titulos (tambien tras los saltos de pagina), Ctrl+clic en una linea lleva al titulo, el boton derecho lo
 * actualiza en su sitio (y Ctrl+Z lo deshace), el PDF sale con las paginas al dia sin tocar el documento, la orden `textos indice`,
 * el menu de estilos sin los del indice, un titulo que ha cambiado e Intro al final de una linea.
 *   ./build/tests/test_docgui_456 [CARPETA]   (con carpeta: guarda capturas PNG) */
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
int medios_n(void) { return 0; }
struct medio_info;
int medios_info(int i, struct medio_info *o) { (void)i; (void)o; return -1; }
/* archivos en memoria */
#define NF 32
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *n) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, n)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { if (nf == NF) return -1; i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
int vfs_size(const char *name) { int i = busca_f(name); return i < 0 ? -1 : (int)F[i].n; }
int vfs_format_list_ext(int all, const char *dir, char *out, uint32_t max)
{
    (void)all; uint32_t p = 0; out[0] = 0; size_t dl = strlen(dir);
    for (int i = 0; i < nf; i++) if (!strncmp(F[i].nom, dir, dl) && F[i].nom[dl] == '/') { p += (uint32_t)snprintf(out + p, max - p, "%s%s", p ? ", " : "", F[i].nom); if (p >= max) break; }
    return (int)p;
}
struct bigfs; struct bigfs_stat;
struct bigfs *bigfs_sys(int *e) { *e = -1; return 0; }
int bigfs_lookup(struct bigfs *fs, const char *r, uint32_t *ino) { (void)fs; (void)r; (void)ino; return -1; }
int bigfs_stat(struct bigfs *fs, uint32_t ino, struct bigfs_stat *st) { (void)fs; (void)ino; (void)st; return -1; }
int64_t bigfs_read(struct bigfs *fs, uint32_t ino, uint64_t off, void *b, uint32_t n) { (void)fs; (void)ino; (void)off; (void)b; (void)n; return -1; }
int acceso_carpeta(int tipo, char *out, uint32_t cap) { (void)tipo; snprintf(out, cap, "/usuario/Documentos"); return 0; }
/* la IA, simulada */
static char g_ia_o[2000], g_ia_t[70000], g_ia_r[8000]; static int g_ia_s, g_ia_est, g_ia_resp; static uint32_t g_ia_v = 1;
int doc_ia_pide(const char *orden, const char *texto, int es_sel, const char *ctx) { (void)ctx; snprintf(g_ia_o, sizeof g_ia_o, "%s", orden); snprintf(g_ia_t, sizeof g_ia_t, "%s", texto); g_ia_s = es_sel; g_ia_est = 1; g_ia_v++; return 0; }
int doc_ia_estado(void) { return g_ia_est; }
const char *doc_ia_texto(void) { return g_ia_est >= 2 ? g_ia_r : ""; }
int doc_ia_es_respuesta(void) { return g_ia_est == 2 && g_ia_resp; }
void doc_ia_olvida(void) { if (g_ia_est != 1) { g_ia_est = 0; g_ia_v++; } }
uint32_t doc_ia_version(void) { return g_ia_v; }
/* framebuffer: lo que no trae fbhost.c */
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
static uint32_t *s_fb; static int s_w, s_h;
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h) { s_fb = g_fb; s_w = g_fbw; s_h = g_fbh; g_fb = buf; g_fbw = (int)w; g_fbh = (int)h; fb_reset_clip(); }
void fb_target_end(void) { g_fb = s_fb; g_fbw = s_w; g_fbh = s_h; fb_reset_clip(); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t blur, int32_t off_y, uint32_t argb) { (void)r; fb_fill_rect_alpha(x - blur / 2, y + off_y - blur / 2, w + blur, h + blur, (argb & 0xFF000000u) / 3 & 0xFF000000u); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w16, uint32_t argb) { (void)w16; (void)x0; (void)y0; (void)x1; (void)y1; (void)argb; }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }

#include "../src/apps/doc_gui.c"          /* incluida: la prueba pulsa las zonas de verdad (g_hit) y mira el estado */
void selector_prueba_pon(struct selector *s, const char *ruta);   /* SOMA_926_SELECTOR: tests/stubs_selector.c (elegir en el cuadro) */

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1400
#define HH 900
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); doc_gui_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t n = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static void tecla(int c) { doc_gui_key((char)c); }
static void teclea(const char *s) { for (; *s; s++) { if (*s == '\n') tecla(13); else tecla((unsigned char)*s); } }
static void ctrl(int c) { g_ctrl = 1; tecla(c); g_ctrl = 0; }
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int pulsa(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; doc_gui_click(x, y, 0, 0, WW, HH); pinta(); return 1; }
static int boton_(int b) { return pulsa(H_BOTON, b); }
static int menu(int b, int id) { if (!boton_(b)) return 0; return pulsa(H_MENU_IT, id); }
static int pixel_oscuro(int x0, int y0, int w, int h) { int n = 0; for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) if (x >= 0 && y >= 0 && x < g_fbw && y < g_fbh) { uint32_t p = g_fb[y * g_fbw + x]; if (((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255) < 200) n++; } return n; }

static int px_color(int x0, int y0, int w, int h, uint32_t c, int tol)    /* cuantos pixeles de ese color (mas o menos) */
{
    int n = 0;
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) if (x >= 0 && y >= 0 && x < g_fbw && y < g_fbh) {
        uint32_t p = g_fb[y * g_fbw + x]; int dr = (int)((p >> 16) & 255) - (int)((c >> 16) & 255), dg = (int)((p >> 8) & 255) - (int)((c >> 8) & 255), db = (int)(p & 255) - (int)(c & 255);
        if (dr * dr + dg * dg + db * db <= tol * tol) n++;
    }
    return n;
}
static const struct dc_atr *AT(uint32_t p, uint32_t o) { return dc_atr_de(D(), D()->p[p].f[o]); }
static void elige(uint32_t p, uint32_t a, uint32_t b) { g_anc.p = p; g_anc.o = a; g_cur.p = p; g_cur.o = b; ++g_ver; pinta(); }

static uint32_t busca_txt(uint32_t p, const char *w) { const struct dc_par *q = &D()->p[p]; size_t n = strlen(w); for (uint32_t o = 0; o + n <= q->n; o++) if (!memcmp(q->t + o, w, n)) return o; return 0xFFFFFFFFu; }
static void xy_de(uint32_t p, uint32_t o, int *x, int *y, int *h)
{
    struct dc_pos gc = g_cur, ga = g_anc; g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = o;
    cursor_xy(D(), x, y, h); g_cur = gc; g_anc = ga;
}
static void clic_en(uint32_t p, const char *w, int con_ctrl, int derecho)
{
    uint32_t o = busca_txt(p, w); g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = o; g_seguir = 1; ++g_ver; pinta();   /* a la vista */
    int x0, y0, h0, x1, y1, h1; xy_de(p, o, &x0, &y0, &h0); xy_de(p, o + (uint32_t)strlen(w), &x1, &y1, &h1);
    g_ms += 2000;
    if (derecho) { g_anc = g_cur; doc_gui_mouse((x0 + x1) / 2, y0 + h0 / 2, 0, 0, WW, HH, 0, 0, 1); }
    else { g_ctrl = con_ctrl; doc_gui_click((x0 + x1) / 2, y0 + h0 / 2, 0, 0, WW, HH); g_ctrl = 0; }
    pinta();
}
static char *texto(uint32_t p) { static char b[4096]; const struct dc_par *q = &D()->p[p]; uint32_t n = q->n < 4000 ? q->n : 4000; memcpy(b, q->t, n); b[n] = 0; return b; }
static void al_final(void) { g_cur.p = g_anc.p = D()->np - 1; g_cur.o = g_anc.o = D()->p[g_cur.p].n; g_menu = M_NADA; ++g_ver; pinta(); }
static void titulo(int e, const char *t) { tecla(13); teclea(t); D()->p[g_cur.p].estilo = (uint8_t)e; cambio(); }
static int ve_cursor(void) { ++g_ver; pinta(); return pag_cursor(); }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta();
    teclea("Memoria del proyecto"); D()->p[0].estilo = DCE_T1; cambio();
    tecla(13); teclea("Contenido:"); tecla(13);                       /* el indice ira aqui (parrafo 2, vacio) */
    salto_pagina(); teclea("Introducci\303\263n"); D()->p[g_cur.p].estilo = DCE_T1; cambio();
    tecla(13); teclea("Texto de la introducci\303\263n.");
    titulo(DCE_T2, "Objetivos");
    tecla(13); teclea("Lo que se quiere hacer.");
    tecla(13); salto_pagina(); teclea("Resultados"); D()->p[g_cur.p].estilo = DCE_T1; cambio();
    titulo(DCE_T3, "Detalle t\303\251cnico");
    tecla(13); teclea("Fin.");
    pinta();
    /* --- el boton Indice en el parrafo vacio --- */
    g_cur.p = g_anc.p = 2; g_cur.o = g_anc.o = 0; ++g_ver; pinta();
    CK(pulsa(H_BOTON, B_INDICE), "el boton Indice");
    CK(D()->p[2].estilo == DCE_IND1 && D()->p[3].estilo == DCE_IND1 && D()->p[4].estilo == DCE_IND2 && D()->p[5].estilo == DCE_IND1 && D()->p[6].estilo == DCE_IND3 && D()->p[7].estilo == DCE_NORMAL && !D()->p[7].n, "el indice: 5 lineas, con sus niveles (la portada tambien es un titulo), delante del parrafo vacio");
    CK(!strcmp(texto(2), "Memoria del proyecto\t1") && !strcmp(texto(3), "Introducci\303\263n\t2") && !strcmp(texto(4), "Objetivos\t2") && !strcmp(texto(5), "Resultados\t3") && !strcmp(texto(6), "Detalle t\303\251cnico\t3"), "con sus paginas (las de los saltos)");
    CK(!strncmp(g_msg, "\303\215ndice con 5", 12), g_msg);
    foto("01_indice");
    /* --- Ctrl+clic en una linea: al titulo --- */
    clic_en(5, "Resultados", 1, 0);
    CK(!strcmp(texto(g_cur.p), "Resultados") && D()->p[g_cur.p].estilo == DCE_T1 && ve_cursor() == 2, "Ctrl+clic: el cursor, en el titulo (pagina 3)");
    foto("02_ir");
    /* --- el menu del boton derecho dentro del indice; cambiar un titulo y actualizar --- */
    { uint32_t p = 0; for (uint32_t i = 0; i < D()->np; i++) if (!strcmp(texto(i), "Objetivos")) p = i;
      g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = 9; ++g_ver; teclea(" del trabajo"); }
    clic_en(3, "Introducci", 0, 1);
    CK(g_menu == M_CTX && busca_hit(H_MENU_IT, A_IND_ACT, &(int){ 0 }, &(int){ 0 }), "el menu: Actualizar el indice");
    pulsa(H_MENU_IT, A_IND_ACT);
    CK(!strcmp(texto(4), "Objetivos del trabajo\t2") && D()->p[8].estilo == DCE_T1 && D()->np == 16, "actualizado en su sitio, con el titulo nuevo");
    ctrl(26); CK(!strcmp(texto(4), "Objetivos\t2"), "Ctrl+Z deja el de antes");
    ctrl(25);
    /* --- un salto de pagina mas: el PDF sale con las paginas al dia, sin tocar el documento --- */
    { uint32_t p = 0; for (uint32_t i = 0; i < D()->np; i++) if (!strcmp(texto(i), "Objetivos del trabajo")) p = i;
      g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = 0; salto_pagina(); }
    uint32_t v0 = doc_version(); char antes[200]; snprintf(antes, sizeof antes, "%s", texto(4));
    { uint32_t n = 0; int pags = 0; uint8_t *pdf = doc_gui_pdf(DM(), "Indice", &n, &pags);
      CK(pdf && pags == 4, "el PDF: 4 paginas");
      CK(doc_version() == v0 && !strcmp(texto(4), antes), "el documento no se toca al imprimir");
      if (pdf) kfree(pdf); }
    { struct dc_doc c; dc_copia(&c, DM()); indice_numeros(&c); char t[100]; uint32_t n = c.p[4].n < 99 ? c.p[4].n : 99; memcpy(t, c.p[4].t, n); t[n] = 0;
      CK(!strcmp(t, "Objetivos del trabajo\t3"), t); dc_libera(&c); }
    /* --- la orden: actualiza el que hay --- */
    { char m[160]; int n = doc_gui_indice(0, m, sizeof m); CK(n == 5 && strstr(m, "actualizado") && !strcmp(texto(4), "Objetivos del trabajo\t3") && !strcmp(texto(5), "Resultados\t4"), m); }
    /* --- los estilos del indice no salen en el menu de estilos --- */
    pulsa(H_BOTON, B_ESTILO); { int hay = 0; for (int i = 0; i < g_nmi; i++) if (g_mi[i].id >= A_ESTILO0 + DCE_IND1 && g_mi[i].id <= A_ESTILO0 + DCE_IND3) hay = 1; CK(!hay && g_nmi == DCE_IND1, "el menu de estilos, sin los del indice"); }
    g_menu = M_NADA;
    /* --- un vinculo a un titulo que ya no esta --- */
    { uint32_t p = 0; for (uint32_t i = 0; i < D()->np; i++) if (!strcmp(texto(i), "Resultados")) p = i;
      g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = 0; g_cur.o = D()->p[p].n; teclea(" finales"); }
    g_msg[0] = 0; clic_en(5, "Resultados", 1, 0); CK(g_msg_err && strstr(g_msg, "Actualiza el \303\255ndice"), "un titulo cambiado: lo dice");
    /* --- Intro al final de una linea del indice: texto normal --- */
    g_cur.p = g_anc.p = 7; g_cur.o = g_anc.o = D()->p[7].n; tecla(13); CK(D()->p[8].estilo == DCE_NORMAL, "Intro al final del indice: normal");
    foto("03_final");
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
