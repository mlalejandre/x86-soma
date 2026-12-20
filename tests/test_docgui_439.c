/* SOMA_439_PARRAFO: el formato de parrafo en la ventana del procesador de textos, pintada en el anfitrion: aumentar y disminuir
 * sangria, interlineado (menu y Ctrl+1/5/2), el panel de parrafo (que sigue abierto), Ctrl+Intro, la regla (poner, mover y quitar
 * tabulaciones; la primera linea), las tabulaciones alineando de verdad (derecha, centro, decimal) con su relleno, la sangria
 * francesa, conservar las lineas juntas, el PDF y guardar en ODT y DOCX y volver a abrir con todo. (SOMA_440_PAGINA: con los
 * margenes de la pagina del documento, 3 cm a los lados: la tabulacion centrada, en 8000.)
 *   ./build/tests/test_docgui_439 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

static struct dc_pfmt EF(uint32_t i) { struct dc_pfmt f; dc_pfmt_efectivo(&D()->p[i], &f); return f; }
static int regla_x(int32_t tw) { return g_regla_x0 + tw_px(tw, g_z); }
static void arrastra(int x0, int y0, int x1, int y1)
{
    g_ms += 2000; doc_gui_click(x0, y0, 0, 0, WW, HH); doc_gui_mouse(x0, y0, 0, 0, WW, HH, 0, 1, 0);
    doc_gui_mouse((x0 + x1) / 2, (y0 + y1) / 2, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x1, y1, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x1, y1, 0, 0, WW, HH, 0, 0, 0); pinta();
}
/* x en pantalla del final del texto [0, o) de la linea k del parrafo p */
static int x_de(uint32_t p, uint32_t o) { struct dc_pos c = { p, o }; uint32_t k = lin_de(&g_maq, c); const struct lin *l = &g_maq.l[k]; return regla_x0() + pos_x(&D()->p[p], l, o); }   /* SOMA_440_PAGINA: el margen sale de la pagina */

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    doc_gui_init(); pinta();
    CK(D() && g_z == 100, "ventana al 100 %");
    teclea("Primero un parrafo bastante largo para que ocupe varias lineas en la pagina y se vea bien la sangria de cada una de ellas, sin prisa.\n");
    teclea("Segundo\n");
    /* sangria con los botones (a la tabulacion por defecto: 1,25 cm) */
    tecla(16); tecla(16);
    CK(g_cur.p == 0, "en el primero");
    CK(boton_(B_SANG_MAS) && EF(0).izq == DC_TAB_DEF && boton_(B_SANG_MAS) && EF(0).izq == 2 * DC_TAB_DEF, "aumentar la sangria dos veces");
    CK(boton_(B_SANG_MENOS) && EF(0).izq == DC_TAB_DEF, "disminuir");
    { uint32_t k = g_maq.l0[0]; CK(g_maq.l[k].x0 == tw_px(DC_TAB_DEF, g_z) && g_maq.l[k + 1].x0 == g_maq.l[k].x0, "todas las lineas entran"); }
    /* interlineado */
    int h1 = g_maq.l[g_maq.l0[0]].h;
    CK(menu(B_INTER, A_INT0 + 3) && EF(0).inter == 200 && g_maq.l[g_maq.l0[0]].h > h1 * 16 / 10, "interlineado doble: lineas mas altas");
    ctrl('1'); CK(EF(0).inter == 100, "Ctrl+1: sencillo");
    ctrl('5'); CK(EF(0).inter == 150, "Ctrl+5: 1,5");
    ctrl('2'); CK(EF(0).inter == 200, "Ctrl+2: doble");
    CK(menu(B_INTER, A_ESP_ANTES) && EF(0).antes == 240, "anadir espacio antes");
    /* el panel de parrafo: los cambios no lo cierran */
    CK(boton_(B_PARRAFO) && g_menu == M_PARRAFO, "panel de parrafo");
    foto("439_01_panel");
    CK(pulsa(H_MENU_IT, A_PF_IZQ_P) && g_menu == M_PARRAFO && cm100(EF(0).izq) == 150, "+0,25 cm y el panel sigue abierto");
    CK(pulsa(H_MENU_IT, A_PF_ESP2) && EF(0).pri == -709 && g_menu == M_PARRAFO, "francesa");
    { uint32_t k = g_maq.l0[0]; CK(abs(g_maq.l[k].x0 - tw_px(EF(0).izq - 709, g_z)) <= 1 && g_maq.l[k + 1].x0 == tw_px(EF(0).izq, g_z), "la primera linea sale y las demas entran"); }
    CK(pulsa(H_MENU_IT, A_PF_PRI_P) && cm100(-EF(0).pri) == 150, "francesa de 1,5 cm");
    CK(pulsa(H_MENU_IT, A_PF_DES_P) && EF(0).despues == 240, "6 pt mas despues");
    CK(pulsa(H_MENU_IT, A_PF_MOD2) && EF(0).inter_modo == DCI_EXACTO && pulsa(H_MENU_IT, A_PF_VAL_P) && EF(0).inter == 380, "exacto y un punto mas");
    { uint32_t k = g_maq.l0[0]; CK(g_maq.l[k].h == tw_px(380, g_z), "exacto: la linea mide eso"); }
    CK(pulsa(H_MENU_IT, A_PF_JUNTO) && (EF(0).marcas & DCM_JUNTO), "conservar con el siguiente");
    CK(pulsa(H_MENU_IT, A_PF_QUITA) && !D()->p[0].pf.pon && !D()->p[0].pf.marcas && g_menu == M_PARRAFO, "volver al estilo");
    tecla(27); CK(!g_menu, "Esc cierra el panel");
    ctrl(26); CK(D()->p[0].pf.marcas & DCM_JUNTO, "deshacer");
    ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26); ctrl(26);
    /* tabulaciones con la regla */
    tecla(14); tecla(5);
    { uint32_t p1 = g_cur.p; CK(!strcmp(D()->p[p1].t, "Segundo"), "en el segundo"); }
    teclea("\tFin\t12,50\tmedio");
    uint32_t p1 = g_cur.p;
    pinta();
    { int x = regla_x(4536), y = g_regla_y + RG_H / 2;   /* tipo: derecha (dos clics en el cuadro: izquierda -> centro -> derecha) */
      CK(pulsa(H_REGLA_TIPO, 0) && pulsa(H_REGLA_TIPO, 0) && g_tab_tipo == DCT_DER, "el cuadro cambia el tipo");
      doc_gui_click(x, y, 0, 0, WW, HH); pinta();
      CK(D()->p[p1].pf.ntab == 1 && D()->p[p1].pf.tab[0].pos == 4536 && D()->p[p1].pf.tab[0].tipo == DCT_DER, "clic en la regla: tabulacion derecha en 8 cm"); }
    { int xf = x_de(p1, 11); CK(abs(xf - regla_x(4536)) <= 2, "el texto acaba en la tabulacion derecha"); }
    pulsa(H_REGLA_TIPO, 0); CK(g_tab_tipo == DCT_DECIMAL, "decimal");
    doc_gui_click(regla_x(7371), g_regla_y + RG_H / 2, 0, 0, WW, HH); pinta();
    { int xc = x_de(p1, 14); CK(abs(xc - regla_x(7371)) <= 2, "la coma, en la tabulacion decimal"); }
    pulsa(H_REGLA_TIPO, 0); pulsa(H_REGLA_TIPO, 0); CK(g_tab_tipo == DCT_CENTRO, "centro");
    doc_gui_click(regla_x(8000), g_regla_y + RG_H / 2, 0, 0, WW, HH); pinta();
    { int xa = x_de(p1, 18), xb = x_de(p1, 23); CK(abs((xa + xb) / 2 - regla_x(8000)) <= 2, "el texto, centrado en la tabulacion"); }
    dc_pfmt_tab(D(), p1, p1, 4536, DCT_DER, DCR_PUNTOS); ++g_ver; pinta();
    { int xa = x_de(p1, 7) + 6, xb = regla_x(4536) - 40; struct dc_pos c = { p1, 7 }; const struct lin *l = &g_maq.l[lin_de(&g_maq, c)];
      int yb = lin_y(l); CK(pixel_oscuro(xa, yb, xb - xa, l->h) > 10, "el relleno de puntos se pinta"); }
    foto("439_02_regla");
    /* arrastrar una tabulacion y sacarla de la regla */
    { int x = regla_x(4536), y = g_regla_y + RG_H - 8; arrastra(x, y, x + 38, y);
      CK(D()->p[p1].pf.ntab == 3 && D()->p[p1].pf.tab[0].pos > 4536 + 400, "arrastrar mueve la tabulacion"); }
    { int x = regla_x(D()->p[p1].pf.tab[0].pos), y = g_regla_y + RG_H - 8; arrastra(x, y, x, y + 120);
      CK(D()->p[p1].pf.ntab == 2, "arrastrarla fuera la quita"); }
    /* la primera linea desde la regla */
    { int x = regla_x(0), y = g_regla_y + 3; arrastra(x, y, x + 38, y); CK(EF(p1).pri > 500 && EF(p1).pri < 700, "el triangulo de arriba: primera linea"); }
    /* Ctrl+Intro: salto de pagina */
    int pags = g_maq.npag;
    ctrl(13); teclea("En otra pagina");
    CK(g_maq.npag == pags + 1 && (D()->p[g_cur.p].pf.marcas & DCM_SALTO), "Ctrl+Intro: pagina nueva");
    { struct dc_pos c = g_cur; CK(g_maq.l[lin_de(&g_maq, c)].pag == pags && g_maq.l[lin_de(&g_maq, c)].y == 0, "arriba de la pagina nueva"); }
    tecla(13); teclea("y sigue"); CK(!(D()->p[g_cur.p].pf.marcas & DCM_SALTO), "Intro no repite el salto");
    /* conservar las lineas juntas: un parrafo largo al final de una pagina pasa entero a la siguiente */
    for (int i = 0; i < 30; i++) teclea("\nrelleno de la segunda pagina");
    teclea("\nUn parrafo de varias lineas que no cabria entero al final de la pagina: tiene que pasar entero a la siguiente si se le pide que conserve sus lineas juntas, sin dejar ninguna atras.");
    { uint32_t pp = g_cur.p; dc_pfmt_marca(D(), pp, pp, DCM_ENTERO, 1); ++g_ver; pinta();
      uint32_t a = g_maq.l0[pp], b = g_maq.l0[pp + 1]; int misma = 1; for (uint32_t k = a; k < b; k++) if (g_maq.l[k].pag != g_maq.l[a].pag) misma = 0;
      CK(b - a >= 2 && misma, "conservar las lineas juntas"); }
    /* PDF y guardar */
    CK(boton_(B_PDF), "PDF");
    { int i = busca_f("/usuario/Documentos/Documento.pdf"); int pg = 0; if (i >= 0) for (uint32_t k = 0; k + 10 < F[i].n; k++) if (!memcmp(F[i].d + k, "/Type /Page", 11) && F[i].d[k + 11] != 's') pg++;
      if (pg != g_maq.npag) printf("  PDF %d paginas, pantalla %d (%s)\n", pg, g_maq.npag, g_msg);
      CK(i >= 0 && pg == g_maq.npag, "el PDF con las mismas paginas"); }
    struct dc_doc copia; CK(dc_copia(&copia, D()) == 0, "copia");
    for (int v = 0; v < 2; v++) {
        const char *r = v ? "/usuario/Documentos/parrafo.docx" : "/usuario/Documentos/parrafo.odt";
        CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como"); selector_prueba_pon(&g_sel, r); tecla(13);
        char m[200]; int k = doc_abre(r, m, sizeof m); if (k == g_doc) { doc_cierra(k); k = doc_abre(r, m, sizeof m); }
        CK(k >= 0, m); if (k < 0) continue;
        struct dc_doc *e = doc_doc(k); int igual = e->np == copia.np;
        for (uint32_t i = 0; igual && i < e->np; i++) { struct dc_pfmt a, b; dc_pfmt_efectivo(&e->p[i], &a); dc_pfmt_efectivo(&copia.p[i], &b); a.pon = b.pon = 0;
            if (!dc_pfmt_igual(&a, &b)) { igual = 0; printf("  %s: parrafo %u\n", r, i); } }
        CK(igual, v ? "el DOCX vuelve con el formato de parrafo" : "el ODT vuelve con el formato de parrafo");
    }
    dc_libera(&copia);
    printf("test_docgui_439: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
