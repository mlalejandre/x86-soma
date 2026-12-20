/* SOMA_454_ORTOGRAFIA: el corrector ortografico en la ventana del procesador de textos, pintada en el anfitrion con el diccionario
 * de verdad (third_party/ortografia_es): las palabras mal escritas salen subrayadas en rojo (la que se escribe, no hasta salir de
 * ella), el pie cuenta las faltas y un clic va a la siguiente, el boton derecho da las sugerencias y cambia la palabra (con su
 * formato y se deshace), anadir al diccionario personal (se guarda en el archivo), omitir todo, revisar si/no, y lo que no se
 * revisa: cifras, correos, enlaces, siglas y letra de maquina. Y lo que tarda.
 *   ./build/tests/test_docgui_454 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

extern int g_ort_host_on;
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

#include <time.h>
#define ROJO 0xE0202Au
static uint32_t busca_txt(uint32_t p, const char *w) { const struct dc_par *q = &D()->p[p]; size_t n = strlen(w); for (uint32_t o = 0; o + n <= q->n; o++) if (!memcmp(q->t + o, w, n)) return o; return 0xFFFFFFFFu; }
static void xy_de(uint32_t p, uint32_t o, int *x, int *y, int *h)
{
    struct dc_pos gc = g_cur, ga = g_anc; g_cur.p = g_anc.p = p; g_cur.o = g_anc.o = o;
    cursor_xy(D(), x, y, h); g_cur = gc; g_anc = ga;
}
static int rojo_bajo(uint32_t p, const char *w)                     /* pixeles rojos bajo esa palabra */
{
    uint32_t o = busca_txt(p, w); if (o == 0xFFFFFFFFu) return -1;
    int x0, y0, h0, x1, y1, h1; xy_de(p, o, &x0, &y0, &h0); xy_de(p, o + (uint32_t)strlen(w), &x1, &y1, &h1);
    return px_color(x0, y0, x1 - x0, h0 + 6, ROJO, 40);
}
static void derecho_en(uint32_t p, const char *w)                   /* boton derecho en medio de la palabra */
{
    uint32_t o = busca_txt(p, w); int x0, y0, h0, x1, y1, h1; xy_de(p, o, &x0, &y0, &h0); xy_de(p, o + (uint32_t)strlen(w), &x1, &y1, &h1);
    g_anc = g_cur; doc_gui_mouse((x0 + x1) / 2, y0 + h0 / 2, 0, 0, WW, HH, 0, 0, 1); pinta();
}
static void al_final(void) { g_cur.p = g_anc.p = D()->np - 1; g_cur.o = g_anc.o = D()->p[g_cur.p].n; g_menu = M_NADA; ++g_ver; pinta(); }
static char *texto(uint32_t p) { static char b[4096]; const struct dc_par *q = &D()->p[p]; uint32_t n = q->n < 4000 ? q->n : 4000; memcpy(b, q->t, n); b[n] = 0; return b; }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    g_ort_host_on = 1;
    doc_gui_init(); pinta();
    CK(ort_sistema() != 0, "el diccionario de espanol se carga");
    /* --- escribir: las mal escritas, subrayadas; la que se escribe, todavia no --- */
    teclea("Esto es una prueva con un herror en la cancion");
    pinta();
    CK(rojo_bajo(0, "prueva") > 10, "prueva subrayada en rojo");
    CK(rojo_bajo(0, "herror") > 10, "herror subrayada");
    CK(rojo_bajo(0, "Esto") == 0 && rojo_bajo(0, "una") == 0, "las bien escritas, sin subrayar");
    CK(rojo_bajo(0, "cancion") == 0, "la que se esta escribiendo, todavia no");
    CK(ort_cuenta() == 3, "el pie cuenta 3 faltas (la que se escribe tambien cuenta)");
    tecla(' '); teclea("ESPA\303\221A y la ONU en Espa\303\261a, 2026."); pinta();
    CK(rojo_bajo(0, "cancion") > 10, "al salir de la palabra se marca");
    CK(rojo_bajo(0, "ESPA\303\221A") == 0 && rojo_bajo(0, "ONU") == 0 && rojo_bajo(0, "Espa\303\261a") == 0, "mayusculas y nombres propios: bien");
    foto("01_subrayado");
    /* --- boton derecho: sugerencias; elegir una cambia la palabra --- */
    derecho_en(0, "prueva");
    CK(g_menu == M_CTX && g_nmi > 3 && g_mi[0].id == A_ORT_SUG0 && !strcmp(g_mi[0].t, "prueba"), "el menu empieza por la sugerencia \"prueba\"");
    foto("02_sugerencias");
    CK(pulsa(H_MENU_IT, A_ORT_SUG0), "se pulsa la sugerencia");
    CK(strstr(texto(0), "una prueba con") != 0, "la palabra cambiada");
    CK(rojo_bajo(0, "prueba") == 0 && ort_cuenta() == 2, "ya no esta subrayada; quedan 2");
    ctrl(26); CK(strstr(texto(0), "una prueva con") != 0, "Ctrl+Z la deshace"); ctrl(25); CK(strstr(texto(0), "una prueba con") != 0, "Ctrl+Y la rehace"); al_final();
    /* con formato: la sugerencia se queda en negrita */
    tecla(13); ctrl(2); teclea("Unna"); ctrl(2); teclea(" palabra"); pinta();
    derecho_en(1, "Unna"); CK(g_mi[0].id == A_ORT_SUG0, "sugerencias de Unna");
    { char s0[OR_SUGW]; snprintf(s0, sizeof s0, "%s", g_mi[0].t); pulsa(H_MENU_IT, A_ORT_SUG0); al_final(); CK(strstr(texto(1), s0) == texto(1) && (AT(1, 0)->fl & DCF_B), "la sugerencia, con mayuscula y en negrita"); }
    /* --- omitir todo y anadir al diccionario --- */
    derecho_en(0, "herror"); CK(pulsa(H_MENU_IT, A_ORT_OMITE), "omitir todo"); al_final();
    CK(rojo_bajo(0, "herror") == 0, "omitida: sin subrayar");
    tecla(13); teclea("Quedamos con Pepi\303\261o y Pepi\303\261o trae la tortilla. "); pinta();
    CK(rojo_bajo(2, "Pepi\303\261o") > 10, "Pepi\303\261o no esta en el diccionario");
    derecho_en(2, "Pepi\303\261o"); CK(pulsa(H_MENU_IT, A_ORT_ANADE), "anadir al diccionario"); al_final();
    CK(rojo_bajo(2, "Pepi\303\261o") == 0, "anadida: ya no se subraya (ninguna de las dos)");
    { uint32_t n; char *b = vfs_read_alloc(ORT_PERSONAL, &n); CK(b && strstr(b, "Pepi\303\261o\n"), "el diccionario personal se guarda en el archivo"); free(b); }
    /* --- lo que no se revisa --- */
    tecla(13); teclea("Visita www.ejemplo.com o escribe a pepe@corrreo.es el 3er dia de C:\\Windows\\systm32 "); pinta();
    { uint32_t n0 = ort_cuenta(); CK(rojo_bajo(3, "www") == 0 && rojo_bajo(3, "ejemplo") == 0 && rojo_bajo(3, ".com") == 0 && rojo_bajo(3, "corrreo") == 0 && rojo_bajo(3, "systm") == 0, "enlaces, correos y rutas: no");
      CK(rojo_bajo(3, "dia") > 10, "\"dia\" sin tilde, si");
      tecla(13); g_fmt = *dc_atr_de(D(), 0); g_fmt.fuente = DCL_MONO; g_fmt_ok = 1; teclea("printf strlen mallok"); tecla(' '); pinta();
      CK(rojo_bajo(4, "mallok") == 0 && ort_cuenta() == n0, "la letra de maquina (codigo) no se revisa"); }
    /* --- la siguiente falta, desde el pie --- */
    g_ms += 20000; g_msg[0] = 0; g_cur.p = g_anc.p = 0; g_cur.o = g_anc.o = 0; ++g_ver; pinta();
    CK(pulsa(H_MENU_IT, A_ORT_SIG), "un clic en las faltas del pie");
    { struct dc_pos a, b; CK(sel(&a, &b) && a.p == 0 && !memcmp(D()->p[0].t + a.o, "cancion", 7) && g_menu == M_CTX && !strcmp(g_mi[0].t, "canci\303\263n"), "elige \"cancion\" y propone \"cancion\" con tilde"); }
    pulsa(H_MENU_IT, A_ORT_SUG0); CK(strstr(texto(0), "la canci\303\263n") != 0, "corregida");
    accion(A_ORT_SIG); { struct dc_pos a, b; CK(sel(&a, &b) && a.p == 3, "la siguiente: \"dia\""); }
    foto("03_siguiente");
    g_menu = M_NADA;
    /* --- revisar no / si --- */
    menu(B_ARCHIVO, A_ORT_ONOFF); pinta();
    CK(!g_ort_on && px_color(0, 0, WW, HH, ROJO, 40) == 0, "sin revisar: ningun subrayado");
    menu(B_ARCHIVO, A_ORT_ONOFF); pinta(); CK(g_ort_on && rojo_bajo(3, "dia") > 10, "otra vez");
    /* --- lo que tarda: un documento largo --- */
    al_final(); tecla(13); g_fmt = *dc_atr_de(D(), D()->p[0].f[0]); g_fmt_ok = 1;
    for (int k = 0; k < 120; k++) { tecla(13); teclea("El veloz murcielago hindu comia feliz cardillo y kiwi mientras la cigue\303\261a tocaba el saxofon detras del palenque de paja. "); }
    pinta(); { struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); for (int k = 0; k < 10; k++) { ++g_ver; pinta(); } clock_gettime(CLOCK_MONOTONIC, &t1);
      double ms = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / 10; printf("  pintar con la ortografia: %.1f ms por fotograma\n", ms);
      g_ort_on = 0; clock_gettime(CLOCK_MONOTONIC, &t0); for (int k = 0; k < 10; k++) { ++g_ver; pinta(); } clock_gettime(CLOCK_MONOTONIC, &t1); g_ort_on = 1;
      printf("  y sin ella: %.1f ms\n", ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / 10);
      g_ort_cuenta_ver = 0xFFFFFFFFu; clock_gettime(CLOCK_MONOTONIC, &t0); uint32_t n = ort_cuenta(); clock_gettime(CLOCK_MONOTONIC, &t1);
      printf("  contar las faltas de %u parrafos: %.1f ms (%u)\n", D()->np, (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6, n);
      CK(n >= 120 * 4, "en el texto largo: murcielago, hindu, comia, cigue\303\261a... marcadas"); }
    foto("04_largo");
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
