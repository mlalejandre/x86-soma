/* SOMA_733_GESTOR_DESCARGAS: la ventana del Gestor de descargas pintada en el anfitrion (framebuffer y fuente de verdad), con el
 * motor de verdad y un servidor de mentira: la lista con descargas en cada estado, los botones (pausar, reanudar, cancelar, quitar,
 * reintentar, limpiar), pegar una direccion y la orden "descargar ...".
 *   ./build/tests/test_gestor_app_733 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
#include "soma_test.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
int keyboard_ctrl_held(void) { return 0; }
int keyboard_shift_held(void) { return 0; }
static char g_clip[600];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *s, uint32_t n) { (void)s; (void)n; return 0; }
void clip_toast(const char *m) { (void)m; }
static char g_fm[200];
void gui_open_file_manager(const char *f) { snprintf(g_fm, sizeof g_fm, "%s", f); }
/* lo del sistema que gestor_app.c usa con sus ops de verdad (aqui se cambian por las de la prueba) */
#include "unidades.h"
#include "bigfs.h"
#include "web_net.h"
#include "mutex.h"
#include "thread.h"
int unid_ruta(const char *r, const char **x) { (void)r; (void)x; return -1; }
int unid_mkdir(const char *r, int p) { (void)r; (void)p; return 0; }
int unid_escribir(const char *r, const void *d, uint64_t n, int p) { (void)r; (void)d; (void)n; (void)p; return -1; }
int unid_anadir(const char *r, const void *d, uint32_t n, int p) { (void)r; (void)d; (void)n; (void)p; return -1; }
int unid_tam(const char *r, uint64_t *t, int *d) { (void)r; (void)t; (void)d; return -1; }
int unid_renombrar(const char *a, const char *b, int p) { (void)a; (void)b; (void)p; return -1; }
int unid_borrar(const char *r, int p) { (void)r; (void)p; return -1; }
struct bigfs *bigfs_sys(int *e) { (void)e; return 0; }
int bigfs_lookup(struct bigfs *f, const char *p, uint32_t *i) { (void)f; (void)p; (void)i; return -1; }
int bigfs_create(struct bigfs *f, const char *p, uint32_t *i) { (void)f; (void)p; (void)i; return -1; }
int bigfs_truncate(struct bigfs *f, uint32_t i, uint64_t s) { (void)f; (void)i; (void)s; return -1; }
int64_t bigfs_write(struct bigfs *f, uint32_t i, uint64_t o, const void *b, uint64_t l) { (void)f; (void)i; (void)o; (void)b; (void)l; return -1; }
int bigfs_stat(struct bigfs *f, uint32_t i, struct bigfs_stat *s) { (void)f; (void)i; (void)s; return -1; }
int bigfs_rename(struct bigfs *f, const char *a, const char *b) { (void)f; (void)a; (void)b; return -1; }
int bigfs_unlink(struct bigfs *f, const char *a) { (void)f; (void)a; return -1; }
int vfs_write(const char *n, const char *d, uint32_t l) { (void)n; (void)d; return (int)l; }
char *vfs_read_alloc(const char *n, uint32_t *l) { (void)n; (void)l; return 0; }
int vfs_size(const char *n) { (void)n; return -1; }
int vfs_delete(const char *n) { (void)n; return -1; }
int acceso_carpeta(int t, char *o, uint32_t c) { (void)t; snprintf(o, c, "/usuario/Descargas"); return 0; }
uint64_t (*tls13_unix_time)(void);
int wn_fetch_isolated_vivo(const struct wn_req *q, struct wn_resp *r, void (*cb)(const char *, uint32_t, void *), void *a) { (void)q; (void)r; (void)cb; (void)a; return -1; }
void wn_free_isolated(struct wn_resp *r) { (void)r; }
void kmutex_init(struct kmutex *m, const char *n) { (void)m; (void)n; }
void kmutex_lock(struct kmutex *m) { (void)m; }
void kmutex_unlock(struct kmutex *m) { (void)m; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return (struct tcb *)1; }   /* los trabajadores: los hace la prueba */
void thread_sleep(uint32_t ms) { (void)ms; }
int g_wf182_on = 1;
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
#include "../src/apps/gestor_app.c"

/* ---- las ops de la prueba */
struct arch { char ruta[300]; uint64_t n; };
static struct arch A[64]; static int nA;
static struct arch *busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return &A[i]; return 0; }
static int t_esc(const char *r, uint64_t off, const uint8_t *d, uint32_t n) { (void)d; struct arch *a = busca(r); if (!a) { if (off) return -1; a = &A[nA++]; snprintf(a->ruta, sizeof a->ruta, "%s", r); } if (off != (off ? a->n : 0)) return -1; a->n = off + n; return 0; }
static int64_t t_tam(const char *r) { struct arch *a = busca(r); return a ? (int64_t)a->n : -1; }
static int t_ren(const char *x, const char *y) { struct arch *a = busca(x); if (!a || busca(y)) return -1; snprintf(a->ruta, sizeof a->ruta, "%s", y); return 0; }
static int t_borra(const char *r) { struct arch *a = busca(r); if (!a) return -1; *a = A[--nA]; return 0; }
static int t_guarda(const char *t, uint32_t n) { (void)t; (void)n; return 0; }
static char *t_lee(uint32_t *n) { (void)n; return 0; }
static uint8_t g_datos[1 << 20];
static int g_lento, g_foto_vuelo, g_foto_hecha; static void foto(const char *nombre);                                                      /* 1: cada peticion trae solo un trozo pequeno (para verla a medias) */
static int t_pide(const char *url, uint64_t desde, uint32_t cuanto, const volatile int *parar, struct gd_resp *r, void (*vivo)(void *, uint64_t, uint64_t), void *a)
{
    (void)parar;
    uint64_t tam = strstr(url, "grande") ? 734003200ull : strstr(url, "iso") ? 3221225472ull : 52428800ull;
    if (strstr(url, "no-existe")) { r->status = 404; return 0; }
    if (strstr(url, "caido")) { snprintf(r->err, sizeof r->err, "tiempo agotado"); return -4; }
    uint64_t n = tam - desde < cuanto ? tam - desde : cuanto; if (g_lento && n > (uint64_t)sizeof g_datos) n = sizeof g_datos;
    if (n > sizeof g_datos) n = sizeof g_datos;
    r->status = 206; r->con_rango = 1; r->inicio = desde; r->total = tam; r->body = g_datos; r->len = (uint32_t)n;
    if (vivo) vivo(a, n / 2, tam);
    if (g_foto_vuelo && !g_foto_hecha) { g_ms += 700; if (vivo) vivo(a, n, tam); g_foto_hecha = 1; foto("733_gestor_bajando"); }
    return 0;
}
static const struct gd_ops TOPS = { t_pide, 0, t_esc, t_tam, t_ren, t_borra, t_guarda, t_lee, free, o_ms, o_seg, 0, 0, o_carpeta };

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
static const char *g_cap; static int g_shots;
#define WW 1000
#define HH 640
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); gestor_app_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int boton_de(int a, uint32_t id, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].a == a && (!id || g_hit[i].id == id)) { *x = g_hit[i].x + 3; *y = g_hit[i].y + 3; return 1; } return 0; }
static int pulsa(int a, uint32_t id) { int x, y; pinta(); if (!boton_de(a, id, &x, &y)) return 0; gestor_app_click(x, y, 0, 0, WW, HH); return 1; }
static int pinta_tiene(uint32_t rgb) { for (int i = 0; i < g_fbw * g_fbh; i++) if ((g_fb[i] & 0xFFFFFF) == rgb) return 1; return 0; }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4); fb_reset_clip();
    gestor_app_init();
    gd_pon_ops(&TOPS);
    pinta();
    CHECK(boton_de(A_BAJA, 0, &(int){0}, &(int){0}) && boton_de(A_CAMPO, 0, &(int){0}, &(int){0}));
    foto("733_gestor_vacio");
    /* pegar una direccion y Descargar */
    { int x, y; boton_de(A_CAMPO, 0, &x, &y); gestor_app_click(x, y, 0, 0, WW, HH);
      for (const char *c = "ejemplo.org/linux.iso"; *c; c++) gestor_app_key(*c);
      CHECK(g_foco == 1 && !strcmp(g_url, "ejemplo.org/linux.iso"));
      gestor_app_key('\n'); }
    CHECK(gd_n() == 1 && strstr(g_msg, "a\303\261adida") && !g_url[0]);
    { struct gd_info i; CHECK(gd_info_i(0, &i) == 0 && !strcmp(i.url, "https://ejemplo.org/linux.iso") && !strcmp(i.nombre, "linux.iso")); }
    /* varias, en cada estado */
    uint32_t a = gestor_pide("https://descargas.ejemplo.com/juegos/grande-1.0.zip");
    uint32_t b = gestor_pide("https://ejemplo.com/musica/disco.flac");
    uint32_t c = gestor_pide("https://ejemplo.com/no-existe.gb");
    uint32_t d = gestor_pide("https://ejemplo.com/caido/video.mp4");
    CHECK(a && b && c && d && gd_n() == 5);
    uint32_t iso = 0; { struct gd_info i; for (int k = 0; k < gd_n(); k++) if (gd_info_i(k, &i) == 0 && strstr(i.url, "linux.iso")) iso = i.id; }
    gd_pausa(iso); gd_pausa(a);
    for (int k = 0; k < 80 && gd_activas(); k++) { g_ms += 20000; gd_trabaja(); }   /* b acaba; c y d acaban en error */
    gd_reanuda(a); for (int k = 0; k < 3; k++) { g_ms += 600; gd_trabaja(); }
    { struct gd_info i; gd_info_id(b, &i); CHECK(i.estado == GD_HECHA); gd_info_id(c, &i); CHECK(i.estado == GD_ERROR && strstr(i.err, "404")); }
    pulsa(A_PAUSA, a);
    { struct gd_info i; gd_info_id(a, &i); CHECK(i.estado == GD_PAUSA && i.hecho > 0 && i.hecho < i.total); }
    pinta();
    CHECK(boton_de(A_SIGUE, a, &(int){0}, &(int){0}) && boton_de(A_ABRE, b, &(int){0}, &(int){0}) && boton_de(A_SIGUE, c, &(int){0}, &(int){0}));
    CHECK(pinta_tiene(0xFBBF24) && pinta_tiene(0x34D399) && pinta_tiene(0xF87171));   /* pausa, completada, error */
    foto("733_gestor_lista");
    /* la de la ISO, a medias y "bajando" para la captura */
    { struct gd_info i; gd_info_i(gd_n() - 1, &i); (void)i; }
    CHECK(pulsa(A_ABRE, b) && !strcmp(g_fm, "/usuario/Descargas"));
    CHECK(pulsa(A_SIGUE, a)); { struct gd_info i; gd_info_id(a, &i); CHECK(i.estado == GD_ESPERA); }
    CHECK(pulsa(A_QUITA, d));
    CHECK(pulsa(A_QUITA, c)); { struct gd_info i; CHECK(gd_info_id(c, &i) != 0); }
    CHECK(pulsa(A_PAUSA_TODAS, 0) && strstr(g_msg, "en pausa"));
    CHECK(pulsa(A_SIGUE_TODAS, 0) && strstr(g_msg, "sigue"));
    /* la orden */
    { char o[4000]; CHECK(gestor_orden("lista", o, sizeof o) && strstr(o, "disco.flac") && strstr(o, "[Completada]"));
      CHECK(gestor_orden("gestor https://ejemplo.com/x.zip", o, sizeof o) && strstr(o, "/usuario/Descargas/x.zip"));
      CHECK(gestor_orden("pausa todas", o, sizeof o) && strstr(o, "Hecho"));
      CHECK(gestor_orden("https://otra.com/y.zip", o, sizeof o) == 0); }
    CHECK(pulsa(A_LIMPIA, 0) && strstr(g_msg, "quitada"));
    gd_reanuda_todas(); g_foto_vuelo = 1; for (int k = 0; k < 4; k++) { g_ms += 600; gd_trabaja(); }   /* la foto, con una bajando de verdad */
    CHECK(g_foto_hecha);
    CHECK(gestor_app_key(27) == 0);                                       /* Esc sin campo: cerrar */
    printf("   %d capturas\n", g_shots);
    TEST_MAIN_END("gestor_app_733");
}
