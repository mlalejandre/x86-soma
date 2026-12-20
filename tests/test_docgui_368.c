/* SOMA_368_DOCUMENTOS: la ventana del procesador de textos pintada en el anfitrion (framebuffer de verdad y la fuente de verdad):
 * escribir con teclado (UTF-8 incluido), estilos, negrita en la seleccion, listas, deshacer, copiar y pegar con formato, paginas,
 * clic en el texto, subir y bajar, buscar, guardar DOCX, exportar el PDF (de verdad) y la IA (simulada).
 *   ./build/tests/test_docgui_368 [CARPETA]   (con carpeta: guarda capturas PNG) */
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

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    doc_gui_init();
    foto("01_vacio");
    struct dc_doc *d = D();
    CK(d && d->np == 1 && doc_actual() == 0, "documento nuevo al abrir la ventana");
    CK(g_maq.npag == 1, "una pagina");
    /* titulo */
    CK(menu(B_ESTILO, A_ESTILO0 + DCE_T1), "menu de estilos");
    teclea("Informe trimestral\n");
    d = D();
    CK(d->np == 2 && d->p[0].estilo == DCE_T1 && !strcmp(d->p[0].t, "Informe trimestral") && d->p[1].estilo == DCE_NORMAL, "titulo y despues texto normal");
    /* texto con negrita al vuelo y una tilde por bytes */
    teclea("Este trimestre las ventas han subido un ");
    ctrl(2); teclea("12 %"); ctrl(2);
    teclea(" respecto al anterior. El a\303\261o que viene se espera m\303\241s.");
    d = D();
    CK(strstr(d->p[1].t, "12 % respecto") && strstr(d->p[1].t, "a\303\261o") && strstr(d->p[1].t, "m\303\241s"), "texto con UTF-8 por bytes");
    { const char *q = strstr(d->p[1].t, "12 %"); uint32_t o = (uint32_t)(q - d->p[1].t); CK(d->p[1].f[o] == DCF_B && d->p[1].f[o + 3] == DCF_B && d->p[1].f[o + 4] == 0 && d->p[1].f[o - 1] == 0, "Ctrl+B sin seleccion: vale para lo que se escribe"); }
    /* seleccion con Mayus+izquierda y cursiva */
    g_shift = 1; for (int i = 0; i < 4; i++) tecla(2); g_shift = 0;
    { struct dc_pos a, b; CK(sel(&a, &b) && b.o - a.o == 5, "Mayus+flecha selecciona (4 caracteres, uno con tilde)"); }
    ctrl(9);
    d = D(); { uint32_t n2 = d->p[1].n; CK(d->p[1].f[n2 - 1] == DCF_I && d->p[1].f[n2 - 6] == 0, "Ctrl+I en la seleccion"); }
    ctrl(26);
    d = D(); { uint32_t n2 = d->p[1].n; CK(d->p[1].f[n2 - 1] == 0, "Ctrl+Z deshace la cursiva"); }
    ctrl(26);
    d = D(); CK(!strstr(d->p[1].t, "m\303\241s"), "Ctrl+Z otra vez: la ultima palabra fuera");
    g_ctrl = 1; g_shift = 1; tecla(26); g_shift = 0; g_ctrl = 0;
    d = D(); CK(strstr(d->p[1].t, "m\303\241s"), "Ctrl+Mayus+Z rehace");
    /* lista con viñetas: el boton, y dos Intro la acaban */
    tecla(5); tecla(13);
    CK(boton_(B_VINETAS), "boton de vinetas");
    teclea("Norte: 1,2 M\303\251\n"); teclea("Sur: 0,8 M\303\251\n\n");
    d = D();
    CK(d->np == 5 && d->p[2].estilo == DCE_VINETA && d->p[3].estilo == DCE_VINETA && d->p[4].estilo == DCE_NORMAL, "vinetas y Intro en vacio acaba la lista");
    teclea("Conclusiones finales del informe.");
    CK(boton_(B_CENTRO), "centrar");
    d = D(); CK(d->p[4].alin == DCA_CENTRO, "parrafo centrado");
    foto("02_escrito");
    /* el texto se ve: hay tinta oscura en la pagina */
    CK(pixel_oscuro(g_px0 + 80, g_ay + 80, 500, 200) > 500, "el texto se pinta en la pagina");
    /* copiar y pegar con formato */
    { struct dc_pos a = { 1, 0 }, b = { 1, d->p[1].n }; g_anc = a; g_cur = b; }
    ctrl(3); doc_gui_clip_op(CLIP_OP_COPY);
    CK(strstr(g_clip, "12 % respecto"), "copiar pone el texto en el portapapeles");
    { struct dc_pos e = dc_fin(D()); g_cur = g_anc = e; }
    tecla(13); doc_gui_clip_op(CLIP_OP_PASTE); pinta();
    d = D();
    { const char *q = strstr(d->p[d->np - 1].t, "12 %"); CK(q && d->p[d->np - 1].f[q - d->p[d->np - 1].t] == DCF_B, "pegar dentro de SOMA conserva la negrita"); }
    clip_set_text("texto de fuera", 0); doc_gui_clip_op(CLIP_OP_PASTE);
    d = D(); CK(strstr(d->p[d->np - 1].t, "texto de fuera"), "pegar texto de otro programa");
    /* muchas paginas */
    { struct dc_pos e = dc_fin(D()); g_cur = g_anc = e; }
    { static char rel[20000]; rel[0] = 0; for (int k = 0; k < 60; k++) strcat(rel, "\nParrafo de relleno con bastantes palabras para llenar varias lineas y comprobar que el documento pasa a la pagina siguiente sin perder nada.");
      clip_set_text(rel, 0); doc_gui_clip_op(CLIP_OP_PASTE); }
    pinta();
    CK(g_maq.npag >= 3, "varias paginas");
    { int ult = -1, ok = 1; for (uint32_t k = 0; k < g_maq.nl; k++) { if (g_maq.l[k].pag < ult) ok = 0; ult = g_maq.l[k].pag; if (g_maq.l[k].y + g_maq.l[k].h > g_maq.ch) ok = 0; } CK(ok, "ninguna linea se sale de su pagina"); }
    { int ok = 1; for (uint32_t k = 0; k < g_maq.nl; k++) if (g_maq.l[k].w > g_maq.l[k].ancho + 1) ok = 0; CK(ok, "ninguna linea mas ancha que la pagina"); }
    foto("03_paginas");
    CK(g_scroll > 0, "el cursor al final: la vista baja");
    /* clic en la primera linea del parrafo 1 */
    g_scroll = 0; pinta();
    { const struct lin *l = &g_maq.l[g_maq.l0[1]]; int x = regla_x0() + pos_x(&D()->p[1], l, 5) + 1, y = lin_y(l) + l->h / 2;   /* SOMA_440_PAGINA: los margenes salen de la pagina */
      doc_gui_click(x, y, 0, 0, WW, HH); pinta(); CK(g_cur.p == 1 && g_cur.o == 5 && !dc_pos_cmp(g_cur, g_anc), "clic pone el cursor donde se pulsa");
      g_ms += 100; doc_gui_click(x, y, 0, 0, WW, HH); pinta(); { struct dc_pos a, b; CK(sel(&a, &b) && a.o == 5 && b.o == 14, "doble clic elige la palabra (trimestre)"); }
      g_ms += 2000; doc_gui_click(x, y, 0, 0, WW, HH); }
    /* subir y bajar */
    { uint32_t k0 = lin_de(&g_maq, g_cur); tecla(14); CK(lin_de(&g_maq, g_cur) == k0 + 1, "abajo: a la linea siguiente");
      tecla(16); CK(lin_de(&g_maq, g_cur) == k0 && g_cur.p == 1 && g_cur.o == 5, "arriba: vuelve al mismo sitio (recuerda la x)");
      tecla(16); CK(g_cur.p == 0, "arriba: al titulo"); }
    /* buscar */
    CK(boton_(B_BUSCAR) && g_barra == BA_BUSCAR, "barra de buscar");
    tf_set(&g_tbarra, "conclusiones"); barra_ok(0); pinta();
    { struct dc_pos a, b; CK(sel(&a, &b) && a.p == 4 && a.o == 0, "buscar sin mayusculas elige lo hallado"); }
    tf_set(&g_tbarra2, "Resumen"); barra_ok(1); pinta();
    d = D(); CK(!strncmp(d->p[4].t, "Resumen finales", 15), "reemplazar lo elegido");
    foto("04_buscar");
    tecla(27); CK(!g_barra, "Esc cierra la barra");
    /* guardar y PDF */
    CK(menu(B_ARCHIVO, A_GUARDAR_COMO) && selector_activo(&g_sel) && g_sel.modo == SEL_GUARDAR, "guardar como: el cuadro comun (SOMA_926)");
    selector_prueba_pon(&g_sel, "/usuario/Documentos/informe.docx"); tecla(13); pinta();
    CK(vfs_size("/usuario/Documentos/informe.docx") > 1000 && !doc_cambiado(g_doc) && !g_barra, "guardado en DOCX");
    CK(boton_(B_PDF), "boton PDF");
    { int i = busca_f("/usuario/Documentos/informe.pdf"); CK(i >= 0 && F[i].n > 5000 && !memcmp(F[i].d, "%PDF-1.4", 8), "PDF de verdad");
      if (i >= 0) { int pags = 0; for (uint32_t k = 0; k + 10 < F[i].n; k++) if (!memcmp(F[i].d + k, "/Type /Page", 11) && F[i].d[k + 11] != 's') pags++; CK(pags == g_maq.npag, "el PDF tiene las mismas paginas que la pantalla"); }
      if (i >= 0 && g_cap) { char r[300]; snprintf(r, sizeof r, "%s/informe.pdf", g_cap); FILE *f = fopen(r, "wb"); if (f) { fwrite(F[i].d, 1, F[i].n, f); fclose(f); } } }
    /* abrir desde la barra (sugerencias) */
    CK(menu(B_ARCHIVO, A_NUEVO) && doc_actual() == 1, "documento nuevo");
    CK(menu(B_ARCHIVO, A_ABRIR) && selector_activo(&g_sel) && g_sel.modo == SEL_ABRIR && sel_ext_vale("x.docx", g_sel.ext, g_sel.next) && sel_ext_vale("x.odt", g_sel.ext, g_sel.next) && !sel_ext_vale("x.png", g_sel.ext, g_sel.next), "abrir: el cuadro comun, con los documentos (SOMA_926)");
    foto("05_abrir");
    selector_prueba_pon(&g_sel, "/usuario/Documentos/informe.docx"); tecla(13); pinta();
    CK(doc_actual() == 0, "abrir el que ya estaba abierto: vuelve a el");
    /* la IA */
    { struct dc_pos a = { 4, 0 }, b = { 4, D()->p[4].n }; g_anc = a; g_cur = b; }
    CK(boton_(B_IA) && g_barra == BA_IA, "barra de la IA");
    foto("06_ia_barra");
    CK(pulsa(H_CHIP, 0) && g_ia_est == 1 && g_ia_s == 1 && strstr(g_ia_o, "Corrige") && strstr(g_ia_t, "Resumen finales"), "corregir lo elegido");
    foto("07_ia_pensando");
    snprintf(g_ia_r, sizeof g_ia_r, "Resumen **final** del informe."); g_ia_est = 2; g_ia_v++;
    CK(doc_gui_tick(), "la respuesta repinta");
    foto("08_ia_lista");
    CK(pulsa(H_IA_BTN, IA_REEMPLAZA), "reemplazar con lo de la IA");
    d = D(); CK(!strcmp(d->p[4].t, "Resumen final del informe.") && d->p[4].f[8] == DCF_B && !g_ia_panel, "la respuesta (Markdown) sustituye a lo elegido");
    ctrl(26); d = D(); CK(!strncmp(d->p[4].t, "Resumen finales", 15), "y se deshace");
    /* la orden textos (como el agente) mientras la ventana esta abierta */
    { char o[2000]; doc_cmd("escribe ## Anexo\\nTexto del anexo.", o, sizeof o); }
    pinta(); d = D(); CK(d->p[d->np - 2].estilo == DCE_T2 && !strcmp(d->p[d->np - 1].t, "Texto del anexo."), "lo que escribe la orden se ve en la ventana");
    { char o[2000]; doc_cmd("borra 1-5", o, sizeof o); } pinta();
    CK(!dc_pos_cmp(g_cur, dc_ajusta(D(), g_cur)), "el cursor sigue dentro tras borrar desde la orden");
    tecla(16); tecla(14); tecla(6); tecla(2);
    CK(1, "moverse tras un cambio de la orden no rompe");
    /* cerrar con cambios: hay que confirmar */
    CK(menu(B_ARCHIVO, A_CERRAR) && g_cerrar_armado && doc_actual() == 0, "cerrar con cambios pide confirmar");
    CK(pulsa(H_MENU_IT, A_CERRAR), "confirmar");
    CK(doc_doc(0) == 0, "cerrado");
    foto("09_tras_cerrar");
    for (int i = 0; i < DOC_ABIERTOS; i++) doc_cierra(i);
    maq_libera(&g_maq);
    printf("test_docgui_368: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
