/* SOMA_431_FORMATO: el formato de caracter en la ventana del procesador de textos, pintada en el anfitrion: fuente, tamano,
 * A+/A-, color y resaltado (paletas y "otro color"), superindice y subindice, quitar el formato, la brocha, lo pendiente sin
 * seleccion (y tras Intro), la barra que muestra lo que hay, el pintado (resaltado, color, linea mas alta, sup/sub) y guardar en
 * ODT y DOCX y volver a abrir con todo.
 *   ./build/tests/test_docgui_431 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    doc_gui_init(); pinta();
    struct dc_doc *d = D();
    CK(d && g_tb_h >= TB_H, "ventana y barra");
    teclea("Uno dos tres cuatro cinco seis");
    /* fuente y tamano en la seleccion */
    elige(0, 4, 7);
    CK(menu(B_FUENTE, A_FUENTE0 + DCL_SERIF), "menu de fuentes");
    CK(AT(0, 4)->fuente == DCL_SERIF && AT(0, 3)->fuente == 0 && AT(0, 7)->fuente == 0, "Serif en lo elegido");
    CK(menu(B_TAM, A_TAM0 + 11), "menu de tamanos");
    CK(AT(0, 5)->tam == TAMS[11] && TAMS[11] == 48, "24 pt");
    { uint32_t k = lin_de(&g_maq, g_cur); CK(g_maq.l[k].h >= 40, "la linea crece con la letra grande"); }
    CK(boton_(B_CRECE) && AT(0, 5)->tam == 52, "A+: al siguiente (26)");
    CK(boton_(B_MENGUA) && boton_(B_MENGUA) && AT(0, 5)->tam == 44, "A-: dos veces (22)");
    g_ctrl = 1; g_shift = 1; tecla('>'); g_ctrl = 0; g_shift = 0; CK(AT(0, 5)->tam == 48, "Ctrl+Mayus+>: mas grande");
    /* la barra muestra lo que hay */
    { struct dc_atr x; uint32_t mez = dc_atr_rango(D(), g_anc, g_cur, &x); CK(!mez && x.fuente == DCL_SERIF, "rango uniforme"); }
    elige(0, 0, 7);
    { struct dc_atr x; uint32_t mez = dc_atr_rango(D(), g_anc, g_cur, &x); CK((mez & DCC_FUENTE) && (mez & DCC_TAM), "rango mezclado: la barra lo deja en blanco"); }
    foto("431_01_fuente");
    /* color y resaltado */
    elige(0, 8, 13);
    CK(menu(B_COLOR_M, A_COLOR0 + 6), "paleta de color: rojo");
    CK(AT(0, 9)->color == DC_RGB(0xFF0000) && g_ult_color == 0xFF0000, "rojo puesto y recordado");
    elige(0, 14, 20);
    CK(boton_(B_COLOR) && AT(0, 15)->color == DC_RGB(0xFF0000), "el boton pone el ultimo color");
    CK(menu(B_FONDO_M, A_FONDO0 + 0), "paleta de resaltado: amarillo");
    CK(AT(0, 15)->fondo == DC_RGB(0xFFFF00), "resaltado amarillo");
    CK(menu(B_COLOR_M, A_COLOR_OTRO) && g_barra == BA_COLOR, "otro color: la barra");
    tf_set(&g_tbarra, "#1F4E79"); tecla(13);
    CK(!g_barra && AT(0, 15)->color == DC_RGB(0x1F4E79), "color a medida");
    CK(menu(B_COLOR_M, A_COLOR_OTRO), "otra vez la barra"); tf_set(&g_tbarra, "zz"); tecla(13); CK(g_barra == BA_COLOR && g_msg_err, "color mal escrito: aviso"); tecla(27);
    CK(menu(B_COLOR_M, A_COLOR_AUTO) && AT(0, 15)->color == 0, "automatico");
    CK(boton_(B_COLOR) && AT(0, 15)->color == DC_RGB(0x1F4E79), "el ultimo es el de medida");
    tecla(5); pinta(); { CK(px_color(g_px0, g_ay, g_geo.W, 400, 0xFFFF00, 8) > 200, "el resaltado se pinta"); }
    elige(0, 8, 13); tecla(2); pinta();
    CK(px_color(g_px0, g_ay, g_geo.W, 400, 0xFF0000, 90) > 40, "el texto rojo se pinta en rojo");
    foto("431_02_colores");
    /* superindice y subindice */
    elige(0, 21, 27);
    CK(boton_(B_SUP) && (AT(0, 22)->fl & DCF_SUP), "superindice");
    CK(boton_(B_SUB) && (AT(0, 22)->fl & DCF_SUB) && !(AT(0, 22)->fl & DCF_SUP), "subindice quita el superindice");
    g_ctrl = 1; g_shift = 1; tecla(16); g_ctrl = 0; g_shift = 0; CK((AT(0, 22)->fl & DCF_SUP) && !(AT(0, 22)->fl & DCF_SUB), "Ctrl+Mayus+P: superindice");
    g_ctrl = 1; g_shift = 1; tecla(16); g_ctrl = 0; g_shift = 0; CK(!(AT(0, 22)->fl & DCF_SUP), "otra vez: fuera");
    /* sup pinta mas arriba que el texto normal: una linea solo con "x" y "x" en superindice */
    tecla(5); tecla(13); teclea("xx"); { uint32_t p2 = g_cur.p;
      elige(p2, 1, 2); boton_(B_SUP); tecla(5); pinta();
      uint32_t k = lin_de(&g_maq, g_cur); const struct lin *l = &g_maq.l[k];
      int ox = regla_x0(), oy = lin_y(l);   /* SOMA_440_PAGINA */
      int x1 = ox + pos_x(&D()->p[p2], l, 1), x2 = ox + pos_x(&D()->p[p2], l, 2);
      int ya = ultima_y_oscura(ox, oy, x1 - ox, l->h), yb = ultima_y_oscura(x1 + 1, oy, x2 - x1 - 1, l->h);
      if (!(ya > 0 && yb > 0 && yb < ya - 3)) printf("  ya=%d yb=%d ox=%d x1=%d x2=%d oy=%d h=%d\n", ya, yb, ox, x1, x2, oy, l->h);
      CK(ya > 0 && yb > 0 && yb < ya - 3, "el superindice va mas alto"); }
    /* sin seleccion: vale para lo que se escribe; tras Intro, sigue */
    tecla(13);
    CK(menu(B_FUENTE, A_FUENTE0 + DCL_MONO), "fuente sin seleccion");
    { uint32_t p3 = g_cur.p; CK(D()->p[p3].n == 0 && dc_atr_de(D(), D()->p[p3].fm)->fuente == DCL_MONO, "en un parrafo vacio: su marca");
      tecla(16); tecla(14); CK(g_cur.p == p3, "vuelve al parrafo vacio"); }
    { struct dc_atr x = fmt_actual(); CK(x.fuente == DCL_MONO, "salir y volver: la marca lo recuerda"); }
    teclea("codigo"); { uint32_t p3 = g_cur.p; CK(AT(p3, 0)->fuente == DCL_MONO && AT(p3, 5)->fuente == DCL_MONO, "lo escrito va en mono"); }
    CK(menu(B_TAM, A_TAM0 + 6), "tamano para lo siguiente");
    teclea(" grande"); { uint32_t p3 = g_cur.p; CK(AT(p3, 8)->tam == 28 && AT(p3, 8)->fuente == DCL_MONO && AT(p3, 2)->tam == 0, "pendiente sin seleccion"); }
    tecla(13); teclea("sigue"); { uint32_t p4 = g_cur.p; CK(AT(p4, 0)->tam == 28 && AT(p4, 0)->fuente == DCL_MONO, "tras Intro sigue el formato"); }
    /* quitar el formato y la brocha */
    { uint32_t p4 = g_cur.p; elige(p4, 0, 5); g_ctrl = 1; tecla(' '); g_ctrl = 0; CK(AT(p4, 0)->tam == 0 && AT(p4, 0)->fuente == 0, "Ctrl+Espacio quita el formato"); }
    elige(0, 4, 7); CK(boton_(B_BROCHA) && g_brocha_on && g_brocha.fuente == DCL_SERIF, "brocha: copia el formato");
    { uint32_t p4 = g_cur.p; (void)p4; }
    { uint32_t p0 = 0; int x, y; (void)p0;
      /* arrastrar sobre "cinco" con la brocha */
      uint32_t k = g_maq.l0[0]; const struct lin *l = &g_maq.l[k];
      int ox = regla_x0(), oy = lin_y(l) + l->h / 2;   /* SOMA_440_PAGINA */
      x = ox + pos_x(&D()->p[0], l, 20); y = oy; g_ms += 2000;
      doc_gui_click(x, y, 0, 0, WW, HH); doc_gui_mouse(x, y, 0, 0, WW, HH, 0, 1, 0);
      int x2 = ox + pos_x(&D()->p[0], l, 25); doc_gui_mouse(x2, y, 0, 0, WW, HH, 0, 1, 0); doc_gui_mouse(x2, y, 0, 0, WW, HH, 0, 0, 0); pinta();
      CK(!g_brocha_on && AT(0, 21)->fuente == DCL_SERIF && AT(0, 21)->tam == 48 && AT(0, 26)->fuente == 0, "al soltar, el formato pasa a lo elegido"); }
    elige(0, 0, 3); boton_(B_BROCHA); tecla(27); CK(!g_brocha_on, "Esc deja la brocha");
    /* deshacer */
    { uint16_t antes = D()->p[0].f[0]; elige(0, 0, 3); menu(B_COLOR_M, A_COLOR0 + 13); CK(AT(0, 0)->color == DC_RGB(0x002060), "azul oscuro");
      ctrl(26); CK(D()->p[0].f[0] == antes, "Ctrl+Z deshace el color"); }
    foto("431_03_todo");
    /* la orden `textos formato` (la usan la terminal y los agentes) */
    { static char o[4000]; uint32_t np = D()->np; doc_cmd("formato 1 serif 14pt color rojo resaltado amarillo negrita", o, sizeof o);
      CK(strstr(o, "Formato puesto") && AT(0, 0)->fuente == DCL_SERIF && AT(0, 0)->tam == 28 && AT(0, 0)->color == DC_RGB(0xFF0000) && AT(0, 0)->fondo == DC_RGB(0xFFFF00) && (AT(0, 0)->fl & DCF_B), "textos formato");
      doc_cmd("formato 1 10,5 color #1f4e79 subindice", o, sizeof o); CK(AT(0, 2)->tam == 21 && AT(0, 2)->color == DC_RGB(0x1F4E79) && (AT(0, 2)->fl & DCF_SUB), "tamano con coma, color en hex, subindice");
      doc_cmd("formato 1 color fucsia", o, sizeof o); CK(strstr(o, "No conozco ese color") != 0, "color desconocido: aviso");
      doc_cmd("formato 1 300pt", o, sizeof o); CK(strstr(o, "de 1 a 200") != 0, "tamano fuera de rango");
      doc_cmd("formato 1 sin", o, sizeof o); CK(D()->p[0].f[0] == 0 && D()->p[0].f[10] == 0, "textos formato 1 sin");
      ctrl(26); CK(AT(0, 0)->fuente == DCL_SERIF, "y se deshace");
      doc_cmd("formato 99 negrita", o, sizeof o); CK(strstr(o, "Uso:") && D()->np == np, "parrafo que no existe"); }
    /* guardar en ODT y DOCX y volver a abrir */
    struct dc_doc copia; CK(dc_copia(&copia, D()) == 0, "copia");
    CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como ODT"); selector_prueba_pon(&g_sel, "/usuario/Documentos/formato.odt"); tecla(13);
    CK(vfs_size("/usuario/Documentos/formato.odt") > 1000, "guardado en ODT");
    CK(menu(B_ARCHIVO, A_GUARDAR_COMO), "guardar como DOCX"); selector_prueba_pon(&g_sel, "/usuario/Documentos/formato.docx"); tecla(13);
    CK(vfs_size("/usuario/Documentos/formato.docx") > 1000, "guardado en DOCX");
    CK(boton_(B_PDF), "PDF");
    { int i = busca_f("/usuario/Documentos/formato.pdf"); CK(i >= 0 && F[i].n > 5000, "PDF con el formato"); }
    for (int v = 0; v < 2; v++) {
        const char *r = v ? "/usuario/Documentos/formato.docx" : "/usuario/Documentos/formato.odt";
        char m[200]; int k = doc_abre(r, m, sizeof m); if (k == g_doc) { doc_cierra(k); k = doc_abre(r, m, sizeof m); }
        CK(k >= 0, m);
        if (k < 0) continue;
        struct dc_doc *e = doc_doc(k); int igual = e->np == copia.np;
        for (uint32_t i = 0; igual && i < e->np; i++) {
            if (e->p[i].n != copia.p[i].n || memcmp(e->p[i].t, copia.p[i].t, e->p[i].n)) { igual = 0; break; }
            for (uint32_t q = 0; q < e->p[i].n; q++) if (!dc_atr_igual(dc_atr_de(e, e->p[i].f[q]), dc_atr_de(&copia, copia.p[i].f[q]))) { igual = 0; printf("  %s: parrafo %u byte %u\n", r, i, q); break; }
        }
        CK(igual, v ? "el DOCX vuelve con todo el formato" : "el ODT vuelve con todo el formato");
    }
    dc_libera(&copia);
    printf("test_docgui_431: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
