/* SOMA_445_IMAGENES: las imagenes en la ventana del procesador de textos, pintada en el anfitrion (el decodificador, de mentira:
 * cada imagen sale roja): el boton Imagen y su barra con las imagenes que hay, insertar (elegida y a 96 ppp, sin pasar del ancho del
 * texto; el cursor detras), la linea crece, se pinta en su sitio, un clic la elige, arrastrar su esquina (con su proporcion), el menu del boton
 * derecho (25, 50, 100 % y su tamano), escribir encima la quita y deshacer la devuelve, copiar y pegar, lo que no es una imagen,
 * el PDF, y guardar en ODT y DOCX y volver a abrir con las imagenes.
 *   ./build/tests/test_docgui_445 [CARPETA]   (con carpeta: guarda capturas PNG) */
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
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }

#include "../src/apps/doc_gui.c"          /* incluida: la prueba pulsa las zonas de verdad (g_hit) y mira el estado */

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

static const uint8_t PNG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 1, 44, 0, 0, 0, 200, 8, 2, 0, 0, 0, 1, 2, 3, 4 };   /* 300 x 200 */
static const uint8_t GRANDE[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 7, 208, 0, 0, 3, 232, 8, 2, 0, 0, 0, 1, 2, 3, 4 };   /* 2000 x 1000 */
static int img_en_cur(void) { struct dc_pos a, b; if (!sel(&a, &b) || b.o != a.o + 3) return -1; return dc_img_en(&D()->p[a.p], a.o) - 1; }
static int rojo(const struct imgpos *q) { return px_color(q->x + 1, q->y + 1, q->w - 2, q->h - 2, 0xE11D48, 8); }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    vfs_write("/usuario/Documentos/foto.png", (const char *)PNG, sizeof PNG);
    vfs_write("/usuario/Documentos/panorama.png", (const char *)GRANDE, sizeof GRANDE);
    vfs_write("/usuario/Documentos/nota.png", "esto no es un PNG", 17);
    doc_gui_init(); pinta();
    CK(D() && g_z == 100, "ventana al 100 %");
    teclea("Texto antes ");
    /* el boton Imagen: la barra con las imagenes que hay */
    CK(boton_(B_IMAGEN) && g_barra == BA_IMAGEN && g_nsug >= 2, "el boton Imagen abre la barra con las imagenes de la carpeta");
    { int hay = 0; for (int i = 0; i < g_nsug; i++) if (strstr(g_sug[i], "foto.png")) hay = 1; CK(hay, "foto.png, entre ellas"); }
    foto("445_01_barra");
    int s = -1; for (int i = 0; i < g_nsug; i++) if (strstr(g_sug[i], "foto.png")) s = i;
    CK(s >= 0 && pulsa(H_SUG, s), "un clic en ella");
    CK(!g_barra && D()->nimg == 1 && img_en_cur() < 0 && g_cur.o == 15 && D()->img[0].ancho == 4500 && D()->img[0].alto == 3000, "insertada en el cursor (que queda detras), a 96 ppp (300 px = 4500 twips)");
    teclea(" y despues.");
    CK(!strncmp(D()->p[0].t, "Texto antes ", 12) && dc_img_en(&D()->p[0], 12) == 1 && !strcmp(D()->p[0].t + 15, " y despues."), "escribir sigue detras de ella");
    pinta();
    { const struct lin *l = &g_maq.l[g_maq.l0[0]]; int ih = img_h(&D()->img[0], g_z);
      CK(l->h > ih && l->asc > ih, "la linea crece para la imagen (que apoya en la base)");
      CK(g_nimgpos == 1 && g_imgpos[0].w == img_w(&D()->img[0], g_z) && g_imgpos[0].h == ih, "se pinta una, de su tamano");
      CK(rojo(&g_imgpos[0]) > (g_imgpos[0].w - 2) * (g_imgpos[0].h - 2) * 9 / 10, "y se ve (lo que da el decodificador)"); }
    foto("445_02_imagen");
    /* un clic en ella la elige; su esquina */
    { struct imgpos q = g_imgpos[0]; clic(q.x + q.w / 2, q.y + q.h / 2); }
    CK(img_en_cur() == 0, "un clic en la imagen la elige");
    { int x, y; CK(busca_hit(H_IMG_ASA, 0, &x, &y), "elegida, se ve su esquina");
      doc_gui_click(x, y, 0, 0, WW, HH); doc_gui_mouse(x + 60, y + 10, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x + 60, y + 10, 0, 0, WW, HH, 0, 0, 0); pinta();
      CK(D()->img[0].ancho == 4500 + 900 && D()->img[0].alto == 3600, "arrastrar la esquina 60 px: 900 twips mas, con su proporcion");
      CK(busca_hit(H_IMG_ASA, 0, &x, &y), "la esquina, en su sitio nuevo");
      doc_gui_click(x, y, 0, 0, WW, HH); doc_gui_mouse(x + 2000, y, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x + 2000, y, 0, 0, WW, HH, 0, 0, 0); pinta();
      CK(D()->img[0].ancho == ancho_texto_tw(), "no pasa del ancho del texto");
      ctrl(26); CK(D()->img[0].ancho == 5400, "deshacer"); }
    foto("445_03_esquina");
    /* el menu del boton derecho */
    { struct imgpos q = g_imgpos[0]; doc_gui_mouse(q.x + 4, q.y + 4, 0, 0, WW, HH, 0, 0, 1); }
    CK(g_menu == M_CTX && img_en_cur() == 0, "boton derecho en la imagen");
    { int hay = 0; for (int i = 0; i < g_nmi; i++) if (g_mi[i].id == A_IMG_50) hay = 1; CK(hay, "con sus tamanos"); }
    CK(pulsa(H_MENU_IT, A_IMG_50) && D()->img[0].ancho == ancho_texto_tw() / 2 && D()->img[0].alto == (int32_t)((int64_t)D()->img[0].ancho * 2 / 3), "la mitad del ancho del texto");
    CK(boton_(B_IMAGEN) && g_menu == M_CTX && pulsa(H_MENU_IT, A_IMG_ORIG) && D()->img[0].ancho == 4500, "el boton Imagen con una elegida: su menu (su tamano)");
    /* escribir encima la quita; deshacer la devuelve */
    teclea("Z");
    CK(!dc_img_en(&D()->p[0], 12) && D()->p[0].t[12] == 'Z', "escribir con la imagen elegida la quita");
    ctrl(26); CK(dc_img_en(&D()->p[0], 12) == 1, "deshacer la devuelve");
    /* copiar y pegar */
    { struct dc_pos a = { 0, 12 }, b = { 0, 15 }; g_anc = a; g_cur = b; ++g_ver;
      doc_gui_clip_op(CLIP_OP_COPY); mueve_a(dc_fin(D()), 0); doc_gui_clip_op(CLIP_OP_PASTE); }
    CK(D()->nimg == 2 && D()->img[1].dat == D()->img[0].dat && dc_img_en(&D()->p[0], D()->p[0].n - 3) == 2, "copiar y pegar: otra, con los mismos bytes");
    pinta(); CK(g_nimgpos == 2, "y se pintan las dos");
    /* una grande: al ancho del texto; lo que no es una imagen */
    tecla(13);
    CK(boton_(B_IMAGEN), "otra");
    tf_set(&g_tbarra, "/usuario/Documentos/panorama.png"); tecla(13);
    CK(D()->nimg == 3 && D()->img[2].ancho == ancho_texto_tw() && D()->img[2].alto == ancho_texto_tw() / 2, "una de 2000 px: al ancho del texto, con su proporcion");
    { uint32_t ni = D()->nimg; CK(boton_(B_IMAGEN), "y otra"); tf_set(&g_tbarra, "/usuario/Documentos/nota.png"); tecla(13);
      CK(D()->nimg == ni && g_msg_err && g_barra == BA_IMAGEN, "lo que no es una imagen: un aviso, y nada mas");
      tf_set(&g_tbarra, "/usuario/Documentos/no-existe.png"); tecla(13); CK(D()->nimg == ni && g_msg_err, "una que no esta, tampoco");
      tecla(27); }
    pinta(); foto("445_04_varias");
    /* el PDF */
    CK(boton_(B_PDF), "PDF");
    { int i = busca_f("/usuario/Documentos/Documento.pdf"); int pg = 0; if (i >= 0) for (uint32_t k = 0; k + 10 < F[i].n; k++) if (!memcmp(F[i].d + k, "/Type /Page", 11) && F[i].d[k + 11] != 's') pg++;
      CK(i >= 0 && pg == g_maq.npag, "el PDF con las mismas paginas"); }
    /* guardar en ODT y DOCX y volver a abrir */
    struct dc_doc copia; CK(dc_copia(&copia, DM()) == 0, "copia");
    for (int v = 0; v < 2; v++) {
        const char *r = v ? "/usuario/Documentos/fotos.docx" : "/usuario/Documentos/fotos.odt";
        CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como"); tf_set(&g_tbarra, r); tecla(13);
        char m[200]; int k = doc_abre(r, m, sizeof m); if (k == g_doc) { doc_cierra(k); k = doc_abre(r, m, sizeof m); }
        CK(k >= 0, m); if (k < 0) continue;
        struct dc_doc *e = doc_doc(k); dc_img_limpia(&copia);
        int igual = e->nimg == copia.nimg && e->np == copia.np;
        for (uint32_t i = 0; igual && i < e->nimg; i++) if (e->img[i].ancho != copia.img[i].ancho || e->img[i].alto != copia.img[i].alto || e->img[i].dat->n != copia.img[i].dat->n || memcmp(e->img[i].dat->b, copia.img[i].dat->b, e->img[i].dat->n)) igual = 0;
        for (uint32_t i = 0; igual && i < e->np; i++) if (e->p[i].n != copia.p[i].n || memcmp(e->p[i].t, copia.p[i].t, e->p[i].n)) { igual = 0; printf("  %s: parrafo %u\n", r, i); }
        CK(igual, v ? "el DOCX vuelve con sus imagenes" : "el ODT vuelve con sus imagenes");
    }
    dc_libera(&copia);
    img_olvida();
    printf("test_docgui_445: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
