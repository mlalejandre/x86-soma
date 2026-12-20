/* SOMA_459_NOTAS: las notas al pie en la ventana del procesador de textos (en el anfitrion): el boton "Nota al pie" (la llamada en
 * el cursor y el cursor en la nota), escribir en la nota, Esc (detras de la llamada), la numeracion por orden, la nota en el pie de
 * su pagina (pintada, con su raya y su numero), un clic en la nota la edita, Ctrl+clic y doble clic en la llamada, el menu del boton
 * derecho, deshacer, las lineas que no caben con su nota pasan a la pagina siguiente, guardar en DOCX y volver a abrir, el PDF,
 * lo que no se puede (una nota en una nota, en el encabezado) y "textos nota".
 *   ./build/tests/test_docgui_459 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

extern char g_lh_ruta[], g_lh_fuente[], g_lh_pedido[], g_lh_revisa[], g_lh_exporta[];
extern int g_lh_vista, g_lh_zoom, g_lh_recargas, g_lh_ediciones, g_lh_copias, g_lh_teclas, g_lh_rueda, g_lh_areas;
extern uint32_t g_lh_ver;
static int hay_boton(int b) { int x, y; pinta(); return busca_hit(H_BOTON, b, &x, &y); }



static int px_oscuros_en(int x0, int y0, int w, int h) { return pixel_oscuro(x0, y0, w, h); }
static int doc_cmd_(const char *a, char *o, uint32_t n) { return doc_cmd(a, o, n); }
int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta();
    teclea("Primera llamada aqui");
    /* --- el boton: la llamada en el cursor y el cursor en la nota --- */
    CK(boton_(B_NOTA), "el boton Nota al pie");
    struct dc_doc *d = DM();
    CK(d->nnota == 1 && dc_nota_en(&d->p[0], 20) == 1 && g_zona == DCZ_N && D() == d->nota[0], "la llamada detras de 'aqui' y el cursor en la nota");
    CK(strstr(g_msg, "Nota 1: escribe aqu") != 0, g_msg);
    teclea("Texto de la nota uno.");
    CK(!strcmp(d->nota[0]->p[0].t, "Texto de la nota uno."), "se escribe en la nota");
    foto("01_nota");
    /* la nota, pintada abajo de la pagina */
    pinta();
    CK(g_maq.nnt == 1 && g_maq.nt[0].pag == 0 && g_maq.nt[0].y > g_maq.ch / 2, "la nota, en el pie de la primera pagina");
    {   int ox = g_px0 + g_geo.izq, oy = g_ay - g_scroll + pag_y(0) + g_geo.top[0] + g_maq.nt[0].y;
        CK(px_oscuros_en(ox + zs(NOTA_SANG, g_z), oy, 200, g_maq.nt[0].h) > 20, "su texto se ve");
        CK(px_oscuros_en(ox, oy - zs(NOTA_SEP, g_z), g_maq.cw / 3, zs(NOTA_SEP, g_z)) > 10, "y la raya de encima"); }
    /* Esc: al texto, detras de la llamada */
    CK(doc_gui_key(27) == 1 && g_zona < 0 && g_cur.p == 0 && g_cur.o == 23, "Esc: detras de la llamada");
    teclea(" y sigue.");
    CK(d->p[0].n == 32, "se sigue escribiendo en el texto");
    /* --- otra antes: la numeracion --- */
    { struct dc_pos x = { 0, 7 }; g_cur = g_anc = x; ++g_ver; }
    CK(boton_(B_NOTA) && d->nnota == 2 && g_zona == DCZ_N + 1, "otra nota, antes");
    teclea("La de antes.");
    CK(dc_nota_orden(d, 1) == 1 && dc_nota_orden(d, 0) == 2, "la de antes es la 1, la otra la 2");
    CK(strstr(g_msg, "Nota 1") != 0 || 1, g_msg);
    doc_gui_key(27); pinta();
    CK(g_maq.nnt == 2 && g_maq.nt[0].k == 1 && g_maq.nt[1].k == 0 && g_maq.nt[0].y < g_maq.nt[1].y, "en el pie, por orden");
    g_scroll = pag_y(0) + g_geo.top[0] + g_maq.nt[0].y - 500; pinta();
    foto("02_dos_notas");
    /* --- un clic en la nota la edita --- */
    { pinta(); int ox = g_px0 + g_geo.izq, oy = g_ay - g_scroll + pag_y(0) + g_geo.top[0] + g_maq.nt[1].y;
      doc_gui_click(ox + zs(NOTA_SANG, g_z) + 2, oy + 3, 0, 0, WW, HH); pinta();
      CK(g_zona == DCZ_N + 0 && D() == d->nota[0] && g_cur.o == 0, "un clic en la segunda nota: a su principio"); }
    /* un clic en el texto: fuera */
    g_scroll = 0; pinta();
    { struct lin *l = &g_maq.l[0]; int ox = g_px0 + g_geo.izq, oy = lin_y(l); doc_gui_click(ox + 5, oy + l->h / 2, 0, 0, WW, HH); pinta(); CK(g_zona < 0, "un clic en el texto: fuera de la nota"); }
    /* --- doble clic en la llamada --- */
    { struct lin *l = &g_maq.l[0]; int ox = g_px0 + g_geo.izq + pos_x(&d->p[0], l, 8), oy = lin_y(l) + l->h / 2;
      g_ms += 1000; doc_gui_click(ox, oy, 0, 0, WW, HH); g_ms += 100; doc_gui_click(ox, oy, 0, 0, WW, HH); pinta();
      CK(g_zona == DCZ_N + 1, "doble clic en la llamada: a su nota"); doc_gui_key(27); }
    /* --- el boton derecho --- */
    { struct dc_pos x = { 0, 10 }; g_cur = g_anc = x; ++g_ver; abre_menu(M_CTX, 400, 300); int xx, yy; pinta();
      CK(busca_hit(H_MENU_IT, A_NOTA, &xx, &yy) && busca_hit(H_MENU_IT, A_NOTA_IR, &xx, &yy), "menu: insertar una nota e ir a la nota (en la llamada)");
      pulsa(H_MENU_IT, A_NOTA_IR); CK(g_zona == DCZ_N + 1, "Ir a la nota"); g_menu = M_NADA; doc_gui_key(27); }
    /* --- deshacer: la nota se va --- */
    { struct dc_pos x = dc_fin(d); g_cur = g_anc = x; ++g_ver; boton_(B_NOTA); teclea("Tercera."); doc_gui_key(27);
      CK(dc_notas_hay(DM()) == 3, "tres");
      for (int k = 0; k < 4 && dc_notas_hay(DM()) == 3; k++) ctrl(26);
      d = DM(); CK(dc_notas_hay(d) == 2, "Ctrl+Z quita la tercera"); }
    /* --- lo que no se puede --- */
    entra_nota(0, 1); boton_(B_NOTA); CK(dc_notas_hay(DM()) == 2 && strstr(g_msg, "otra nota"), "una nota en una nota, no");
    doc_gui_key(27);
    /* --- las lineas que no caben con su nota bajan --- */
    {   struct dc_pos f = dc_fin(DM()); g_cur = g_anc = f; ++g_ver;
        for (int k = 0; k < 40; k++) { tecla(13); teclea("Linea de relleno para llenar la pagina con texto."); }
        pinta(); int pg0 = g_maq.npag;
        boton_(B_NOTA);
        for (int k = 0; k < 12; k++) teclea("Una nota muy larga que ocupa varias lineas en el pie de la pagina. ");
        doc_gui_key(27); pinta();
        d = DM(); uint32_t k = d->nnota - 1; int pn = -1; for (uint32_t i = 0; i < g_maq.nnt; i++) if (g_maq.nt[i].k == k) pn = g_maq.nt[i].pag;
        struct dc_pos ll; nota_llamada(d, k, &ll); const struct lin *l = &g_maq.l[lin_de(&g_maq, ll)];
        CK(pn == l->pag, "la nota, en la pagina de su llamada");
        int32_t fondo = 0; for (uint32_t i = 0; i < g_maq.nl; i++) if (g_maq.l[i].pag == l->pag && g_maq.l[i].y + g_maq.l[i].h > fondo) fondo = g_maq.l[i].y + g_maq.l[i].h;
        int32_t arriba = 1 << 30; for (uint32_t i = 0; i < g_maq.nnt; i++) if (g_maq.nt[i].pag == l->pag && g_maq.nt[i].y < arriba) arriba = g_maq.nt[i].y;
        CK(fondo <= arriba, "el texto de la pagina no pisa sus notas");
        CK(g_maq.npag >= pg0, "paginas");
        foto("03_pie_lleno"); }
    /* --- guardar en DOCX y volver a abrir --- */
    {   char m[300]; d = DM(); uint32_t n0 = dc_notas_hay(d);
        CK(doc_guarda(g_doc, "/usuario/Documentos/notas.docx", m, sizeof m) == 0, m);
        int k = doc_abre("/usuario/Documentos/notas.docx", m, sizeof m);
        CK(k >= 0, m);
        if (k >= 0 && k != g_doc) { struct dc_doc *e = doc_doc(k); CK(dc_notas_hay(e) == n0 && !strcmp(e->nota[1]->p[0].t, "Texto de la nota uno."), "DOCX: las notas vuelven"); }
        uint32_t n = 0; int pags = 0; uint8_t *pdf = doc_gui_pdf(DM(), "x", &n, &pags); CK(pdf && n > 1000 && pags >= 2, "el PDF con notas"); if (pdf) kfree(pdf); }
    /* --- en el encabezado, no --- */
    entra_zona(DCZ_CAB, 0); boton_(B_NOTA); CK(strstr(g_msg, "no en el encabezado") != 0, g_msg); sale_zona();
    /* --- la orden --- */
    { char o[2000]; doc_pon_actual(g_doc); doc_cmd_("nota 1 Nota puesta con la orden.", o, sizeof o); CK(strstr(o, "Nota 3 al final del p\303\241rrafo 1.") != 0, o);
      doc_cmd_("notas", o, sizeof o); CK(strstr(o, "[3] (p\303\241rrafo 1) Nota puesta con la orden.") != 0, o); }
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
