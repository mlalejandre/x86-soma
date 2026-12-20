/* SOMA_458_CONVIERTE: convertir entre el documento editable y el maquetado en la ventana del procesador de textos (en el anfitrion,
 * con el maquetador de mentira de tests/stubs_textos/layout_host.c): Archivo > Maquetar en HTML / LaTeX (el archivo junto al
 * documento, con las imagenes aparte en LaTeX, y la vista de maquetacion), "Maquetar el editable", "Convertir en editable" (boton
 * y menu) con las imagenes de al lado, los nombres que no chocan, abrir un .html con la orden y los avisos.
 *   ./build/tests/test_docgui_458 [CARPETA]   (con carpeta: guarda capturas PNG) */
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


static const uint8_t PNG[] = {   /* 2x2 */
    0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x08,0x02,0x00,0x00,0x00,0xFD,0xD4,0x9A,
    0x73,0x00,0x00,0x00,0x13,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xC0,0xC0,0x00,0x21,0xFE,0xFF,0x67,0x00,0x00,0x1F,0xEF,0x04,0xFC,0x04,0x21,0x2B,0xA4,
    0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82 };
static const char *archivo(const char *n) { int i = busca_f(n); return i < 0 ? 0 : F[i].d; }
static int img_en_doc(const struct dc_doc *d, int32_t *ancho)
{
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t o = 0; o < d->p[i].n; o++) { int k = dc_img_en(&d->p[i], o); if (k) { if (ancho) *ancho = d->img[k - 1].ancho; return 1; } }
    return 0;
}
int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta();
    teclea("Informe solar\nTexto con ");
    dc_estilo(D(), 0, 0, DCE_T1);
    { struct dc_pos a = dc_fin(D()); dc_inserta(D(), a, "negrita", 7, 0); struct dc_pos b = dc_fin(D()); dc_formato(D(), a, b, DCF_B, 1); dc_inserta(D(), b, ".", 1, 0); }
    ++g_ver; pinta();
    int ed = g_doc;
    /* --- Archivo > Maquetar en HTML: el archivo junto al documento y la vista de maquetacion --- */
    CK(menu(B_ARCHIVO, A_EXP_HTML), "Archivo > Maquetar en HTML (.html)");
    const char *h = archivo("/usuario/Documentos/Documento.html");
    CK(h && strstr(h, "<h1 id=\"Informe%20solar\">Informe solar</h1>") && strstr(h, "<p>Texto con <strong>negrita</strong>.</p>"), "el HTML, junto al documento");
    CK(g_maqv && !strcmp(g_lh_ruta, "/usuario/Documentos/Documento.html"), "y en la vista de maquetacion");
    CK(strstr(g_msg, "Exportado a HTML: /usuario/Documentos/Documento.html") != 0 && !g_msg_err, g_msg);
    CK(!strcmp(doc_ruta(ed), "/usuario/Documentos/Documento.docx"), "el documento editable sigue siendo el suyo (.docx)");
    foto("01_maquetado_html");
    CK(hay_boton(B_MQ_EDITABLE) && hay_boton(B_MQ_DESDE), "en la vista: Convertir en editable y Maquetar el editable");
    CK(pulsa(H_BOTON, B_MQ_VUELVE) && !g_maqv, "vuelve al editable");
    /* --- con una imagen, en LaTeX: la imagen aparte --- */
    { int k = dc_img_nueva(D(), PNG, sizeof PNG, 1134, 1134); struct dc_pos z = dc_fin(D()); dc_inserta_img(D(), z, k, 0); doc_toca(g_doc); ++g_ver; }
    CK(menu(B_ARCHIVO, A_EXP_TEX), "Archivo > Maquetar en LaTeX (.tex)");
    const char *t = archivo("/usuario/Documentos/Documento.tex");
    CK(t && strstr(t, "\\section*{Informe solar}") && strstr(t, "Texto con \\textbf{negrita}.") && strstr(t, "\\includegraphics[width=20mm]{Documento-img1.png}"), "el LaTeX");
    { const char *im = archivo("/usuario/Documentos/Documento-img1.png"); CK(im && !memcmp(im, PNG, 8), "la imagen, aparte, junto al .tex"); }
    CK(g_maqv && !strcmp(g_lh_ruta, "/usuario/Documentos/Documento.tex") && strstr(g_msg, "(y 1 imagen aparte)"), g_msg);
    /* --- Convertir en editable (boton): un documento nuevo, sin guardar, con las imagenes de al lado --- */
    vfs_write("/usuario/Documentos/grafica.png", (const char *)PNG, sizeof PNG);
    static const char TEX[] = "\\documentclass{article}\\title{Energ\\'ia}\\begin{document}\\maketitle\\section{Datos}Texto $x^2$.\n\n\\includegraphics[width=5cm]{grafica.png}\n\\end{document}\n";
    doc_gui_maquetado_fuente(TEX, sizeof TEX - 1, "/usuario/Documentos/articulo.tex"); pinta();
    foto("02_convertir");
    CK(pulsa(H_BOTON, B_MQ_EDITABLE), "Convertir en editable");
    CK(!g_maqv && g_doc != ed && D(), "un documento editable nuevo, en la ventana");
    CK(D()->p[0].estilo == DCE_T1 && D()->p[0].alin == DCA_CENTRO && !memcmp(D()->p[0].t, "Energ\303\255a", 8), "el titulo");
    CK(D()->np >= 3 && D()->p[1].estilo == DCE_T1 && !memcmp(D()->p[1].t, "Datos", 5), "la seccion");
    { int32_t an = 0; CK(img_en_doc(D(), &an) && an == 2834, "la imagen de al lado, con su ancho (5 cm)"); }
    CK(!strcmp(doc_ruta(g_doc), "/usuario/Documentos/articulo.docx") && doc_cambiado(g_doc), "se llama articulo.docx y esta sin guardar");
    CK(strstr(g_msg, "LaTeX convertido en un documento editable: articulo.docx (sin guardar).") != 0, g_msg);
    foto("03_editable");
    int conv1 = g_doc;
    /* --- otra vez (menu Archivo de la vista): otro nombre --- */
    pulsa(H_BOTON, B_ARCHIVO); CK(pulsa(H_MENU_IT, A_MAQV) && g_maqv, "vuelve a la vista");
    pulsa(H_BOTON, B_ARCHIVO); CK(pulsa(H_MENU_IT, A_MQ_EDITABLE) && !g_maqv && g_doc != conv1, "Archivo > Convertir en documento editable");
    CK(!strcmp(doc_ruta(g_doc), "/usuario/Documentos/articulo-2.docx"), doc_ruta(g_doc));
    /* --- un HTML --- */
    static const char HT[] = "<html><body><h2>Hola</h2><p>Un <em>texto</em>.</p><ul><li>a</li></ul></body></html>";
    doc_gui_maquetado_fuente(HT, sizeof HT - 1, "/workspace/web.html");
    CK(pulsa(H_BOTON, B_MQ_EDITABLE) && D()->p[0].estilo == DCE_T2 && D()->p[2].estilo == DCE_VINETA && !strcmp(doc_ruta(g_doc), "/workspace/web.docx"), "un HTML convertido");
    CK(strstr(g_msg, "HTML convertido") != 0, g_msg);
    /* --- Maquetar el editable (boton de la vista) --- */
    pulsa(H_BOTON, B_MAQUETA);
    CK(pulsa(H_BOTON, B_MQ_DESDE) && g_maqv && !strcmp(g_lh_ruta, "/workspace/web.html"), "Maquetar el editable: su HTML");
    pulsa(H_BOTON, B_MQ_VUELVE);
    /* --- la orden: abrir un .html lo convierte --- */
    vfs_write("/usuario/Documentos/nota.html", "<h1>Nota</h1><p>x</p>", 21);
    { char m[300]; int k = doc_abre("/usuario/Documentos/nota.html", m, sizeof m); CK(k >= 0 && doc_doc(k)->p[0].estilo == DCE_T1 && !strcmp(doc_ruta(k), "/usuario/Documentos/nota.docx") && strstr(m, "HTML convertido"), m); }
    /* --- sin maquetado: lo dice --- */
    g_lh_fuente[0] = 0; a_editable(); CK(g_msg_err && strstr(g_msg, "No hay ning\303\272n documento maquetado"), g_msg);
    /* --- un LaTeX que no se puede leer de verdad no rompe nada: queda lo que se entiende --- */
    doc_gui_maquetado_fuente("\\begin{itemize}\\item{", 21, "/tmp/roto.tex");
    CK(pulsa(H_BOTON, B_MQ_EDITABLE) && !g_maqv && D(), "un LaTeX roto: se convierte lo que hay");
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
