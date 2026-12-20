/* SOMA_457_MAQUETA: el Maquetador dentro del procesador de textos (la ventana, en el anfitrion, con un maquetador de mentira que
 * apunta lo que se le pide: tests/stubs_textos/layout_host.c): el boton Maquetacion, crear con IA (el tipo y la descripcion), el
 * documento que llega, sus botones (Documento/Fuente, zoom, recargar, editar, copiar, PDF, HTML, revisar), teclas, rueda,
 * portapapeles, el menu Archivo en las dos vistas, abrir un .tex o .html, Esc, la vista en vivo y el aviso sin descripcion.
 *   ./build/tests/test_docgui_457 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta();
    teclea("Un documento editable.");
    /* --- el boton Maquetacion: la vista del documento maquetado, sin ninguno --- */
    CK(pulsa(H_BOTON, B_MAQUETA) && g_maqv, "el boton Maquetacion abre la vista de maquetacion");
    CK(hay_boton(B_MQ_CREA) && hay_boton(B_MQ_VUELVE) && !hay_boton(B_MQ_PDF) && !hay_boton(B_NEGRITA), "sin documento: crear con IA y volver (ni PDF ni la barra de formato)");
    CK(g_lh_areas > 0, "la zona del maquetador se pinta");
    foto("01_vacia");
    /* --- crear con IA: el tipo y la descripcion van al agente de documentos --- */
    CK(pulsa(H_BOTON, B_MQ_CREA) && g_barra == BA_CREA && !g_bbarra[0], "la barra de crear, vacia");
    teclea("energia solar para el ayuntamiento");
    CK(pulsa(H_CHIP, 100), "el tipo: Informe");
    CK(!strcmp(g_bbarra, "Un informe sobre energia solar para el ayuntamiento"), g_bbarra);
    foto("02_crear");
    tecla(13); pinta();
    CK(!strcmp(g_lh_pedido, "Un informe sobre energia solar para el ayuntamiento") && g_barra == BA_NADA, "Intro: se pide al agente y la barra se cierra");
    CK(strstr(g_msg, "se est\303\241 creando") != 0, g_msg);
    /* --- llega el documento (lo abre el agente con gui_open_layout_file) --- */
    doc_gui_maquetado("/usuario/Documentos/informe_solar.tex"); pinta();
    CK(g_maqv && !strcmp(g_lh_ruta, "/usuario/Documentos/informe_solar.tex"), "doc_gui_maquetado abre ese archivo en la vista");
    CK(hay_boton(B_MQ_PDF) && hay_boton(B_MQ_HTML) && hay_boton(B_MQ_REVISA) && hay_boton(B_MQ_EDITA), "con documento: PDF, HTML, revisar, editar la fuente");
    foto("03_documento");
    pulsa(H_BOTON, B_MQ_SRC); CK(g_lh_vista == 1, "Fuente"); pulsa(H_BOTON, B_MQ_DOC); CK(g_lh_vista == 0, "Documento");
    pulsa(H_BOTON, B_MQ_ZP); CK(g_lh_zoom == 110, "ampliar");
    pulsa(H_BOTON, B_MQ_RECARGA); pulsa(H_BOTON, B_MQ_EDITA); pulsa(H_BOTON, B_MQ_COPIA); CK(g_lh_recargas == 1 && g_lh_ediciones == 1 && g_lh_copias == 1, "recargar, editar y copiar la fuente");
    pulsa(H_BOTON, B_MQ_PDF); CK(!strcmp(g_lh_exporta, "pdf"), "exportar a PDF");
    ctrl(16); CK(!strcmp(g_lh_exporta, "pdf"), "Ctrl+P, tambien");
    pulsa(H_BOTON, B_MQ_HTML); CK(!strcmp(g_lh_exporta, "html"), "exportar a HTML");
    pulsa(H_BOTON, B_MQ_REVISA); CK(!strcmp(g_lh_revisa, "[]"), "revisar con IA");
    { int t0 = g_lh_teclas; tecla(14); tecla('+'); CK(g_lh_teclas == t0 + 2, "las teclas mueven el documento"); }
    doc_gui_mouse(700, 500, 0, 0, WW, HH, 3, 0, 0); CK(g_lh_rueda == 3, "la rueda");
    { int c0 = g_lh_copias; doc_gui_clip_op(CLIP_OP_COPY); CK(g_lh_copias == c0 + 1, "Ctrl+C copia la fuente"); }
    { uint32_t v = doc_gui_version(); g_lh_ver++; CK(doc_gui_tick() == 1 && doc_gui_version() != v, "lo que dice el motor repinta la ventana"); }
    /* --- el menu Archivo: Abrir, exportar, los documentos editables --- */
    CK(pulsa(H_BOTON, B_ARCHIVO) && g_menu == M_ARCHIVO, "Archivo");
    { int x, y; CK(busca_hit(H_MENU_IT, A_MQ_PDF, &x, &y) && busca_hit(H_MENU_IT, A_MQ_CREA, &x, &y) && busca_hit(H_MENU_IT, A_DOC0 + g_doc, &x, &y), "con exportar, crear y el documento editable"); }
    pulsa(H_MENU_IT, A_DOC0 + g_doc);
    CK(!g_maqv && !strcmp(D()->p[0].t, "Un documento editable."), "elegir el documento editable vuelve a el");
    /* --- y desde el, el maquetado sigue en el menu Archivo --- */
    pulsa(H_BOTON, B_ARCHIVO); CK(pulsa(H_MENU_IT, A_MAQV) && g_maqv, "Archivo > Maquetado: informe_solar.tex");
    CK(pulsa(H_BOTON, B_MQ_VUELVE) && !g_maqv, "Volver al documento editable");
    /* --- Abrir un .tex o .html desde el procesador: a la vista de maquetacion --- */
    ctrl(15); selector_prueba_pon(&g_sel, "/usuario/Documentos/revista.html"); tecla(13); pinta();
    CK(g_maqv && !strcmp(g_lh_ruta, "/usuario/Documentos/revista.html") && g_barra == BA_NADA, "Abrir un .html: la vista de maquetacion");
    /* --- Esc: sin barra, cierra la ventana (como siempre) --- */
    pulsa(H_BOTON, B_MQ_CREA); CK(doc_gui_key(27) == 1 && g_barra == BA_NADA, "Esc cierra la barra");
    CK(doc_gui_key(27) == 0, "y otra vez, la ventana");
    /* --- lo que llega en memoria (la vista en vivo) --- */
    doc_gui_maquetado_fuente("\\documentclass{article}\\begin{document}Hola\\end{document}", 54, "/workspace/vivo.tex");
    CK(g_maqv && strstr(g_lh_fuente, "Hola") && !strcmp(g_lh_ruta, "/workspace/vivo.tex"), "doc_gui_maquetado_fuente");
    /* --- crear sin descripcion: lo dice --- */
    pulsa(H_BOTON, B_MQ_CREA); tecla(13); pinta(); CK(g_msg_err && g_barra == BA_CREA, "sin descripcion: un aviso, y la barra sigue");
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
