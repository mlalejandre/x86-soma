/* SOMA_455_VINCULOS: los vinculos en la ventana del procesador de textos, pintada en el anfitrion: Ctrl+K y el boton Vinculo
 * (insertar con o sin texto elegido, editar, cambiar el texto con su formato, quitar), azul y subrayado, escribir detras no lo
 * alarga y dentro si, las direcciones y los correos se convierten al escribir (y Ctrl+Z lo deshace), Ctrl+clic y el menu del boton
 * derecho (abrir, copiar la direccion, quitar), solo se abren http, https y mailto, el pie y el PDF con sus zonas que se pulsan.
 *   ./build/tests/test_docgui_455 [CARPETA]   (con carpeta: guarda capturas PNG) */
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
static int azul_bajo(uint32_t p, const char *w)                     /* pixeles azules (el de los vinculos) en esa palabra */
{
    uint32_t o = busca_txt(p, w); if (o == 0xFFFFFFFFu) return -1;
    int x0, y0, h0, x1, y1, h1; xy_de(p, o, &x0, &y0, &h0); xy_de(p, o + (uint32_t)strlen(w), &x1, &y1, &h1);
    return px_color(x0, y0, x1 - x0, h0 + 6, 0x0563C1u, 60);
}
static void clic_en(uint32_t p, const char *w, int con_ctrl, int derecho)
{
    uint32_t o = busca_txt(p, w); int x0, y0, h0, x1, y1, h1; xy_de(p, o, &x0, &y0, &h0); xy_de(p, o + (uint32_t)strlen(w), &x1, &y1, &h1);
    g_ms += 2000;
    if (derecho) { g_anc = g_cur; doc_gui_mouse((x0 + x1) / 2, y0 + h0 / 2, 0, 0, WW, HH, 0, 0, 1); }
    else { g_ctrl = con_ctrl; doc_gui_click((x0 + x1) / 2, y0 + h0 / 2, 0, 0, WW, HH); g_ctrl = 0; }
    pinta();
}
static uint16_t ENL(uint32_t p, uint32_t o) { return dc_atr_de(D(), D()->p[p].f[o])->enl; }
static char *texto(uint32_t p) { static char b[4096]; const struct dc_par *q = &D()->p[p]; uint32_t n = q->n < 4000 ? q->n : 4000; memcpy(b, q->t, n); b[n] = 0; return b; }
static void al_final(void) { g_cur.p = g_anc.p = D()->np - 1; g_cur.o = g_anc.o = D()->p[g_cur.p].n; g_menu = M_NADA; ++g_ver; pinta(); }
static void barra_escribe(const char *s) { for (; *s; s++) doc_gui_key(*s); }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta();
    /* --- Ctrl+K sin nada elegido: la direccion, y el texto es ella misma --- */
    teclea("Mira "); ctrl(11);
    CK(g_barra == BA_VINCULO && g_foco == F_BARRA && !g_vin_edita, "Ctrl+K abre la barra del vinculo (en la direccion)");
    foto("01_barra");
    barra_escribe("www.soma.es"); tecla(13); pinta();
    CK(g_barra == BA_NADA && !strcmp(texto(0), "Mira www.soma.es"), "sin texto: se escribe la direccion");
    CK(ENL(0, 5) && !strcmp(dc_url(ENL(0, 5)), "https://www.soma.es") && ENL(0, 15) == ENL(0, 5) && !ENL(0, 4), "y es un vinculo a https://www.soma.es");
    CK(azul_bajo(0, "www.soma.es") > 30, "azul y subrayado");
    /* escribir detras no lo alarga */
    teclea(" y mas"); CK(!ENL(0, 16) && !ENL(0, 18), "escribir detras: sin vinculo");
    g_cur.o = g_anc.o = 9; teclea("X"); CK(ENL(0, 9) == ENL(0, 5), "dentro: sigue siendo vinculo");
    ctrl(26); al_final();                                             /* (la X y "mas" son el mismo paso) */
    CK(!strcmp(texto(0), "Mira www.soma.es y "), "Ctrl+Z quita la X");
    teclea("mas");
    /* --- con texto elegido --- */
    tecla(13); teclea("Escribe a la oficina hoy."); { uint32_t o = busca_txt(1, "la oficina"); g_anc.p = g_cur.p = 1; g_anc.o = o; g_cur.o = o + 10; }
    pinta(); CK(pulsa(H_BOTON, B_VINCULO), "el boton Vinculo");
    CK(g_barra == BA_VINCULO && !strcmp(g_bbarra2, "la oficina"), "el texto elegido, en la barra");
    barra_escribe("oficina@soma.es"); tecla(13); pinta();
    CK(!strcmp(texto(1), "Escribe a la oficina hoy.") && !strcmp(dc_url(ENL(1, 10)), "mailto:oficina@soma.es") && !ENL(1, 8) && !ENL(1, 20), "el texto, igual, y vinculo al correo");
    foto("02_vinculos");
    /* --- el pie y Ctrl+clic --- */
    g_ms += 20000; g_msg[0] = 0; g_cur.p = g_anc.p = 1; g_cur.o = g_anc.o = 14; ++g_ver; pinta();
    { int hx, hy; CK(busca_hit(H_MENU_IT, A_VIN_ABRE, &hx, &hy), "el pie dice el vinculo del cursor (y se pulsa)"); }
    clic_en(0, "soma.es", 1, 0);
    { const char *u = doc_gui_url_pendiente(); CK(u && !strcmp(u, "https://www.soma.es"), "Ctrl+clic: pide abrir la direccion"); CK(!doc_gui_url_pendiente(), "una sola vez"); }
    clic_en(0, "soma.es", 0, 0); CK(!doc_gui_url_pendiente(), "un clic sin Ctrl solo pone el cursor");
    /* --- solo http, https y mailto --- */
    al_final(); tecla(13); teclea("peligro"); { uint32_t p = D()->np - 1; dc_pon(D(), (struct dc_pos){ p, 0 }, (struct dc_pos){ p, 7 }, DCC_ENL, dc_url_id("javascript:alert(1)", 19)); }
    pinta(); clic_en(D()->np - 1, "peligro", 1, 0);
    CK(!doc_gui_url_pendiente() && g_msg_err, "javascript: no se abre");
    /* --- el menu del boton derecho --- */
    clic_en(1, "oficina", 0, 1);
    CK(g_menu == M_CTX && g_mi[0].id == A_VIN_ABRE && g_mi[1].id == A_VINCULO && g_mi[2].id == A_VIN_COPIA && g_mi[3].id == A_VIN_QUITA, "el menu: abrir, editar, copiar, quitar");
    foto("03_menu");
    CK(pulsa(H_MENU_IT, A_VIN_COPIA) && !strcmp(g_clip, "oficina@soma.es"), "copiar la direccion (sin mailto:)");
    clic_en(1, "oficina", 0, 1); pulsa(H_MENU_IT, A_VIN_ABRE);
    { const char *u = doc_gui_url_pendiente(); CK(u && !strcmp(u, "mailto:oficina@soma.es"), "abrir desde el menu"); }
    /* --- editar: la direccion, y el texto con su formato --- */
    g_cur.p = g_anc.p = 0; g_cur.o = g_anc.o = 8; ctrl(11);
    CK(g_barra == BA_VINCULO && g_vin_edita && !strcmp(g_bbarra, "https://www.soma.es") && !strcmp(g_bbarra2, "www.soma.es"), "Ctrl+K dentro de un vinculo: para editarlo");
    foto("04_editar");
    tf_set(&g_tbarra, "https://soma.es/docs"); tecla(13); pinta();
    CK(!strcmp(dc_url(ENL(0, 6)), "https://soma.es/docs") && !strcmp(texto(0), "Mira www.soma.es y mas"), "la direccion cambiada, el texto igual");
    { uint32_t o = busca_txt(0, "www"); dc_formato(D(), (struct dc_pos){ 0, o }, (struct dc_pos){ 0, o + 11 }, DCF_B, 1); }
    g_cur.p = g_anc.p = 0; g_cur.o = g_anc.o = 7; ctrl(11); g_foco = F_BARRA2; tf_set(&g_tbarra2, "la ayuda"); tecla(13); pinta();
    CK(!strcmp(texto(0), "Mira la ayuda y mas") && ENL(0, 5) && ENL(0, 12) == ENL(0, 5) && !ENL(0, 13) && (AT(0, 6)->fl & DCF_B), "el texto cambiado, con su negrita y su vinculo");
    ctrl(26); CK(!strcmp(texto(0), "Mira www.soma.es y mas"), "Ctrl+Z lo deshace");
    ctrl(25);
    /* quitar desde la barra y desde el menu */
    g_cur.p = g_anc.p = 0; g_cur.o = g_anc.o = 7; ctrl(11); CK(pulsa(H_BARRA_ALT, 1), "Quitar vinculo, en la barra");
    CK(!ENL(0, 6) && !strcmp(texto(0), "Mira la ayuda y mas"), "quitado (el texto se queda)");
    clic_en(1, "oficina", 0, 1); pulsa(H_MENU_IT, A_VIN_QUITA); CK(!ENL(1, 12), "quitado desde el menu");
    ctrl(26); CK(ENL(1, 12), "y Ctrl+Z lo devuelve");
    /* --- al escribir: direcciones y correos --- */
    al_final(); tecla(13); teclea("Visita www.ejemplo.com, o (https://x.es/a?b=1). Correo: pepe@correo.es"); tecla(13); pinta();
    { uint32_t p = D()->np - 2; uint32_t o1 = busca_txt(p, "www"), o2 = busca_txt(p, "https"), o3 = busca_txt(p, "pepe");
      CK(ENL(p, o1) && !strcmp(dc_url(ENL(p, o1)), "https://www.ejemplo.com") && !ENL(p, o1 + 15), "www.ejemplo.com, sin la coma");
      CK(ENL(p, o2) && !strcmp(dc_url(ENL(p, o2)), "https://x.es/a?b=1") && !ENL(p, o2 - 1) && !ENL(p, o2 + 18), "https://..., sin el parentesis ni el punto");
      CK(ENL(p, o3) && !strcmp(dc_url(ENL(p, o3)), "mailto:pepe@correo.es"), "el correo, al pulsar Intro"); }
    teclea("www.algo.es "); { uint32_t p = D()->np - 1; CK(ENL(p, 0), "al pulsar espacio"); ctrl(26); pinta(); CK(!ENL(p, 0) && !strcmp(texto(p), "www.algo.es "), "Ctrl+Z quita el vinculo y deja lo escrito"); }
    al_final(); teclea("nada.raro hola "); { uint32_t p = D()->np - 1; CK(!ENL(p, busca_txt(p, "nada")), "lo que no es web ni correo, no"); }
    foto("05_al_escribir");
    /* --- el PDF: zonas que se pulsan --- */
    { uint32_t n = 0; int pags = 0; uint8_t *pdf = doc_gui_pdf(DM(), "Vinculos", &n, &pags);
      CK(pdf && n > 1000, "el PDF");
      int links = 0; for (uint32_t i = 0; pdf && i + 14 < n; i++) if (!memcmp(pdf + i, "/Subtype /Link", 14)) links++;
      CK(links >= 4, "con sus vinculos (anotaciones /Link)");
      const char *hx = "<68747470733A2F2F7777772E656A656D706C6F2E636F6D>";   /* https://www.ejemplo.com */
      int hay = 0; for (uint32_t i = 0; pdf && i + strlen(hx) < n; i++) if (!memcmp(pdf + i, hx, strlen(hx))) hay = 1;
      CK(hay, "y su direccion");
      int js = 0; const char *hj = "<6A617661"; for (uint32_t i = 0; pdf && i + 9 < n; i++) if (!memcmp(pdf + i, hj, 9)) js = 1;
      CK(!js, "javascript: no va al PDF");
      if (pdf) kfree(pdf); }
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
