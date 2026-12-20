/* SOMA_440_PAGINA: la pagina, el encabezado y el pie en la ventana del procesador de textos, pintada en el anfitrion: el panel de
 * pagina (tamano, orientacion, margenes de un toque y uno a uno, que sigue abierto), el texto con los margenes del documento, el
 * numero de pagina de un toque, editar el encabezado donde esta (doble clic en el margen; escribir; los campos; Esc), atenuado
 * cuando se edita el cuerpo, la primera pagina distinta, empezar en otro numero, deshacer, el PDF del tamano de la pagina y
 * guardar en ODT y DOCX y volver a abrir con todo.
 *   ./build/tests/test_docgui_440 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    doc_gui_init(); pinta();
    char t[400];
    CK(D() && g_z == 100, "ventana al 100 %");
    /* la pagina de siempre: A4 con 2,5 / 3 cm (lo que se escribe en DOCX y ODT) */
    CK(g_geo.W == tw_px(11906, 100) && g_geo.izq == tw_px(1701, 100) && g_geo.top[0] == tw_px(1417, 100), "A4 con 3 cm a los lados y 2,5 arriba");
    CK(regla_x0() == g_px0 + g_geo.izq, "la regla empieza en el margen");
    for (int i = 0; i < 60; i++) teclea("Un parrafo del cuerpo con texto suficiente para que haya varias paginas en el documento.\n");
    teclea("Fin");
    int pags = g_maq.npag; CK(pags >= 3, "varias paginas");
    struct dc_pos cur0 = g_cur;
    /* el panel de pagina */
    CK(boton_(B_PAGINA) && g_menu == M_PAGINA, "el boton Pagina abre el panel");
    foto("440_01_panel");
    CK(pulsa(H_MENU_IT, A_PG_HORIZ) && PG().ancho == 16838 && PG().alto == 11906 && g_menu == M_PAGINA, "horizontal, y el panel sigue abierto");
    CK(g_geo.W > g_geo.H, "la pagina se pinta apaisada");
    CK(pulsa(H_MENU_IT, A_PG_TAM2) && PG().ancho == 15840 && PG().alto == 12240, "Carta (sigue apaisada)");
    CK(pulsa(H_MENU_IT, A_PG_MAR1) && PG().sup == 720 && PG().izq == 720 && PG().der == 720, "margenes estrechos");
    CK(pulsa(H_MENU_IT, A_PG_SUP_P) && PG().sup == 851 && pulsa(H_MENU_IT, A_PG_IZQ_P) && PG().izq == 851, "+0,25 cm arriba y a la izquierda (a 1,50 cm)");
    CK(g_geo.izq == tw_px(851, g_z) && g_geo.cw == tw_px(15840, g_z) - tw_px(851, g_z) - tw_px(720, g_z), "el texto, con esos margenes");
    { uint32_t k = g_maq.l0[0]; CK(g_maq.l[k].ancho == g_geo.cw, "las lineas, del ancho nuevo"); }
    CK(pulsa(H_MENU_IT, A_PG_NUM3) && !strcmp(texto_zona(DCZ_PIE, t), "P\303\241gina {P} de {N}") && DM()->zona[DCZ_PIE]->p[0].alin == DCA_CENTRO, "numero de pagina: \"Pagina X de Y\" centrado en el pie");
    CK(g_geo.hpie[1] > 0 && g_geo.bot[1] <= g_geo.H - g_geo.pie - g_geo.hpie[1], "el pie no pisa el texto");
    tecla(27); CK(!g_menu, "Esc cierra el panel");
    g_zoom = 70; ve_pagina(1);                                   /* la pagina entera en la ventana */
    CK(tinta(1, g_geo.H - g_geo.pie - g_geo.hpie[1], g_geo.H - g_geo.pie, 1) > 20 && tinta(1, g_geo.H - g_geo.pie - g_geo.hpie[1], g_geo.H - g_geo.pie, 0) < 5, "el pie se ve, en gris (se edita el cuerpo)");
    foto("440_02_pie");
    /* el encabezado: doble clic en el margen de arriba de la segunda pagina */
    { int py = g_ay - g_scroll + pag_y(1); dobleclic(g_px0 + g_geo.W / 2, py + g_geo.top[1] / 2); }
    CK(g_zona == DCZ_CAB && g_zona_pag == 1 && D() == DM()->zona[DCZ_CAB], "doble clic arriba: se edita el encabezado");
    cur0 = g_cur_c;                                                     /* el primer clic del doble ya movio el cursor del cuerpo */
    teclea("Informe trimestral");
    CK(pulsa(H_ZONA_BTN, ZB_PAG) && !strcmp(texto_zona(DCZ_CAB, t), "Informe trimestral{P}"), "la pestana inserta el numero de pagina");
    tecla(2); teclea(" - ");                                          /* el campo es un caracter */
    CK(!strcmp(texto_zona(DCZ_CAB, t), "Informe trimestral - {P}"), "se mueve y se escribe como en el cuerpo");
    CK(boton_(B_DER) && DM()->zona[DCZ_CAB]->p[0].alin == DCA_DER, "la barra da formato al encabezado");
    ctrl(13); CK(DM()->zona[DCZ_CAB]->np == 1, "en el encabezado no hay saltos de pagina");
    { int k = 1; CK(tinta(1, g_geo.cab, g_geo.top[k], 0) > 20, "el encabezado se ve en negro mientras se edita"); }
    CK(tinta(1, g_geo.top[1], g_geo.top[1] + 60, 1) > 20, "el cuerpo, en gris");
    foto("440_03_encabezado");
    tecla(27);
    CK(g_zona < 0 && !dc_pos_cmp(g_cur, cur0), "Esc vuelve al cuerpo, donde estaba el cursor");
    ve_pagina(0);
    CK(tinta(0, g_geo.cab, g_geo.top[0], 1) > 20 && tinta(2, 0, 0, 0) == 0, "el encabezado, en gris en todas las paginas");
    /* un clic en un encabezado con texto entra; un clic en el texto sale */
    { int py = g_ay - g_scroll + pag_y(0); clic(g_px0 + g_geo.W - g_geo.der - 4, py + g_geo.cab + 6); }
    CK(g_zona == DCZ_CAB && g_zona_pag == 0, "un clic en el encabezado con texto: se edita");
    { int py = g_ay - g_scroll + pag_y(0); clic(g_px0 + g_geo.izq + 30, py + g_geo.top[0] + 10); }
    CK(g_zona < 0 && g_cur.p == 0, "un clic en el texto: vuelve al cuerpo");
    /* la primera pagina distinta: sin encabezado ni pie */
    CK(boton_(B_PAGINA) && pulsa(H_MENU_IT, A_PG_PRIMERA) && (PG().marcas & DCG_PRIMERA), "primera pagina distinta");
    tecla(27); ve_pagina(0);
    CK(tinta(0, 0, g_geo.top[0], 1) == 0 && tinta(0, g_geo.bot[0], g_geo.H, 1) == 0, "la primera pagina, sin encabezado ni pie");
    CK(tinta(1, g_geo.cab, g_geo.top[1], 1) > 20, "las demas, con el");
    { int py = g_ay - g_scroll + pag_y(0); dobleclic(g_px0 + g_geo.W / 2, py + g_geo.H - 6); }
    CK(g_zona == DCZ_PIE1, "doble clic abajo en la primera: su propio pie");
    teclea("Portada"); tecla(27);
    CK(!strcmp(texto_zona(DCZ_PIE1, t), "Portada") && !strcmp(texto_zona(DCZ_PIE, t), "P\303\241gina {P} de {N}"), "el pie de la primera y el de las demas");
    CK(boton_(B_PAGINA) && pulsa(H_MENU_IT, A_PG_INI_P) && pulsa(H_MENU_IT, A_PG_INI_P) && PG().inicio == 3, "empezar en el 3");
    tecla(27);
    ctrl(26); CK(PG().inicio == 2, "deshacer");
    ctrl(25); CK(PG().inicio == 3, "rehacer");
    /* el PDF: del tamano de la pagina, con las mismas paginas */
    CK(boton_(B_PDF), "PDF");
    { int i = busca_f("/usuario/Documentos/Documento.pdf"); int pg = 0; if (i >= 0) for (uint32_t k = 0; k + 10 < F[i].n; k++) if (!memcmp(F[i].d + k, "/Type /Page", 11) && F[i].d[k + 11] != 's') pg++;
      CK(i >= 0 && pg == g_maq.npag, "el PDF con las mismas paginas");
      CK(i >= 0 && memmem(F[i].d, F[i].n, "/MediaBox [0 0 792 612]", 23), "el PDF, en Carta apaisada"); }
    /* guardar en ODT y DOCX y volver a abrir */
    struct dc_doc copia; CK(dc_copia(&copia, DM()) == 0, "copia");
    for (int v = 0; v < 2; v++) {
        const char *r = v ? "/usuario/Documentos/pagina.docx" : "/usuario/Documentos/pagina.odt";
        CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como"); selector_prueba_pon(&g_sel, r); tecla(13);
        char m[200]; int k = doc_abre(r, m, sizeof m); if (k == g_doc) { doc_cierra(k); k = doc_abre(r, m, sizeof m); }
        CK(k >= 0, m); if (k < 0) continue;
        struct dc_doc *e = doc_doc(k); struct dc_pag a, b; dc_pag_de(e, &a); dc_pag_de(&copia, &b);
        CK(dc_pag_igual(&a, &b), v ? "el DOCX vuelve con la pagina" : "el ODT vuelve con la pagina");
        int zonas = 1; for (int z = 0; z < DCZ_N; z++) { const struct dc_doc *x = e->zona[z], *y = copia.zona[z];
            if (dc_zona_vacia(x) != dc_zona_vacia(y) || (x && y && !dc_zona_vacia(x) && (x->np != y->np || strcmp(x->p[0].t, y->p[0].t) || x->p[0].alin != y->p[0].alin))) { zonas = 0; printf("  %s: zona %d\n", r, z); } }
        CK(zonas, v ? "el DOCX vuelve con el encabezado y los pies" : "el ODT vuelve con el encabezado y los pies");
    }
    dc_libera(&copia);
    /* Archivo > Configurar pagina; el menu del boton derecho dentro del encabezado */
    CK(menu(B_ARCHIVO, A_PAGINA) && g_menu == M_PAGINA, "Archivo > Configurar pagina");
    CK(pulsa(H_MENU_IT, A_PG_QUITA_CAB) && dc_zona_vacia(DM()->zona[DCZ_CAB]) && !g_menu, "quitar el encabezado");
    /* la orden textos */
    { static char o[4000];
      doc_cmd("pagina a5 vertical margenes 2 1,5 empieza 1 primera no", o, sizeof o);
      CK(PG().ancho == 8391 && PG().alto == 11906 && PG().sup == 1134 && PG().inf == 1134 && PG().izq == 850 && PG().der == 850 && PG().inicio == 1 && !PG().marcas, "textos pagina");
      CK(strstr(o, "P\303\241gina: A5, vertical. M\303\241rgenes (cm): arriba 2,00, abajo 2,00, izquierda 1,50, derecha 1,50.") != 0, o);
      doc_cmd("pie derecha P\303\241g. {pagina} de {paginas}", o, sizeof o);
      CK(!strcmp(texto_zona(DCZ_PIE, t), "P\303\241g. {P} de {N}") && DM()->zona[DCZ_PIE]->p[0].alin == DCA_DER && strstr(o, "Pie: P\303\241g. {pagina} de {paginas}"), "textos pie");
      doc_cmd("encabezado centro Memoria 2026", o, sizeof o); CK(!strcmp(texto_zona(DCZ_CAB, t), "Memoria 2026") && DM()->zona[DCZ_CAB]->p[0].alin == DCA_CENTRO, "textos encabezado");
      doc_cmd("pie quitar", o, sizeof o); CK(dc_zona_vacia(DM()->zona[DCZ_PIE]), "textos pie quitar");
      doc_cmd("pie numero", o, sizeof o); CK(!strcmp(texto_zona(DCZ_PIE, t), "{P}") && DM()->zona[DCZ_PIE]->p[0].alin == DCA_CENTRO, "textos pie numero");
      doc_cmd("pagina tabloide", o, sizeof o); CK(strstr(o, "No s\303\251 qu\303\251 es") != 0, "una pagina que no conoce");
      doc_cmd("deshacer", o, sizeof o); CK(dc_zona_vacia(DM()->zona[DCZ_PIE]), "textos deshacer"); }
    printf("test_docgui_440: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
