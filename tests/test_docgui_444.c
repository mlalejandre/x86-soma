/* SOMA_444_TABLAS: las tablas en la ventana del procesador de textos, pintada en el anfitrion: el boton Tabla y su rejilla (que
 * sigue al raton), insertar en el cursor, escribir en las celdas con Tab y Mayus+Tab (y Tab en la ultima: fila nueva), las flechas
 * por columnas, el clic en una celda, la regla de la celda, el panel (filas, columnas, bordes, sombreado, encabezado repetido),
 * arrastrar el borde de una columna, la fila de encabezado en cada pagina, el menu del boton derecho, deshacer, el PDF y
 * guardar en ODT y DOCX y volver a abrir.
 *   ./build/tests/test_docgui_444 [CARPETA]   (con carpeta: guarda capturas PNG) */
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
static int ultima_y_oscura(int x0, int y0, int w, int h)        /* la fila mas baja con tinta (donde apoya la letra) */
{
    for (int y = y0 + h - 1; y >= y0; y--) for (int x = x0; x < x0 + w; x++) { uint32_t p = g_fb[y * g_fbw + x]; if (((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255) < 300) return y; }
    return -1;
}

/* tinta en una franja de la pagina pg: oscura (texto normal) o gris (atenuado) */
static int tinta(int pg, int y0, int y1, int gris)
{
    int py = g_ay - g_scroll + pag_y(pg), n = 0;
    for (int y = py + y0; y < py + y1; y++) for (int x = g_px0; x < g_px0 + g_geo.W; x++) if (x >= 0 && y >= 0 && x < g_fbw && y < g_fbh) {
        uint32_t p = g_fb[y * g_fbw + x]; int v = (int)((p >> 16) & 255) + (int)((p >> 8) & 255) + (int)(p & 255);
        if (gris ? (v > 300 && v < 650) : v < 200) n++;
    }
    return n;
}
static void ve_pagina(int pg) { pinta(); g_scroll = pag_y(pg) - GAP; ++g_ver; pinta(); }   /* pag_y, con el zoom de ahora */
static void dobleclic(int x, int y) { g_ms += 2000; doc_gui_click(x, y, 0, 0, WW, HH); g_ms += 100; doc_gui_click(x, y, 0, 0, WW, HH); pinta(); }
static void clic(int x, int y) { g_ms += 2000; doc_gui_click(x, y, 0, 0, WW, HH); pinta(); }
static char *texto_zona(int z, char *o)
{
    const struct dc_doc *x = DM()->zona[z]; o[0] = 0; if (!x) return o;
    for (uint32_t i = 0; i < x->np; i++) { const struct dc_par *p = &x->p[i]; size_t k = strlen(o); if (i) o[k++] = '|';
        for (uint32_t q = 0; q < p->n; ) { int c = dc_campo(p, q); if (c) { memcpy(o + k, c == DCK_PAG ? "{P}" : "{N}", 3); k += 3; q += 3; } else o[k++] = p->t[q++]; } o[k] = 0; }
    return o;
}
static struct dc_pag PG(void) { struct dc_pag g; dc_pag_de(DM(), &g); return g; }

static const struct dc_tbl *TB(void) { return dc_tabla_de(D(), g_cur.p); }
static uint32_t g_p0;                                              /* el primer parrafo de la tabla */
static uint32_t celda(uint32_t f, uint32_t c) { return dc_celda_busca(D(), g_p0, f, c); }
static const struct celpx *cel_de(uint32_t p0, int pag, int fila_y, int col)   /* la celda pintada de esa columna en esa altura */
{
    for (uint32_t k = 0; k < g_maq.ncel; k++) { const struct celpx *c = &g_maq.cel[k]; if (c->p0 == p0 && c->pag == pag && c->col == col && c->y <= fila_y && fila_y < c->y + c->h) return c; }
    return 0;
}
static int en_menu(int id) { for (int i = 0; i < g_nmi; i++) if (g_mi[i].id == id) return 1; return 0; }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    doc_gui_init(); pinta();
    CK(D() && g_z == 100, "ventana al 100 %");
    teclea("Lista de precios\n");
    /* el boton Tabla y la rejilla */
    CK(boton_(B_TABLA) && g_menu == M_TABLA, "el boton Tabla abre el panel");
    { int x, y; CK(busca_hit(H_MENU_IT, A_TB_REJ0 + 1 * TB_REJ_C + 2, &x, &y), "la rejilla");
      doc_gui_mouse(x, y, 0, 0, WW, HH, 0, 0, 0); CK(g_tb_rej == 1 * TB_REJ_C + 2, "la rejilla sigue al raton (3 x 2)");
      foto("444_01_rejilla");
      doc_gui_click(x, y, 0, 0, WW, HH); pinta(); }
    const struct dc_tbl *t = TB();
    CK(t && t->ncol == 3 && dc_tabla_filas(D(), g_cur.p) == 2 && !g_menu, "una tabla de 3 columnas y 2 filas en el cursor; el panel se cierra");
    CK(t && t->ancho[0] + t->ancho[1] + t->ancho[2] == 11906 - 1701 - 1701 && t->ancho[0] == t->ancho[1], "del ancho del texto, columnas iguales");
    CK(D()->p[g_cur.p].fila == 0 && D()->p[g_cur.p].col == 0 && !D()->p[0].tabla, "el cursor, en la primera celda; el titulo sigue fuera");
    CK(!D()->p[D()->np - 1].tabla, "detras de la tabla queda un parrafo");
    uint32_t p0; { uint32_t a, b; dc_tabla_rango(D(), g_cur.p, &a, &b); p0 = g_p0 = a; }
    /* escribir con Tab */
    teclea("Producto"); tecla(9); teclea("Precio"); tecla(9); teclea("Unidades"); tecla(9);
    CK(D()->p[g_cur.p].fila == 1 && D()->p[g_cur.p].col == 0, "Tab: a la celda siguiente, y de la ultima columna a la fila siguiente");
    teclea("Pan"); tecla(9); teclea("1,20"); tecla(9); teclea("30");
    g_shift = 1; tecla(9); g_shift = 0;
    CK(g_cur.p == celda(1, 1) && g_anc.p == celda(1, 1) && g_anc.o == 0 && g_cur.o == 4, "Mayus+Tab: a la anterior, con su texto elegido");
    tecla(5); tecla(9); tecla(5); tecla(9);
    CK(dc_tabla_filas(D(), g_cur.p) == 3 && D()->p[g_cur.p].fila == 2 && D()->p[g_cur.p].col == 0, "Tab en la ultima celda: una fila nueva");
    teclea("Leche"); tecla(9); teclea("0,95"); tecla(9); teclea("12");
    /* lo pintado: las celdas en su sitio */
    pinta();
    { const struct celpx *a = cel_de(p0, 0, g_maq.l[g_maq.l0[celda(0, 0)]].y, 0), *b = cel_de(p0, 0, g_maq.l[g_maq.l0[celda(0, 0)]].y, 1);
      CK(a && b && b->x == a->x + a->w && a->y == b->y && a->h == b->h && a->bordes == 15, "las celdas de una fila, juntas, del mismo alto y con bordes");
      CK(g_maq.l[g_maq.l0[celda(0, 1)]].x0 == b->x + tw_px(CELDA_PAD, g_z) && g_maq.l[g_maq.l0[celda(0, 1)]].y == g_maq.l[g_maq.l0[celda(0, 0)]].y, "el texto de la segunda columna, a su altura y con el margen de la celda");
      CK(g_maq.l[g_maq.l0[celda(1, 0)]].y >= a->y + a->h, "la segunda fila, debajo");
      int py = g_ay - g_scroll + pag_y(0), ox = g_px0 + g_geo.izq, oy = py + g_geo.top[0];
      CK(pixel_oscuro(ox + a->x, oy + a->y + 2, 1, a->h - 4) >= a->h - 6 && pixel_oscuro(ox + b->x + 20, oy + a->y, 30, 1) >= 28, "los bordes se pintan"); }
    foto("444_02_tabla");
    /* las flechas, por columnas; el clic en una celda */
    { struct dc_pos x = { celda(0, 1), 2 }; mueve_a(x, 0); g_xdeseado = -1; }
    tecla(14); CK(g_cur.p == celda(1, 1), "flecha abajo: la celda de abajo, en la misma columna");
    tecla(14); CK(g_cur.p == celda(2, 1), "otra vez");
    tecla(16); tecla(16); tecla(16); CK(g_cur.p == 0, "flecha arriba desde la primera fila: el titulo");
    { pinta(); const struct lin *l = &g_maq.l[g_maq.l0[celda(1, 2)]]; int py = g_ay - g_scroll + pag_y(0);
      clic(g_px0 + g_geo.izq + l->x0 + 4, py + g_geo.top[0] + l->y + l->h / 2); }
    CK(g_cur.p == celda(1, 2), "un clic en una celda pone alli el cursor");
    CK(regla_x0() == g_px0 + g_geo.izq + tw_px(t->ancho[0] + t->ancho[1] + CELDA_PAD, g_z) && ancho_texto_tw() == t->ancho[2] - 2 * CELDA_PAD, "la regla, la de la celda");
    /* el panel con el cursor en la tabla */
    CK(boton_(B_TABLA) && g_menu == M_TABLA, "el panel");
    foto("444_03_panel");
    CK(pulsa(H_MENU_IT, A_TB_COL_DER) && TB()->ncol == 4 && g_menu == M_TABLA && D()->p[g_cur.p].col == 3, "una columna a la derecha (el panel sigue abierto)");
    CK(pulsa(H_MENU_IT, A_TB_FILA_ARR) && dc_tabla_filas(D(), g_cur.p) == 4 && D()->p[g_cur.p].fila == 1, "una fila arriba");
    CK(pulsa(H_MENU_IT, A_TB_FONDO0 + 4) && D()->p[g_cur.p].fondo == DC_RGB(TB_FONDOS[3]), "sombreado de la celda");
    CK(pulsa(H_MENU_IT, A_TB_BORDE1) && (TB()->marcas & 3) == DCB_FUERA, "bordes exteriores");
    CK(pulsa(H_MENU_IT, A_TB_CAB) && (TB()->marcas & DCT_CAB), "repetir la primera fila");
    CK(pulsa(H_MENU_IT, A_TB_QUITA_FILA) && dc_tabla_filas(D(), g_cur.p) == 3 && g_cur.p == celda(1, 0) && g_menu == M_TABLA, "quitar la fila nueva: el cursor, en la de al lado");
    { struct dc_pos x = { celda(1, 3), 0 }; mueve_a(x, 0); }
    CK(pulsa(H_MENU_IT, A_TB_QUITA_COL) && TB()->ncol == 3 && g_cur.p == celda(1, 2), "y la columna nueva");
    tecla(27); CK(!g_menu, "Esc cierra el panel");
    { uint32_t a, b; dc_tabla_rango(D(), g_cur.p, &a, &b); CK(D()->p[a].tabla && !strcmp(D()->p[celda(1, 0)].t, "Pan"), "lo escrito sigue en su celda"); }
    /* sombreado pintado y sin bordes: rejilla de puntos en la pantalla */
    { struct dc_pos x = { celda(0, 0), 0 }; mueve_a(x, 0); }
    CK(boton_(B_TABLA) && pulsa(H_MENU_IT, A_TB_FONDO0 + 1) && pulsa(H_MENU_IT, A_TB_BORDE2), "la primera celda sombreada; sin bordes");
    tecla(27); pinta();
    { const struct celpx *a = cel_de(p0, 0, g_maq.l[g_maq.l0[celda(0, 0)]].y, 0); int py = g_ay - g_scroll + pag_y(0), ox = g_px0 + g_geo.izq, oy = py + g_geo.top[0];
      CK(a && px_color(ox + a->x + 2, oy + a->y + 2, a->w - 4, a->h - 4, TB_FONDOS[0], 6) > (a->w - 4) * (a->h - 4) / 2, "el sombreado se pinta");
      CK(a && a->bordes == 16 && px_color(ox + a->x, oy + a->y, a->w, 1, 0xB8C4D6, 4) > 3, "sin bordes: rejilla de puntos"); }
    /* arrastrar el borde de la primera columna */
    { int32_t w0 = TB()->ancho[0], w1 = TB()->ancho[1]; int x, y; pinta();
      CK(busca_hit(H_TB_COL, (int)(p0 * 64 + 0), &x, &y), "el borde de la columna se puede coger");
      doc_gui_click(x, y, 0, 0, WW, HH); doc_gui_mouse(x + 40, y, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x + 40, y, 0, 0, WW, HH, 0, 0, 0); pinta();
      int32_t d0 = TB()->ancho[0] - w0;
      CK(d0 > 500 && d0 < 700 && TB()->ancho[1] == w1 - d0, "40 px a la derecha: unos 600 twips mas; la de al lado los cede");
      ctrl(26); CK(TB()->ancho[0] == w0, "deshacer"); ctrl(25); }
    foto("444_04_columna");
    /* el menu del boton derecho */
    { const struct lin *l = &g_maq.l[g_maq.l0[celda(1, 1)]]; int py = g_ay - g_scroll + pag_y(0);
      doc_gui_mouse(g_px0 + g_geo.izq + l->x0 + 2, py + g_geo.top[0] + l->y + 4, 0, 0, WW, HH, 0, 0, 1); }
    CK(g_menu == M_CTX && en_menu(A_TB_FILA_ABA) && en_menu(A_TB_QUITA) && en_menu(A_TABLA), "boton derecho en la tabla: filas, columnas, quitarla");
    CK(pulsa(H_MENU_IT, A_TB_FILA_ABA) && dc_tabla_filas(D(), g_cur.p) == 4 && D()->p[g_cur.p].fila == 2, "una fila debajo, desde el menu");
    /* muchas filas: la tabla sigue en la pagina siguiente con la primera fila repetida */
    { struct dc_pos x = { celda(3, 2), 0 }; mueve_a(x, 0); }
    for (int i = 0; i < 45; i++) { tecla(9); teclea("Articulo"); tecla(9); teclea("1,00"); tecla(9); teclea("1"); }
    pinta();
    CK(g_maq.npag >= 2 && g_maq.nrep >= 1 && g_maq.rep[0].pag == 1, "en la pagina 2 se repite el encabezado");
    { int rep = 0; for (uint32_t k = 0; k < g_maq.ncel; k++) if (g_maq.cel[k].pag == 1 && g_maq.cel[k].y == 0 && g_maq.cel[k].p0 == p0) rep++;
      CK(rep == 3, "las tres celdas del encabezado, arriba de la pagina 2");
      uint32_t k = g_maq.l0[celda(dc_tabla_filas(D(), p0) - 1, 0)]; CK(g_maq.l[k].pag >= 1 && g_maq.l[k].y > 0, "la ultima fila, debajo del encabezado repetido"); }
    { int partida = 0; uint32_t nf = dc_tabla_filas(D(), p0);
      for (uint32_t f = 0; f < nf; f++) { int pa = g_maq.l[g_maq.l0[celda(f, 0)]].pag; for (int c = 1; c < 3; c++) if (g_maq.l[g_maq.l0[celda(f, (uint32_t)c)]].pag != pa) partida = 1; }
      CK(!partida, "ninguna fila se parte entre paginas"); }
    ve_pagina(1); foto("444_05_pagina2");
    /* quitar la tabla y deshacer */
    { uint32_t np = D()->np; CK(boton_(B_TABLA) && pulsa(H_MENU_IT, A_TB_QUITA) && !g_menu && !TB() && D()->np < np, "quitar la tabla");
      ctrl(26); CK(TB() || D()->p[p0].tabla, "deshacer la devuelve"); }
    /* copiar dos filas enteras y pegarlas fuera: una tabla nueva; copiar media fila: solo el texto */
    { uint32_t ntb = D()->ntb; struct dc_pos a = { celda(1, 0), 0 }, b = { celda(2, 2), D()->p[celda(2, 2)].n }; g_anc = a; g_cur = b; ++g_ver;
      doc_gui_clip_op(CLIP_OP_COPY); { struct dc_pos f = dc_fin(D()); mueve_a(f, 0); } tecla(13); doc_gui_clip_op(CLIP_OP_PASTE);
      CK(D()->ntb == ntb + 1 && dc_tablas_ok(D()) && D()->p[D()->np - 2].tabla == ntb + 1 && dc_tabla_filas(D(), D()->np - 2) == 2, "dos filas copiadas y pegadas al final: otra tabla de 2 filas");
      ctrl(26);
      struct dc_pos a2 = { celda(1, 1), 0 }, b2 = { celda(1, 2), 1 }; g_anc = a2; g_cur = b2; ++g_ver;
      doc_gui_clip_op(CLIP_OP_COPY); { struct dc_pos f = dc_fin(D()); mueve_a(f, 0); } doc_gui_clip_op(CLIP_OP_PASTE);
      CK(D()->ntb == ntb && !D()->p[D()->np - 1].tabla && dc_tablas_ok(D()), "media fila: solo el texto"); ctrl(26); }
    /* el PDF y guardar en ODT y DOCX */
    CK(boton_(B_PDF), "PDF");
    { int i = busca_f("/usuario/Documentos/Documento.pdf"); int pg = 0; if (i >= 0) for (uint32_t k = 0; k + 10 < F[i].n; k++) if (!memcmp(F[i].d + k, "/Type /Page", 11) && F[i].d[k + 11] != 's') pg++;
      CK(i >= 0 && pg == g_maq.npag, "el PDF con las mismas paginas"); }
    struct dc_doc copia; CK(dc_copia(&copia, DM()) == 0, "copia");
    for (int v = 0; v < 2; v++) {
        const char *r = v ? "/usuario/Documentos/tabla.docx" : "/usuario/Documentos/tabla.odt";
        CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como"); selector_prueba_pon(&g_sel, r); tecla(13);
        char m[200]; int k = doc_abre(r, m, sizeof m); if (k == g_doc) { doc_cierra(k); k = doc_abre(r, m, sizeof m); }
        CK(k >= 0, m); if (k < 0) continue;
        struct dc_doc *e = doc_doc(k); int igual = e->np == copia.np && e->ntb == copia.ntb;
        for (uint32_t i = 0; igual && i < e->np; i++) if (e->p[i].tabla != copia.p[i].tabla || e->p[i].fila != copia.p[i].fila || e->p[i].col != copia.p[i].col || e->p[i].fondo != copia.p[i].fondo || strcmp(e->p[i].t, copia.p[i].t)) { igual = 0; printf("  %s: parrafo %u\n", r, i); }
        for (uint32_t i = 0; igual && i < e->ntb; i++) { if (e->tb[i].ncol != copia.tb[i].ncol || e->tb[i].marcas != copia.tb[i].marcas) igual = 0;
            for (int c = 0; c < e->tb[i].ncol; c++) { int dd = (int)e->tb[i].ancho[c] - (int)copia.tb[i].ancho[c]; if (dd < -2 || dd > 2) igual = 0; } }
        CK(igual, v ? "el DOCX vuelve con la tabla" : "el ODT vuelve con la tabla");
    }
    dc_libera(&copia);
    printf("test_docgui_444: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
