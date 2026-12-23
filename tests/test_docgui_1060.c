/* SOMA_1060_CAMBIOS: el control de cambios en la ventana del Procesador de textos (en el anfitrion): el boton Cambios y su barra, Ctrl+Mayus+E, escribir,
 * borrar hacia atras y hacia delante, reemplazar lo elegido, Intro, pintado (subrayado, tachado y la raya del margen), ir de un cambio a otro, aceptar y
 * rechazar con la barra, el boton derecho y la orden, deshacer, copiar sin lo borrado, y guardar en DOCX, Markdown y PDF.
 *   ./build/tests/test_docgui_1060 [CARPETA]   (con carpeta: guarda capturas PNG) */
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
static char g_v[4096];
static const char *ver(void)                                          /* +insertado+ -borrado- ; | fin de parrafo (|+ insertado, |- borrado) */
{
    struct dc_doc *d = DM(); uint32_t k = 0; int e = 0; const char *N[4] = { "", "+", "-", "*" };
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        for (uint32_t o = 0; o <= p->n; o++) { int c = 0; if (o < p->n) { const struct dc_atr *x = dc_atr_de(d, p->f[o]); c = (x->ins ? 1 : 0) | (x->del ? 2 : 0); }
            if (c != e) { if (e) g_v[k++] = N[e][0]; if (c) g_v[k++] = N[c][0]; e = c; } if (o < p->n) g_v[k++] = p->t[o]; }
        if (i + 1 < d->np) { g_v[k++] = '|'; if (p->mins) g_v[k++] = '+'; if (p->mdel) g_v[k++] = '-'; }
    }
    g_v[k] = 0; return g_v;
}
static void pon(uint32_t p, uint32_t o) { g_cur.p = p; g_cur.o = o; g_anc = g_cur; g_fmt_ok = 0; g_racha++; ++g_ver; }
int main(int argc, char **argv)
{
    static char o[20000]; int x, y;
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    doc_gui_init(); pinta(); teclea("El informe tiene tres partes.\nLa segunda es la mejor.");
    CK(!dc_cam_hay(DM()), "sin marcar no hay cambios");
    CK(boton_(B_CAMBIOS) && g_barra == BA_CAMBIOS && DM()->marcar, "el boton Cambios abre su barra y empieza a marcar");
    pon(0, 11); teclea("final "); CK(!strcmp(ver(), "El informe +final +tiene tres partes.|La segunda es la mejor."), ver());
    pon(0, 27); tecla(8); tecla(8); tecla(8); tecla(8); CK(!strcmp(ver(), "El informe +final +tiene -tres- partes.|La segunda es la mejor.") && g_cur.o == 23, ver());
    tecla(8); CK(!strcmp(ver(), "El informe +final +tiene- tres- partes.|La segunda es la mejor.") && g_cur.o == 22, "y sigue hacia atras");
    pon(0, 22); tecla(4); CK(g_cur.o == 28 && !strcmp(ver(), "El informe +final +tiene- tres -partes.|La segunda es la mejor."), ver());
    pon(0, 17); tecla(8); CK(!strcmp(ver(), "El informe +final+tiene- tres -partes.|La segunda es la mejor."), "lo que acabas de escribir se borra de verdad"); teclea(" ");
    elige(1, 17, 22); teclea("peor"); CK(!strcmp(ver(), "El informe +final +tiene- tres -partes.|La segunda es la +peor+-mejor-."), ver());
    foto("01_marcados");
    {   int ox = g_px0 + g_geo.izq, oy = g_ay - g_scroll + pag_y(0) + g_geo.top[0];
        CK(px_color(ox - 30, oy, 28, 60, 0xC62828, 20) > 10, "la raya del margen"); CK(px_color(ox, oy, 500, 24, 0xC62828, 40) > 60, "el texto cambiado, en su color"); }
    { uint32_t w0, w1; const struct dc_par *q = &DM()->p[1]; CK(ort_palabra(DM(), q, 16, q->n, &w0, &w1) && w0 == 17 && w1 == 21, "el corrector: 'peor' y no 'peormejor'"); CK(!ort_palabra(DM(), q, 21, q->n, &w0, &w1), "y lo borrado no se revisa"); }
    /* de uno a otro */
    pon(0, 0); CK(boton_(B_CAM_SIG) && g_anc.o == 11 && g_cur.o == 17, "Siguiente: elige el primero"); CK(boton_(B_CAM_SIG) && g_anc.o == 22 && g_cur.o == 28, "el segundo");
    CK(boton_(B_CAM_SIG) && g_cur.p == 1 && g_anc.o == 17, "el tercero"); CK(boton_(B_CAM_SIG) && g_anc.o == 21, "el cuarto"); CK(boton_(B_CAM_SIG) && g_cur.p == 0 && g_anc.o == 11, "y da la vuelta");
    CK(boton_(B_CAM_ANT) && g_cur.p == 1 && g_anc.o == 21, "Anterior: el ultimo"); foto("02_barra");
    pon(0, 13); struct dc_cam c; char t[200]; CK(cam_aqui(&c), "el del cursor"); cam_texto(DM(), &c, t, sizeof t); CK(!strcmp(t, "Insertado por ti, 23/12/2026 17:05"), t);
    /* aceptar y rechazar */
    CK(boton_(B_CAM_SI) && !strcmp(ver(), "El informe final tiene- tres -partes.|La segunda es la +peor+-mejor-."), ver()); CK(g_anc.o == 22 && g_cur.o == 28, "y pasa al siguiente");
    CK(boton_(B_CAM_NO) && !strcmp(ver(), "El informe final tiene tres partes.|La segunda es la +peor+-mejor-."), ver());
    ctrl(26); CK(!strcmp(ver(), "El informe final tiene- tres -partes.|La segunda es la +peor+-mejor-.") && DM()->marcar, "Ctrl+Z lo recupera, y se sigue marcando");
    pon(1, 18); abre_menu(M_CTX, 400, 300); pinta(); CK(busca_hit(H_MENU_IT, A_CAM_SI, &x, &y) && busca_hit(H_MENU_IT, A_CAM_NO, &x, &y), "aceptar y rechazar en el boton derecho"); CK(pulsa(H_MENU_IT, A_CAM_NO) && !strcmp(ver(), "El informe final tiene- tres -partes.|La segunda es la -mejor-."), ver());
    /* copiar sin lo borrado */
    elige(0, 17, 35); copia(0); CK(!strcmp(g_clip, "tienepartes."), g_clip); struct dc_doc s; struct dc_pos a, b; sel(&a, &b); CK(!sub_doc(DM(), a, b, &s) && !strcmp(s.p[0].t, "tienepartes.") && !dc_cam_hay(&s), "ni lo que se pega con formato"); dc_libera(&s);
    uint32_t w; dc_cuenta(DM(), &w, 0); CK(w == 8, "las palabras, sin las borradas");
    /* parrafos */
    pon(1, 3); tecla(13); CK(!strcmp(ver(), "El informe final tiene- tres -partes.|La |+segunda es la -mejor-."), ver()); tecla(8); CK(!strcmp(ver(), "El informe final tiene- tres -partes.|La segunda es la -mejor-."), "un Intro recien puesto se quita");
    pon(1, 0); tecla(8); CK(!strcmp(ver(), "El informe final tiene- tres -partes.|-La segunda es la -mejor-.") && g_cur.p == 0, ver()); foto("03_parrafo");
    pon(0, 35); tecla(4); CK(g_cur.p == 1 && g_cur.o == 0 && DM()->p[0].mdel, "Supr en un fin ya borrado: pasa de largo");
    /* guardar */
    CK(doc_guarda(0, "/tmp/c.docx", o, sizeof o) == 0, o); CK(doc_guarda(0, "/tmp/c.md", o, sizeof o) == 0 && strstr(o, "aceptados"), o); int k = busca_f("/tmp/c.md"); CK(k >= 0 && !strncmp(F[k].d, "El informe final tienepartes.La segunda es la .", 47), k >= 0 ? F[k].d : "");
    CK(dc_cam_hay(DM()), "el documento sigue con sus cambios"); CK(doc_guarda(0, "/tmp/c.pdf", o, sizeof o) == 0, o);
    char *mk = doc_markdown(0, &w); CK(mk && !strstr(mk, "mejor"), "a la IA, sin lo borrado"); kfree(mk);
    /* la orden */
    doc_cmd("cambios", o, sizeof o); CK(strstr(o, "Marcando los cambios.") && strstr(o, "[1] (p\303\241rrafo 1) borrado \" tres \" \342\200\224 t\303\272, 2026-12-23T17:05:00Z") && strstr(o, "[3]"), o);
    doc_cmd("ver", o, sizeof o); CK(strstr(o, "1 El informe final tienepartes.") && strstr(o, "2 La segunda es la ."), o);
    doc_cmd("cambios aceptar 1", o, sizeof o); CK(!strcmp(ver(), "El informe final tienepartes.|-La segunda es la -mejor-."), ver());
    doc_cmd("cambios rechazar", o, sizeof o); CK(!strcmp(ver(), "El informe final tienepartes.|La segunda es la mejor.") && strstr(o, "2"), ver());
    doc_cmd("cambios marcar no", o, sizeof o); CK(!DM()->marcar, "marcar no"); g_shift = 1; ctrl(5); g_shift = 0; CK(DM()->marcar, "Ctrl+Mayus+E"); CK(boton_(B_CAM_MARCA) && !DM()->marcar, "el interruptor de la barra");
    pon(0, 2); teclea("X"); CK(!dc_cam_hay(DM()), "sin marcar, no marca"); tecla(8);
    CK(boton_(B_CAM_SI) && strstr(g_msg, "No hay cambios"), g_msg); tecla(27); CK(g_barra == BA_NADA, "Esc cierra la barra");
    /* reemplazar todo, marcando; aceptar todos */
    doc_cmd("cambios marcar si", o, sizeof o); doc_cmd("reemplazar la por una", o, sizeof o); CK(dc_cam_cuantos(DM()) == 4, ver()); boton_(B_CAMBIOS); CK(boton_(B_CAM_SIT) && !dc_cam_hay(DM()) && strstr(g_msg, "Aceptados 4"), g_msg); CK(strstr(DM()->p[1].t, "una segunda es una mejor"), DM()->p[1].t);
    /* abrir el de Word */
    int q = doc_abre("/tmp/c.docx", o, sizeof o); CK(q >= 0, o); g_doc = q; g_cur.p = g_cur.o = 0; g_anc = g_cur; pinta(); CK(!strcmp(ver(), "El informe final tiene- tres -partes.|-La segunda es la -mejor-.") && DM()->marcar, ver());
    printf("test_docgui_1060: %d comprobaciones, %d fallos\n", checks, fails); if (g_cap) printf("%d capturas en %s\n", g_shots, g_cap);
    return fails != 0;
}
