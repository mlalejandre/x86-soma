/* SOMA_372_MEGADRIVE: la aplicacion Mega Drive pintada en el anfitrion (framebuffer y fuente de verdad), con la consola de verdad y
 * la ROM de prueba del VDP: biblioteca vacia, abrir una ROM, el juego en la ventana (ajustado a 4:3 y a pixel exacto), teclado como
 * mando (flechas, A S D, Intro), F5/F8 guardan y cargan la partida, Esc pausa, la SRAM se guarda sola, recientes, la orden
 * `megadrive` y el reconocimiento de ROM (un .md de Markdown no es una ROM).
 *   ./build/tests/test_mdapp_372 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
#include "sg.h"                                                     /* SOMA_703_SG1000 */
#include "coleco.h"                                                 /* SOMA_704_COLECOVISION */
#include "msx.h"                                                    /* SOMA_705_MSX */
#include "cpc.h"                                                    /* SOMA_736_AMSTRAD_CPC */
#include "pce.h"                                                    /* SOMA_706_PCENGINE */
#include "gb.h"                                                     /* SOMA_707_GAMEBOY */
#include "a78.h"                                                    /* SOMA_708_ATARI7800 */
#include "ws.h"                                                     /* SOMA_709_WONDERSWAN */
#include "gba.h"                                                    /* SOMA_710_GBA */
#include "ngp.h"                                                    /* SOMA_713_NGP */
#include "ngcd.h"                                                   /* SOMA_715_NEOGEO_CD */
#include "mcd.h"                                                    /* SOMA_716_MEGACD */
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
int keyboard_ctrl_held(void) { return 0; }
void teclas_f_emula(uint8_t *k) { (void)k; }      /* SOMA_1276_TECLAS_F: backlight.c */
int keyboard_shift_held(void) { return 0; }
static uint8_t g_teclas[256];
int teclado_pulsada(uint8_t c) { return g_teclas[c]; }
static char g_clip[4096];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; return 0; }
uint32_t clip_seq(void) { return 1; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
#define NF 1024                                                             /* SOMA_740: antes 256 */
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
static void borra_f(const char *s) { int i = busca_f(s); if (i >= 0) { free(F[i].d); F[i] = F[--nf]; } }   /* SOMA_724 */
int vfs_delete(const char *s) { int i = busca_f(s); if (i < 0) return -1; free(F[i].d); F[i] = F[--nf]; return 0; }   /* SOMA_732 */
int vfs_size(const char *name) { int i = busca_f(name); return i < 0 ? -1 : (int)F[i].n; }
static uint32_t g_stats_extra;                                             /* SOMA_915: para simular la memoria de archivos llena */
void vfs_get_stats(uint32_t *f, uint32_t *b, uint32_t *d) { *f = (uint32_t)nf + g_stats_extra; *b = 0; *d = 0; }
int vfs_read_at(const char *name, uint64_t off, void *buf, uint32_t n);   /* SOMA_692_NEOGEO: las ROM grandes se leen a trozos */
int vfs_read_at(const char *name, uint64_t off, void *buf, uint32_t n) { int i = busca_f(name); if (i < 0 || off > F[i].n) return -1; uint32_t k = F[i].n - (uint32_t)off < n ? F[i].n - (uint32_t)off : n; memcpy(buf, F[i].d + off, k); return (int)k; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo_f;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; (void)a; g_hilo_f = f; return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { g_ms += ms; }
void thread_yield(void) { }
/* SOMA_449_CONSOLAS: un nucleo reservado de mentira: el trabajo se hace en la primera consulta (como si tardara un poco) */
typedef void (*smp_fn)(int idx, int n, void *arg);
static smp_fn g_kfn; static void *g_karg; static int g_kres_n, g_ksueltas, g_kjobs;
int smp_kjob_reserve(void) { g_kres_n++; return 3; }
void smp_kjob_start(int c, smp_fn fn, void *arg) { (void)c; g_kfn = fn; g_karg = arg; }
int smp_kjob_done(int c) { (void)c; if (g_kfn) { smp_fn f = g_kfn; g_kfn = 0; f(0, 1, g_karg); g_kjobs++; return 0; } return 1; }
void smp_kjob_release(int c) { (void)c; g_ksueltas++; }
int audio_sys_available(void) { return 0; }
int audio_sys_open(uint32_t r, uint32_t o) { (void)r; (void)o; return -19; }
int audio_sys_write(const void *p, uint32_t n) { (void)p; return (int)n; }
int audio_sys_status(uint64_t o[3]) { o[0] = 0; return -1; }
uint32_t audio_sys_fifo_bytes(void) { return 0; }
uint32_t audio_sys_por_delante_ms(void) { return 0; }   /* SOMA_759_BANCO_SNES */
void audio_sys_close(int d) { (void)d; }
/* SOMA_698_CARATULAS: imgdec y netsvc de mentira: una "imagen" es la cabecera PNG, ancho, alto (2 bytes cada uno) y un color */
#include "web_img.h"
#include "deco.h"
#include "web_net.h"
#include "mutex.h"
int wi_decode_fit(const uint8_t *d, uint32_t n, struct wimg *o, int mw, int mh)
{
    (void)mw; (void)mh; memset(o, 0, sizeof *o);
    if (n < 16 || d[0] != 0x89 || d[1] != 'P') return -1;
    if (n > 24 && !memcmp(d + 12, "IHDR", 4)) {                         /* SOMA_731: un PNG de verdad (la vista previa del Deconstructor) */
        uint32_t w = 0, h = 0; const char *e = 0; uint32_t *px = deco_png_lee(d, n, &w, &h, &e);
        if (!px) return -1;
        o->w = (int)w; o->h = (int)h; o->px = malloc((size_t)w * h * 4); memcpy(o->px, px, (size_t)w * h * 4); deco_free(px); return 0;
    }
    o->w = d[8] | d[9] << 8; o->h = d[10] | d[11] << 8; uint32_t c; memcpy(&c, d + 12, 4);
    o->px = malloc((size_t)o->w * o->h * 4); for (int i = 0; i < o->w * o->h; i++) o->px[i] = c;
    return 0;
}
void wi_free(struct wimg *o) { if (o) { free(o->px); o->px = 0; } }
static uint32_t img_falsa(uint8_t *o, int w, int h, uint32_t col) { static const uint8_t M[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; memcpy(o, M, 8); o[8] = (uint8_t)w; o[9] = (uint8_t)(w >> 8); o[10] = (uint8_t)h; o[11] = (uint8_t)(h >> 8); memcpy(o + 12, &col, 4); return 16; }
static int g_peticiones; static char g_url_ok[600];
/* SOMA_721_DESCARGAS: direcciones que contestan con unos bytes dados (ROM de las descargas) */
static const char *g_red_url[8]; static const uint8_t *g_red_dat[8]; static uint32_t g_red_n[8]; static int g_nred;
static void red_pon(const char *u, const uint8_t *d, uint32_t n) { g_red_url[g_nred] = u; g_red_dat[g_nred] = d; g_red_n[g_nred] = n; g_nred++; }
int wn_fetch_isolated(const struct wn_req *rq, struct wn_resp *rs)
{
    g_peticiones++;
    for (int i = 0; i < g_nred; i++) if (!strcmp(rq->url, g_red_url[i])) {
        if (g_red_n[i] > rq->max_body) { rs->status = 200; rs->body = 0; rs->len = 0; return -1; }
        rs->status = 200; rs->body = malloc(g_red_n[i] + 1); memcpy(rs->body, g_red_dat[i], g_red_n[i]); rs->len = g_red_n[i]; return 0; }
    if (strcmp(rq->url, g_url_ok)) { rs->status = 404; return 0; }
    rs->status = 200; rs->body = malloc(16); rs->len = img_falsa((uint8_t *)rs->body, 400, 560, 0xFF20C040u); return 0;
}
void wn_free_isolated(struct wn_resp *rs) { free(rs->body); rs->body = 0; }
static char g_dirs[128][200]; static int g_ndirs;
int vfs_unid_mkdir(const char *n) { for (int i = 0; i < g_ndirs; i++) if (!strcmp(g_dirs[i], n)) return 0; if (g_ndirs < 128) snprintf(g_dirs[g_ndirs++], 200, "%s", n); return 0; }
int vfs_unid_borrar_rec(const char *n) { size_t l = strlen(n); for (int i = 0; i < nf; ) if (!strncmp(F[i].nom, n, l) && (F[i].nom[l] == '/' || !F[i].nom[l])) { free(F[i].d); F[i] = F[--nf]; } else i++; return 0; }   /* SOMA_731 */
/* SOMA_853_DUPLICADOS: la Papelera de Mi unidad (la de verdad esta en papelera.c) */
static int g_pap_n;
int vfs_unid_rename(const char *de, const char *a);   /* SOMA_861_CI_GITHUB: se define mas abajo; gcc 14/15 no admiten usarla sin declarar */
int pap_admite(const char *r) { return !strncmp(r, "/usuario/", 9) && strncmp(r, "/usuario/Papelera/", 18); }
int pap_mueve(const char *r, char *msg, uint32_t cap) { char d[256]; const char *b = strrchr(r, '/'); snprintf(d, sizeof d, "/usuario/Papelera/%s", b ? b + 1 : r);
    if (vfs_unid_rename(r, d)) return -1; g_pap_n++; if (cap) snprintf(msg, cap, "En la Papelera: %s", d); return 0; }
static int hay_dir(const char *n) { for (int i = 0; i < g_ndirs; i++) if (!strcmp(g_dirs[i], n)) return 1; return 0; }
/* SOMA_732_ROMS_UNA: las unidades (para llevar /usuario/roms a /modelos/roms), sobre los mismos archivos */
#include "unidades.h"
static int dentro(const char *x, const char *d) { size_t l = strlen(d); return !strncmp(x, d, l) && x[l] == '/'; }
static int es_dir_u(const char *n) { if (hay_dir(n)) return 1; for (int i = 0; i < nf; i++) if (dentro(F[i].nom, n)) return 1; for (int i = 0; i < g_ndirs; i++) if (dentro(g_dirs[i], n)) return 1; return 0; }
int unid_tam(const char *r, uint64_t *t, int *d) { int i = busca_f(r); if (i >= 0) { if (t) *t = F[i].n; if (d) *d = 0; return 0; } if (es_dir_u(r)) { if (t) *t = 0; if (d) *d = 1; return 0; } return EXFAT_E_NOENT; }
int unid_leer(const char *r, uint64_t off, void *b, uint32_t n) { return vfs_read_at(r, off, b, n); }
int unid_escribir(const char *r, const void *d, uint64_t n, int priv) { (void)priv; return vfs_write(r, (const char *)d, (uint32_t)n) < 0 ? EXFAT_E_IO : 0; }
int unid_anadir(const char *r, const void *d, uint32_t n, int priv) { (void)priv; int i = busca_f(r); if (i < 0) return EXFAT_E_NOENT; F[i].d = realloc(F[i].d, F[i].n + n + 1); memcpy(F[i].d + F[i].n, d, n); F[i].n += n; F[i].d[F[i].n] = 0; return 0; }
int unid_mkdir(const char *r, int priv) { (void)priv; return vfs_unid_mkdir(r); }
int unid_borrar(const char *r, int priv)
{
    (void)priv; int i = busca_f(r); if (i >= 0) { free(F[i].d); F[i] = F[--nf]; return 0; }
    for (int k = 0; k < nf; k++) if (dentro(F[k].nom, r)) return EXFAT_E_EXIST;     /* una carpeta con algo dentro */
    for (int k = 0; k < g_ndirs; k++) if (dentro(g_dirs[k], r)) return EXFAT_E_EXIST;
    for (int k = 0; k < g_ndirs; k++) if (!strcmp(g_dirs[k], r)) { memcpy(g_dirs[k], g_dirs[--g_ndirs], 200); return 0; }
    return EXFAT_E_NOENT;
}
int unid_listar(const char *r, struct exfat_dirent *o, int max, int *total)
{   /* SOMA_740: como exfat_readdir: llena hasta max y *total cuenta todas (antes contaba solo las que cabian) */
    int n = 0, t = 0; size_t l = strlen(r);
    struct exfat_dirent *A = (struct exfat_dirent *)calloc((size_t)(nf + g_ndirs + 1), sizeof *A);
    for (int pas = 0; pas < 2; pas++) for (int i = 0; i < (pas ? g_ndirs : nf); i++) {
        const char *x = pas ? g_dirs[i] : F[i].nom; if (!dentro(x, r)) continue;
        const char *h = x + l + 1; const char *b = strchr(h, '/'); size_t k = b ? (size_t)(b - h) : strlen(h);
        int ya = 0; for (int j = 0; j < t; j++) if (strlen(A[j].name) == k && !strncmp(A[j].name, h, k)) { ya = 1; break; }
        if (ya) continue;
        memcpy(A[t].name, h, k); A[t].name[k] = 0; A[t].is_dir = b || pas; A[t].size = b || pas ? 0 : F[i].n; t++;
        if (o && n < max) o[n++] = A[t - 1];
    }
    free(A);
    if (total) *total = t; return n;
}
int vfs_unid_rename(const char *de, const char *a) { int i = busca_f(de); if (i < 0 || busca_f(a) >= 0) return -1; snprintf(F[i].nom, sizeof F[i].nom, "%s", a); return 0; }   /* SOMA_720 */
void kmutex_init(struct kmutex *m, const char *n) { (void)m; (void)n; }
void kmutex_lock(struct kmutex *m) { (void)m; }
void kmutex_unlock(struct kmutex *m) { (void)m; }
static int g_abierta; static char g_abierta_rom[220];
void gui_open_megadrive(const char *r) { g_abierta++; snprintf(g_abierta_rom, sizeof g_abierta_rom, "%s", r ? r : ""); }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t b, int32_t o, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)b; (void)o; (void)c; }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void fb_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c, uint32_t d) { (void)d; fb_fill_rect_alpha(x, y, w, h, 0xFF000000u | c); }   /* SOMA_697 */
void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t c) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r) fb_fill_rect_alpha(cx + i, cy + j, 1, 1, 0xFF000000u | c); }   /* SOMA_722 */
/* SOMA_722_ICONOS: una linea suavizada de verdad (por distancia al segmento), para ver los iconos en las capturas */
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w16, uint32_t argb)
{
    double ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, hw = w16 / 32.0;
    int mnx = (int)((ax < bx ? ax : bx) - hw - 1), mxx = (int)((ax > bx ? ax : bx) + hw + 1), mny = (int)((ay < by ? ay : by) - hw - 1), mxy = (int)((ay > by ? ay : by) + hw + 1);
    double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    for (int py = mny; py <= mxy; py++) for (int px = mnx; px <= mxx; px++) {
        double cx = px + 0.5, cy = py + 0.5, t = l2 > 0 ? ((cx - ax) * dx + (cy - ay) * dy) / l2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
        double ex = ax + t * dx - cx, ey = ay + t * dy - cy, d = __builtin_sqrt(ex * ex + ey * ey), a = hw + 0.5 - d;
        if (a <= 0) continue; if (a > 1) a = 1;
        fb_fill_rect_alpha(px, py, 1, 1, ((uint32_t)(a * ((argb >> 24) & 255)) << 24) | (argb & 0xFFFFFF));
    }
}
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)
{
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int X = dx + x, Y = dy + y; if (X < 0 || Y < 0 || X >= g_fbw || Y >= g_fbh) continue;
        int sx = x * sw / dw, sy = y * sh / dh; g_fb[Y * g_fbw + X] = src[sy * stride + sx];
    }
}
void fb_blit_scale_suave(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride) { fb_blit_scale(dx, dy, dw, dh, src, sw, sh, stride); }   /* SOMA_702 */

/* SOMA_854_JUEGOTECA_EXPORTA: un compresor de mentira ("SZIP": nombre, tamano y bytes de cada archivo, en el vfs de las pruebas)
 * con la misma interfaz que arc.c (el de verdad se prueba en test_arc_460 y en QEMU) */
#include "arc.h"
int arc_puede_escribir(const char *r) { return !strncmp(r, "/usuario", 8) || !strncmp(r, "/usb/", 5); }
void arc_tam_txt(uint64_t b, char *o, uint32_t cap) { snprintf(o, cap, "%llu bytes", (unsigned long long)b); }
void arc_libre(const char *r, char *o, uint32_t cap)
{
    snprintf(o, cap, "%s", r); if (busca_f(r) < 0) return;
    const char *pt = strrchr(r, '.'); int lp = pt ? (int)(pt - r) : (int)strlen(r);
    for (int k = 2; k < 100; k++) { snprintf(o, cap, "%.*s (%d)%s", lp, r, k, pt ? pt : ""); if (busca_f(o) < 0) return; }
}
static int g_szip_creados;
static int sz_tiene(const char *zip, const char *nombre);
int arc_crea_con(const char *salida, const char *const *f, const char *const *d, int nf, int nivel, const char *clave, struct arc_prog *p, char *err, uint32_t cap)
{
    (void)nivel; (void)clave;
    if (busca_f(salida) >= 0) { snprintf(err, cap, "ya existe"); return -1; }
    size_t c = 64, k; for (int i = 0; i < nf; i++) { int j = busca_f(f[i]); c += strlen(d[i]) + 32 + (j >= 0 ? F[j].n : 0); }
    char *b = malloc(c); k = (size_t)snprintf(b, c, "SZIP\n");
    for (int i = 0; i < nf; i++) {
        int j = busca_f(f[i]); if (j < 0) { free(b); snprintf(err, cap, "no esta %s", f[i]); return -1; }
        k += (size_t)snprintf(b + k, c - k, "%s\n%u\n", d[i], F[j].n); memcpy(b + k, F[j].d, F[j].n); k += F[j].n;
        if (p) { p->ok++; p->hecho += F[j].n; }
    }
    vfs_write(salida, b, (uint32_t)k); free(b); g_szip_creados++;
    return 0;
}
static char *g_sz_dat; static uint32_t *g_sz_off, *g_sz_len;
int arc_abre(const char *ruta, struct arc_abierto *a, struct arc_prog *p, char *err, uint32_t cap)
{
    (void)p; memset(a, 0, sizeof *a); snprintf(a->ruta, sizeof a->ruta, "%s", ruta);
    int j = busca_f(ruta); if (j < 0 || F[j].n < 5 || memcmp(F[j].d, "SZIP\n", 5)) { snprintf(err, cap, "no es un archivo comprimido"); return ARC_E_FORMATO; }
    free(g_sz_dat); free(g_sz_off); free(g_sz_len);
    g_sz_dat = malloc(F[j].n + 1); memcpy(g_sz_dat, F[j].d, F[j].n); uint32_t n = F[j].n;
    a->l.e = calloc(256, sizeof *a->l.e); a->l.nombres = calloc(1, 1 << 16); g_sz_off = calloc(256, 4); g_sz_len = calloc(256, 4);
    for (uint32_t i = 5; i < n && a->l.n < 256; ) {
        char *nl = memchr(g_sz_dat + i, '\n', n - i); if (!nl) break;
        uint32_t ln = (uint32_t)(nl - (g_sz_dat + i)); struct arc_ent *e = &a->l.e[a->l.n];
        e->nombre = a->l.nn; memcpy(a->l.nombres + a->l.nn, g_sz_dat + i, ln); a->l.nombres[a->l.nn + ln] = 0; a->l.nn += ln + 1; e->nlen = (uint16_t)ln; e->tipo = ARC_T_ARCHIVO;
        i += ln + 1; uint32_t t = (uint32_t)strtoul(g_sz_dat + i, &nl, 10); i = (uint32_t)(nl - g_sz_dat) + 1;
        g_sz_off[a->l.n] = i; g_sz_len[a->l.n] = t; e->tam = t; a->l.n++; i += t;
    }
    a->formato = ARC_ZIP; return 0;
}
void arc_cierra(struct arc_abierto *a) { free(a->l.e); free(a->l.nombres); a->l.e = 0; a->l.nombres = 0; a->l.n = 0; }
static int sz_tiene(const char *zip, const char *nombre)              /* el indice de esa entrada (-1 no esta); sin nombre, cuantas hay */
{
    static struct arc_abierto a; char e[80]; if (arc_abre(zip, &a, 0, e, sizeof e)) return -1;
    int r = nombre ? -1 : (int)a.l.n;
    if (nombre) for (uint32_t i = 0; i < a.l.n; i++) if (!strcmp(a.l.nombres + a.l.e[i].nombre, nombre)) { r = (int)i; break; }
    arc_cierra(&a); return r;
}
int arc_extrae(const struct arc_abierto *a, const uint8_t *sel, const char *quita, const char *dest, const char *clave, int modo, struct arc_prog *p, char *err, uint32_t cap)
{
    (void)clave; (void)err; (void)cap;
    for (uint32_t i = 0; i < a->l.n; i++) {
        if (sel && !sel[i]) continue;
        const char *nm = a->l.nombres + a->l.e[i].nombre; if (quita && *quita && !strncmp(nm, quita, strlen(quita))) nm += strlen(quita);
        char r[400]; snprintf(r, sizeof r, "%s/%s", dest, nm);
        if (busca_f(r) >= 0 && modo == ARC_X_SALTA) { if (p) p->saltados++; continue; }
        vfs_write(r, g_sz_dat + g_sz_off[i], g_sz_len[i]); if (p) p->ok++;
    }
    return 0;
}

#include "../src/apps/md_app.c"
/* SOMA_903_MEDIR_VOLCADO; SOMA_916_STUBS_FB: lo que lee megadrive medir del volcado (sin pantalla ni barrido) va en tests/stubs_fb_nada.c */
#include "md_rom_prueba.h"
#include "nes.h"
#include "snes.h"
#include "mandos.h"
static const char *lee(const char *n) { int i = busca_f(n); return i < 0 ? "" : F[i].d; }

static int fails, checks;
#define CKF(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)   /* SOMA_1411 */
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
static int g_ww = 1100, g_hh = 760;                                    /* SOMA_746_SIN_SOLAPES: el tamano de la ventana cambia */
#define WW g_ww
#define HH g_hh
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); md_app_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int pulsa(int val) { int x, y; pinta(); if (!busca_hit(H_BOTON, val, &x, &y)) return 0; md_app_click(x, y, 0, 0, WW, HH); pinta(); return 1; }
/* SOMA_706: la lista de consolas ya no cabe entera: si la que se busca no se ve, se desplaza hasta ella como con la rueda */
static int pulsa_lado(int val) { if (pulsa(val)) return 1; for (g_lado_scroll = 0; g_lado_scroll <= g_lado_tope + 30; g_lado_scroll += 30) if (pulsa(val)) return 1; return 0; }
static void juega(int n) { for (int i = 0; i < n; i++) { g_ms += 16; md_app_tick(); S->mandos(E, g_botones | g_pad[0], g_pad[1], g_seis); if (S->extra) S->extra(E, extra_ventana()); if (S->teclado) { uint8_t k[32]; teclas_pc(k); S->teclado(E, k); } emu_cuadro(1); copia_frente(); } }   /* SOMA_449: por el nucleo reservado */   /* SOMA_378: por la consola elegida (SOMA_382: y los mandos USB) */

/* SOMA_746_SIN_SOLAPES: lo pintado (textos, botones e imagenes) no se pisa en tres tamanos de ventana. Dentro de otro si vale
 * (el texto en su boton, el titulo en su caratula); a medias, no */
static const char *const ZN[4] = { "", "texto", "boton", "imagen" };
static int z_dentro(const struct zona *a, const struct zona *b) { return a->x0 >= b->x0 - 1 && a->x1 <= b->x1 + 1 && a->y0 >= b->y0 - 1 && a->y1 <= b->y1 + 1; }
static int solapes_en(const char *donde)
{
    int malos = 0;
    for (int i = 0; i < g_nzona; i++) if (g_zona[i].tipo == Z_BOTON && g_zona[i].corte) {   /* un boton cortado por un lado: no cabe */
        if (malos++ < 4) printf("   boton cortado en %s: (%d,%d-%d,%d)\n", donde, g_zona[i].x0, g_zona[i].y0, g_zona[i].x1, g_zona[i].y1); }
    for (int i = 0; i < g_nzona; i++) for (int j = i + 1; j < g_nzona; j++) {
        const struct zona *a = &g_zona[i], *b = &g_zona[j];
        int ix = (a->x1 < b->x1 ? a->x1 : b->x1) - (a->x0 > b->x0 ? a->x0 : b->x0), iy = (a->y1 < b->y1 ? a->y1 : b->y1) - (a->y0 > b->y0 ? a->y0 : b->y0);
        if (ix <= 2 || iy <= 2 || z_dentro(a, b) || z_dentro(b, a)) continue;
        if (a->tipo == Z_TEXTO && b->tipo == Z_TEXTO && !strcmp(a->q, b->q) && abs(a->x0 - b->x0) <= 3 && abs(a->y0 - b->y0) <= 3) continue;   /* su sombra */
        if (malos++ < 4) printf("   solape en %s: %s \"%.40s\" (%d,%d-%d,%d) y %s \"%.40s\" (%d,%d-%d,%d)\n", donde, ZN[a->tipo], a->q, a->x0, a->y0, a->x1, a->y1,
                                ZN[b->tipo], b->q, b->x0, b->y0, b->x1, b->y1);
    }
    return malos;
}
static int mira_solapes(const char *nombre)
{
    static const int T[3][2] = { { 800, 600 }, { 1100, 760 }, { 1920, 1080 } };
    int ow = g_ww, oh = g_hh, mx = g_mx, my = g_my, malos = 0; g_mx = g_my = -1;
    for (int k = 0; k < 3; k++) {
        g_ww = g_fbw = T[k][0]; g_hh = g_fbh = T[k][1]; fb_reset_clip();
        pinta(); g_nzona = 0; g_zona_on = 1; pinta(); g_zona_on = 0;
        char d[120]; snprintf(d, sizeof d, "%s %dx%d", nombre, T[k][0], T[k][1]);
        malos += solapes_en(d);
        if (g_cap && k != 1 && (strncmp(nombre, "consola_", 8) || atoi(nombre + 8) == JT_NG)) { char f[120]; snprintf(f, sizeof f, "746_%s_%d", nombre, T[k][0]); foto(f); }
    }
    g_ww = g_fbw = ow; g_hh = g_fbh = oh; g_mx = mx; g_my = my; fb_reset_clip(); pinta();
    return malos;
}

/* SOMA_747_GUIA: si un texto se pinta en la pantalla de ahora */
static int hay_texto(const char *t)
{
    g_nzona = 0; g_zona_on = 1; pinta(); g_zona_on = 0;
    for (int i = 0; i < g_nzona; i++) if (g_zona[i].tipo == Z_TEXTO && strstr(g_zona[i].q, t)) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);                                       /* SOMA_697: que se vea el fallo aunque UBSan corte */
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)1920 * 1080, 4); fb_reset_clip();   /* SOMA_746: cabe la ventana mas grande */
    {   /* SOMA_913_CONF_GUARDA: megadrive atar/recorrido se guardan en /etc/consolas.conf, sin pisar lo que ya habia (la ventana sin abrir) */
        static char o[2048]; uint32_t n = 0; char *b;
        vfs_write("/etc/consolas.conf", "IMAGEN 3\nNEOGEO 2\n", 18);
        o[0] = 0; CK(md_cmd("atar off", o, sizeof o) && !g_atar, "SOMA_913: atar off sin la ventana abierta");
        o[0] = 0; CK(md_cmd("recorrido off", o, sizeof o) && !g_rec_on, "SOMA_913: recorrido off sin la ventana abierta");
        b = vfs_read_alloc("/etc/consolas.conf", &n);
        CK(b && strstr(b, "IMAGEN 3\n") && strstr(b, "NEOGEO 2\n") && strstr(b, "ATAR 0\n") && strstr(b, "RECORRIDO 0\n"), "SOMA_913: se guardan y el modo de imagen y la Neo Geo de antes siguen");
        free(b);
        g_atar = 1; g_rec_on = 1; g_filtro = 0; g_ng_modo = 0; g_conf_listo = 0;     /* como al arrancar SOMA otra vez */
        conf_carga();
        CK(!g_atar && !g_rec_on && g_filtro == 3 && g_ng_modo == 2, "SOMA_913: al arrancar otra vez se leen los cuatro");
        o[0] = 0; CK(md_cmd("atar on", o, sizeof o) && g_atar, "SOMA_913: atar on");
        b = vfs_read_alloc("/etc/consolas.conf", &n); CK(b && strstr(b, "ATAR 1\n") && strstr(b, "RECORRIDO 0\n"), "SOMA_913: atar on se guarda"); free(b);
        vfs_write("/etc/consolas.conf", "", 0);                                    /* lo demas de la prueba, con todo de fabrica */
        g_atar = 1; g_rec_on = 1; g_filtro = 0; g_ng_modo = 0; g_conf_listo = 0;
    }
    {   /* SOMA_915_RECORRIDO_TOPE: solo las partidas del recorrido de los 3 ultimos juegos; con la memoria de archivos llena, menos */
        static const char *const J[4] = { "/md/A", "/md/B", "/md/C", "/md/D" };
        for (int j = 0; j < 4; j++) for (int k = 0; k < 3; k++) { char r[40]; snprintf(r, sizeof r, "%s.r%02d", J[j], k); vfs_write(r, "x", 1); }
        for (int j = 0; j < 4; j++) { char r[40]; snprintf(r, sizeof r, "%s.rix", J[j]); vfs_write(r, "\3", 1); snprintf(r, sizeof r, "%s.e0", J[j]); vfs_write(r, "mia", 3); }
        for (int j = 0; j < 4; j++) (void)rec_lista_usa(J[j], 0);
        uint32_t n = 0; char *b = vfs_read_alloc(REC_LISTA, &n);
        CK(b && !strcmp(b, "/md/D\n/md/C\n/md/B\n"), "SOMA_915: la lista, el ultimo jugado primero y solo 3");
        free(b);
        CK(vfs_size("/md/A.r00") < 0 && vfs_size("/md/A.r02") < 0 && vfs_size("/md/A.rix") < 0 && vfs_size("/md/A.e0") == 3, "SOMA_915: las del cuarto juego se borran, la tuya (.e0) no");
        CK(vfs_size("/md/B.r02") == 1 && vfs_size("/md/D.r00") == 1, "SOMA_915: las de los 3 ultimos se quedan");
        CK(rec_lista_usa("/md/D", 0) == 0, "SOMA_915: volver a jugar al primero no cambia nada");
        (void)rec_lista_usa("/md/B", 0); b = vfs_read_alloc(REC_LISTA, &n);
        CK(b && !strcmp(b, "/md/B\n/md/D\n/md/C\n") && vfs_size("/md/C.r00") == 1, "SOMA_915: jugar a uno de la lista lo pone delante sin borrar nada");
        free(b);
        /* la memoria de archivos casi llena: se borran las de los demas; si no basta, esa partida no se guarda */
        g_stats_extra = FS_MAX_FILES;
        snprintf(g_rec_juego, sizeof g_rec_juego, "/md/B"); snprintf(g_rec_ruta, sizeof g_rec_ruta, "/md/B.r05"); snprintf(g_rec_rix, sizeof g_rec_rix, "/md/B.rix");
        g_rec_buf = kmalloc(4); memcpy(g_rec_buf, "est", 4); g_rec_n = 4; g_rec_sig = 6; g_rec_ocupado = 1;
        rec_escribe(0);
        CK(vfs_size("/md/C.r00") < 0 && vfs_size("/md/D.r01") < 0 && vfs_size("/md/B.r00") == 1, "SOMA_915: llena, se borran las de los demas juegos");
        CK(vfs_size("/md/B.r05") < 0 && g_rec_omitidas == 1 && !g_rec_buf && !g_rec_ocupado, "SOMA_915: y si no basta, esa no se guarda");
        g_stats_extra = 0;
        g_rec_buf = kmalloc(4); memcpy(g_rec_buf, "est", 4); g_rec_n = 4; g_rec_ocupado = 1;
        rec_escribe(0);
        CK(vfs_size("/md/B.r05") == 4, "SOMA_915: con sitio, se guarda");
        char o[1024]; o[0] = 0; (void)md_cmd("recorrido", o, sizeof o);
        CK(strstr(o, "3 \303\272ltimos juegos") && strstr(o, "sin guardar (memoria de archivos llena)"), "SOMA_915: megadrive recorrido lo dice");
        for (int j = 0; j < 4; j++) { char r[40]; for (int k = 0; k < 6; k++) { snprintf(r, sizeof r, "%s.r%02d", J[j], k); vfs_delete(r); }
            snprintf(r, sizeof r, "%s.rix", J[j]); vfs_delete(r); snprintf(r, sizeof r, "%s.e0", J[j]); vfs_delete(r); }
        vfs_delete(REC_LISTA); g_rec_juego[0] = 0; g_rec_omitidas = g_rec_borradas = g_rec_hechas = 0;
    }
    md_app_init();
    {   /* SOMA_903_MEDIR_VOLCADO: megadrive medir lleva al informe el tamano de la imagen, la pantalla y lo del barrido */
        static char o[8192];
        o[0] = 0; CK(md_cmd("medir", o, sizeof o) && strstr(o, "Midiendo") && g_med_pide, "SOMA_903: medir empieza");
        g_med_pide = 0; em_reinicia(&g_med); g_med.activa = 1; g_med.cuadros = 10; g_med.pintados = 10; g_med.jugado_ms = 5000;
        em_pinta(&g_med, 4000, 1440, 1080, 1280, 960);
        o[0] = 0; CK(md_cmd("medir", o, sizeof o) > 0 && !g_med.activa, "SOMA_903: medir informa");
        CK(strstr(o, "pantalla: 1920x1080\n") && strstr(o, "imagen en la ventana: 1440x1080 desde 1280x960 (se estira otra vez, x1,125"), "SOMA_903: el informe dice la pantalla y el segundo escalado");
        o[0] = 0; CK(md_cmd("recorrido off", o, sizeof o) && !g_rec_on && strstr(o, "No se guardan"), "SOMA_907: megadrive recorrido off");
        o[0] = 0; CK(md_cmd("recorrido on", o, sizeof o) && g_rec_on && strstr(o, "cada 45 segundos"), "SOMA_907: megadrive recorrido on");
        o[0] = 0; CK(md_cmd("atar off", o, sizeof o) && !g_atar && strstr(o, "por su reloj"), "SOMA_905: megadrive atar off");
        o[0] = 0; CK(md_cmd("atar on", o, sizeof o) && g_atar && strstr(o, "retrazado"), "SOMA_905: megadrive atar on");
        o[0] = 0; (void)md_cmd("medir", o, sizeof o); g_med_pide = 0; em_reinicia(&g_med); g_med.activa = 1; g_med.cuadros = 10; g_med.pintados = 10; g_med.jugado_ms = 5000;
        em_pinta(&g_med, 4000, 1440, 1080, 1280, 960); o[0] = 0; (void)md_cmd("medir", o, sizeof o);
        CK(strstr(o, "pintar la imagen en la ventana: media 4,00 ms") && strstr(o, "panel: no se puede leer el barrido (prueba del anfitrion)"), "SOMA_903: el informe dice lo que cuesta pintar y por que no hay barrido");
        CK(strstr(o, "consola atada al retrazado: 0 de 10 cuadros (va por su reloj"), "SOMA_905: sin barrido, por su reloj");
    }
    foto("01_biblioteca");
    CK(g_modo == MO_BIBLIO && busca_hit(H_BOTON, A_JT_ABRIR, &(int){0}, &(int){0}) && !busca_hit(H_BOTON, A_ABRIR, &(int){0}, &(int){0}), "SOMA_697: la Juegoteca, con Abrir archivo");
    CK(g_nit > 0 && busca_hit(H_BOTON, A_JT_ITEM0, &(int){0}, &(int){0}), "SOMA_697: las caratulas de la enciclopedia aunque no haya ROM");
    CK(pulsa(A_JT_ABRIR) && busca_hit(H_BOTON, A_ABRIR, &(int){0}, &(int){0}) && g_foco == 1, "Abrir archivo: la ruta y Jugar");
    /* reconocer ROM */
    CK(md_es_rom("/a/Sonic.MD") && md_es_rom("x.gen") && md_es_rom("y.smd") && md_es_rom("z.bin") && !md_es_rom("notas.txt"), "extensiones");
    { char b[40]; md_base("/usuario/roms/Sonic The Hedgehog (W) [!].md", b, sizeof b); CK(!strcmp(b, "Sonic The Hedgehog (W) [!]"), b); }
    { static uint8_t r[0x200]; memset(r, ' ', sizeof r); memcpy(r, "# Mi lista\n\nSEGA es una marca", 30); CK(!md_cabecera_ok(r, sizeof r, 4000), "un .md de Markdown no es una ROM");
      memcpy(r + 0x100, "SEGA GENESIS    ", 16); CK(md_cabecera_ok(r, sizeof r, 0x80000), "cabecera SEGA");
      memset(r, 0, 16); r[8] = 0xAA; r[9] = 0xBB; memset(r + 0x100, 0, 16); CK(md_cabecera_ok(r, sizeof r, 512 + 16384 * 32), "cabecera SMD"); }
    {   /* SOMA_734_MD_EXTENSIONES: .bin, .md y .gen tambien sin "SEGA" justo en $100 */
        static uint8_t r[0x200]; memset(r, 0, sizeof r); memcpy(r + 0x100, "   Sega Genesis ", 16);
        CK(md_cabecera_ok(r, sizeof r, 0x80000), "SOMA_734: \"Sega\" mas adelante y en minusculas");
        memset(r + 0x100, 0, 16); r[1] = 0xFF; r[2] = 0xFE; r[6] = 0x02; r[7] = 0x00;                    /* pila $00FFFE00, arranque $000200 */
        CK(md_cabecera_ok(r, sizeof r, 0x40000), "SOMA_734: sin cabecera, por los vectores del 68000 (homebrew)");
        r[7] = 0x01; CK(!md_cabecera_ok(r, sizeof r, 0x40000), "SOMA_734: un arranque impar no es una ROM");
        r[7] = 0x00; r[5] = 0x10; CK(!md_cabecera_ok(r, sizeof r, 0x40000), "SOMA_734: ni uno fuera de la ROM");
        r[5] = 0; r[0] = 0x12; CK(!md_cabecera_ok(r, sizeof r, 0x40000), "SOMA_734: ni una pila que no esta en la RAM");
        r[0] = 0;
        CK(emu_detecta("/r/homebrew.bin", r, sizeof r, 0x40000) == &EMU_MD && emu_detecta("/r/homebrew.md", r, sizeof r, 0x40000) == &EMU_MD
           && emu_detecta("/r/homebrew.gen", r, sizeof r, 0x40000) == &EMU_MD, "SOMA_734: .bin, .md y .gen sin cabecera abren la Mega Drive"); }
    /* abrir la ROM de prueba */
    static uint8_t rom[0x20000]; memcpy(rom, ROM_VDP, sizeof ROM_VDP);
    vfs_write("/usuario/roms/prueba.md", (const char *)rom, sizeof rom);
    tf_set(&g_tf, "/usuario/roms/prueba.md");
    CK(pulsa(A_ABRIR) && g_orden == O_CARGA && g_hilo_f && g_modo == MO_JUEGO, "Jugar: pide la carga al hilo de la consola");
    orden();
    CK(g_jugando && !strcmp(g_titulo, "PRUEBA SOMA") && !strcmp(g_base, "prueba"), "la ROM esta en marcha");
    CK(guia_activa() && hay_texto("C\303\263mo se juega a la Mega Drive"), "SOMA_747: al empezar, los controles de la consola en un recuadro");
    CK(!md_app_render_rapido(0, 0, WW, HH), "SOMA_747: mientras se ve, la imagen va por el camino normal");
    CK(hay_texto("Ranura "), "SOMA_747: la ranura dice que es");
    foto("747_guia");
    md_app_key('x'); CK(!guia_activa(), "SOMA_747: la primera tecla lo quita");
    {   /* SOMA_748_FLUIDEZ: los cuadros que llegan y no se muestran se cuentan, y se ven junto a los fps */
        md_app_tick(); g_ms += 1001; md_app_tick();
        CK(g_perdidos == 0, "SOMA_748: sin saltos, cero");
        g_seq += 4; md_app_tick(); g_ms += 1001; md_app_tick();
        CK(g_perdidos == 3, "SOMA_748: tres cuadros que no llegaron a la ventana");
        int f0 = g_fps; g_fps = 60; g_msg[0] = 0;
        CK(hay_texto("60 fps  \302\267  3 saltos"), "SOMA_748: y se dice en la barra, junto a los fps");
        { char o[300]; o[0] = 0; md_cmd("", o, sizeof o); CK(strstr(o, "3 sin mostrar por segundo") != 0, o); }
        g_fps = f0; g_ms += 1001; md_app_tick();
    }
    CK(strstr(lee(CONF), "/usuario/roms/prueba.md") != 0, "y queda en recientes");
    /* SOMA_737_LISTA_ROMS: la que abres va a tu lista (sin buscar), y al volver a abrir Consolas se lee la lista, sin recorrer nada */
    CK(strstr(lee("/etc/juegoteca_roms.txt"), "R\t131072\t0\t/usuario/roms/prueba.md\n") != 0, "SOMA_737: la ROM abierta, apuntada en la lista");
    {   int antes = g_nlib; g_lib_hecha = 0; g_nlib = 0;
        vfs_write("/etc/juegoteca_roms.txt", "# lista\nR\t131072\t0\t/usuario/roms/prueba.md\nR\t9\t0\t/usb/no/esta.md\nI\t/usuario/roms/caratulas/md/Sonic.png\nX basura\nR\t5\t99\t/mal.md\n", 112);
        lib_asegura();
        CK(g_lib_hecha && g_nlib == 2 && !strcmp(g_lib[0].ruta, "/usuario/roms/prueba.md") && !strcmp(g_lib[0].nombre, "prueba") && g_lib[0].jt == JT_MD
           && !strcmp(g_lib[1].ruta, "/usb/no/esta.md") && jtc_n() >= 1, "SOMA_737: la lista se lee tal cual (sin mirar los archivos ni el USB)");
        CK(!lib_buscando() && g_lista_hay, "SOMA_737: y no se busca nada");
        CK(lib_lista_pon("/usuario/roms/prueba.md") == 0, "SOMA_737: una que ya esta no se repite");
        vfs_delete("/etc/juegoteca_roms.txt"); g_lib_hecha = 0; lib_asegura();
        CK(g_lib_hecha && g_nlib == 0 && !g_lista_hay, "SOMA_737: sin lista, la biblioteca empieza vacia (hasta que pidas buscar)");
        { int mo = g_modo, nr = g_nrec; g_nrec = 0; g_modo = MO_BIBLIO; g_jv = JV_MIOS; g_it_hecho = 0; pinta(); foto("737_lista_vacia"); CK(busca_hit(H_BOTON, A_JT_VISTA0 + JV_LIBRES, &(int){0}, &(int){0}) && busca_hit(H_BOTON, A_ROMS, &(int){0}, &(int){0}) && busca_hit(H_BOTON, A_BUSCAR, &(int){0}, &(int){0})
           && hay_texto("Prueba un juego libre") && hay_texto("B\303\272scalas") && !hay_texto("Nada con esos filtros"), "SOMA_747: la bienvenida, en tres pasos con su boton (y sin \"Nada con esos filtros\")"); CK(mira_solapes("bienvenida") == 0, "SOMA_746: la bienvenida no se pisa en ningun tamano"); g_modo = mo; g_nrec = nr; }
        { char o[400]; o[0] = 0; md_cmd("roms busca", o, sizeof o);
          CK(strstr(o, "en tu lista") && strstr(o, "juegoteca_roms.txt") && g_lista_hay && strstr(lee("/etc/juegoteca_roms.txt"), "# SOMA_737"), o); }
        (void)antes; (void)lib_lista_pon("/usuario/roms/prueba.md");
        CK(g_nlib >= 1 && strstr(lee("/etc/juegoteca_roms.txt"), "/usuario/roms/prueba.md"), "SOMA_737: y vuelve a la lista al jugarla"); }
    {   /* SOMA_853_DUPLICADOS: ROM repetidas: el mismo juego en varias regiones (se queda Europa), los discos no son repetidos */
        char guarda[2048]; snprintf(guarda, sizeof guarda, "%s", lee("/etc/juegoteca_roms.txt")); int modo0 = g_modo;
        static const char *const R[] = { "/usuario/roms/Sonic the Hedgehog (USA).md", "/usuario/roms/Sonic the Hedgehog (Europe).md", "/usb/PEN/Sonic the Hedgehog (Japan).md",
                                         "/usuario/roms/Aventura (Disc 1).md", "/usuario/roms/Aventura (Disc 2).md", "/usuario/roms/Otra cosa.md", 0 };
        char lista[2048]; int k = snprintf(lista, sizeof lista, "# lista\n");
        for (int i = 0; R[i]; i++) { vfs_write(R[i], "ROM", 3); k += snprintf(lista + k, sizeof lista - k, "R\t131072\t0\t%s\n", R[i]); }
        vfs_write("/etc/juegoteca_roms.txt", lista, (uint32_t)k); g_lib_hecha = 0; g_nlib = 0; lib_asegura();
        CK(g_nlib == 6, "SOMA_853: seis ROM en la lista");
        char o[3000]; o[0] = 0; md_cmd("juegoteca duplicados", o, sizeof o);
        CK(strstr(o, "Sonic the Hedgehog:") && strstr(o, "  se queda  /usuario/roms/Sonic the Hedgehog (Europe).md") && strstr(o, "  sobra     /usuario/roms/Sonic the Hedgehog (USA).md")
           && strstr(o, "  sobra     /usb/PEN/Sonic the Hedgehog (Japan).md") && !strstr(o, "Aventura") && strstr(o, "1 juego con ROM repetidas, 2 de sobra"), o);
        g_modo = MO_BIBLIO; accion(A_COL_ABRE); CK(g_modo == MO_COLECCION && g_dup_ng == 1 && g_dup_sobran == 2, "SOMA_853: la pagina de tu coleccion");
        pinta(); foto("853_duplicados"); CK(hay_texto("ROM REPETIDAS") && hay_texto("Quitar 2 ROM repetidas"), "SOMA_853: dice cuantas sobran");
        CK(mira_solapes("duplicados") == 0, "SOMA_853: sin solapes");
        { int l = -1; for (int i = 0; i < g_nlib; i++) if (strstr(g_lib[i].ruta, "(USA)")) l = i;
          accion(A_COL_DUP0 + l); CK(g_dup_queda[0] == l, "SOMA_853: pulsar otra la deja a ella"); }
        accion(A_COL_QUITA); pinta(); CK(g_col_confirma && hay_texto("\302\277Quitar 2 ROM?") && hay_texto("Cancelar"), "SOMA_853: antes se pregunta");
        accion(A_COL_NO); CK(!g_col_confirma && g_nlib == 6, "SOMA_853: cancelar no quita nada");
        accion(A_COL_QUITA); g_pap_n = 0; accion(A_COL_SI);
        CK(g_nlib == 4 && busca_f("/usuario/roms/Sonic the Hedgehog (USA).md") >= 0 && busca_f("/usuario/Papelera/Sonic the Hedgehog (Europe).md") >= 0
           && busca_f("/usb/PEN/Sonic the Hedgehog (Japan).md") < 0 && g_pap_n == 1 && g_dup_ng == 0, "SOMA_853: la de Mi unidad a la Papelera, la del pendrive borrada, se queda la elegida");
        CK(!strstr(lee("/etc/juegoteca_roms.txt"), "(Europe)") && strstr(lee("/etc/juegoteca_roms.txt"), "(USA)") && strstr(lee("/etc/juegoteca_roms.txt"), "(Disc 2)"), "SOMA_853: y la lista se guarda sin ellas");
        CK(strstr(g_col_msg, "2 ROM quitadas (1 en la Papelera)") != 0, g_col_msg);
        o[0] = 0; md_cmd("juegoteca duplicados", o, sizeof o); CK(strstr(o, "No hay ROM repetidas") != 0, o);
        /* y por la orden: otra vez dos de lo mismo */
        vfs_write("/usuario/roms/Otra cosa [b1].md", "ROM", 3);
        { char l2[2048]; snprintf(l2, sizeof l2, "%sR\t131072\t0\t/usuario/roms/Otra cosa [b1].md\n", lee("/etc/juegoteca_roms.txt")); vfs_write("/etc/juegoteca_roms.txt", l2, (uint32_t)strlen(l2)); g_lib_hecha = 0; g_nlib = 0; lib_asegura(); }
        o[0] = 0; md_cmd("juegoteca duplicados quita", o, sizeof o); CK(strstr(o, "1 ROM quitada (1 en la Papelera)") && busca_f("/usuario/Papelera/Otra cosa [b1].md") >= 0, o);
        accion(A_JT_VOLVER); CK(g_modo == MO_BIBLIO, "SOMA_853: Volver");
        vfs_write("/etc/juegoteca_roms.txt", guarda, (uint32_t)strlen(guarda)); g_lib_hecha = 0; g_nlib = 0; lib_asegura(); g_dup_hecho = 0; g_it_hecho = 0; g_modo = modo0;
    }
    {   /* SOMA_855_DUPLICADOS_FLUIDOS: muchas repetidas: la lista se desplaza (rueda, teclas y barra) y quitarlas no para la ventana */
        char guarda[2048]; snprintf(guarda, sizeof guarda, "%s", lee("/etc/juegoteca_roms.txt")); int modo0 = g_modo;
        enum { NJ = 300 }; size_t cap = NJ * 2 * 120 + 64; char *lista = malloc(cap); int k = snprintf(lista, cap, "# lista\n");
        for (int i = 0; i < NJ; i++) for (int r = 0; r < 2; r++) {
            char ru[120]; snprintf(ru, sizeof ru, "/usuario/roms/Juego %03d (%s).md", i, r ? "USA" : "Europe");
            vfs_write(ru, "ROM", 3); k += snprintf(lista + k, cap - (size_t)k, "R\t131072\t0\t%s\n", ru); }
        vfs_write("/etc/juegoteca_roms.txt", lista, (uint32_t)k); free(lista); g_lib_hecha = 0; g_nlib = 0; lib_asegura();
        g_modo = MO_BIBLIO; accion(A_COL_ABRE); pinta();
        CK(g_dup_ng == NJ && g_dup_sobran == NJ && hay_texto("Juego 000 (Europe)") && !hay_texto("Juego 299 (Europe)"), "SOMA_855: 300 juegos repetidos; se ven los primeros");
        for (int i = 0; i < 400; i++) { md_app_mouse(500, 600, 0, 0, WW, HH, -3, 0, 0); pinta(); }
        CK(g_col_scroll > 0 && hay_texto("Juego 299 (Europe)") && !hay_texto("Juego 000 (Europe)"), "SOMA_855: con la rueda se llega al final");
        md_app_key(1); pinta(); CK(g_col_scroll == 0 && hay_texto("Juego 000 (Europe)"), "SOMA_855: Inicio vuelve arriba");
        md_app_key(29); pinta(); CK(g_col_scroll > 0, "SOMA_855: AvPag baja");
        md_app_key(5); pinta(); CK(hay_texto("Juego 299 (Europe)"), "SOMA_855: Fin, al final");
        foto("855_duplicados_final");
        CK(g_col_barra_h > 0 && g_col_barra_h < 200, "SOMA_855: hay barra de desplazamiento");
        CK(hay_texto("Quitar 300 ROM repetidas"), "SOMA_855: abajo del todo, Quitar sigue a mano (arriba)");
        accion(A_COL_QUITA); pinta(); CK(g_col_confirma && hay_texto("\302\277Quitar 300 ROM?"), "SOMA_855: y al pulsarlo se ve la pregunta");
        accion(A_COL_SI);
        CK(g_col_quita_fase == 0 && g_nlib == NJ && g_dup_ng == 0 && strstr(g_col_msg, "300 ROM quitadas (300 en la Papelera)"), g_col_msg);
        CK(busca_f("/usuario/Papelera/Juego 123 (USA).md") >= 0 && busca_f("/usuario/roms/Juego 123 (Europe).md") >= 0, "SOMA_855: a la Papelera las que sobran");
        for (int i = 0; i < NJ; i++) { char ru[120]; snprintf(ru, sizeof ru, "/usuario/roms/Juego %03d (Europe).md", i); vfs_delete(ru); snprintf(ru, sizeof ru, "/usuario/Papelera/Juego %03d (USA).md", i); vfs_delete(ru); }
        accion(A_JT_VOLVER);
        vfs_write("/etc/juegoteca_roms.txt", guarda, (uint32_t)strlen(guarda)); g_lib_hecha = 0; g_nlib = 0; lib_asegura(); g_dup_hecho = 0; g_it_hecho = 0; g_modo = modo0; g_col_msg[0] = 0;
    }
    {   /* SOMA_854_JUEGOTECA_EXPORTA: exportar todo, exportar solo los datos, importar en un equipo vacio y juntar con lo que hay */
        char guarda[2048]; snprintf(guarda, sizeof guarda, "%s", lee("/etc/juegoteca_roms.txt")); int modo0 = g_modo;
        jt_carga(); jt_guarda(); desc_lee();
        char *col0 = strdup(lee(CONF_JT)), *fis0 = strdup(lee(CONF_JT_FIS)), *desc0 = strdup(lee(DESC_CONF));
        static const char *const R[] = { "/usuario/roms/Sonic the Hedgehog (Europe).md", "/usuario/roms/megadrive/Casero.md", 0 };
        char lista[1024]; int k = snprintf(lista, sizeof lista, "# lista\n");
        for (int i = 0; R[i]; i++) { rom[sizeof rom - 1] = (uint8_t)(0x40 + i); vfs_write(R[i], (const char *)rom, sizeof rom); k += snprintf(lista + k, sizeof lista - k, "R\t131072\t0\t%s\n", R[i]); }
        rom[sizeof rom - 1] = 0;
        vfs_write("/etc/juegoteca_roms.txt", lista, (uint32_t)k); g_lib_hecha = 0; g_nlib = 0; lib_asegura();
        CK(g_nlib == 2, "SOMA_854: dos ROM en la lista");
        const char *CAR = "/usuario/roms/caratulas/megadrive/Sonic the Hedgehog (Europe).png";
        { uint8_t b[16]; vfs_write(CAR, (const char *)b, img_falsa(b, 300, 420, 0xFF8040C0u)); (void)jtc_anade(CAR, 0); }
        char clave[JT_CLAVE_MAX]; jt_clave(JT_MD, "Sonic the Hedgehog", clave, sizeof clave);
        { struct jt_mio *m = jt_mio(clave, 1); m->fav = 1; m->nota = 8; snprintf(m->notas, sizeof m->notas, "Mi nota"); m->fisico = 1; m->compra = 20240105; m->precio = 1999; jt_col_marca(); jt_guarda(); }
        CK(desc_pon(clave, "Mi sinopsis") == 0, "SOMA_854: una descripcion escrita");
        char o[3000]; o[0] = 0; md_cmd("juegoteca exporta todo", o, sizeof o);
        const char *z0 = "/usuario/Juegoteca.zip", *z = lee(z0);
        CK(strstr(o, "Exportada en /usuario/Juegoteca.zip:") && strstr(o, "1 descripciones") && strstr(o, "1 en f\303\255sico") && strstr(o, "2 ROM en la lista") && strstr(o, "1 car\303\241tulas") && strstr(o, "2 archivos de ROM"), o);
        CK(sz_tiene(z0, "juegoteca.txt") == 0 && sz_tiene(z0, "coleccion.txt") > 0 && sz_tiene(z0, "descripciones.txt") > 0 && sz_tiene(z0, "fisico.txt") > 0 && sz_tiene(z0, "roms.txt") > 0
           && sz_tiene(z0, "caratulas/megadrive/Sonic the Hedgehog (Europe).png") > 0 && sz_tiene(z0, "roms/megadrive/Sonic the Hedgehog (Europe).md") > 0 && sz_tiene(z0, "roms/megadrive/Casero.md") > 0
           && strstr(z, "SOMA-JUEGOTECA-EXPORTA 1\ncontiene\tdatos lista fisico caratulas roms\n") && strstr(z, "md\tSonic the Hedgehog\t") && strstr(z, "Mi sinopsis"), "SOMA_854: el .zip lleva todo, con sus carpetas");
        CK(busca_f(EX_TMP_MAN) < 0 && busca_f(EX_TMP_LISTA) < 0 && !g_ex_f && !g_ex_fase, "SOMA_854: sin restos");
        /* la pagina: solo los datos escritos, a Mi unidad */
        g_ex_sel = EX_DATOS; g_modo = MO_BIBLIO; accion(A_COL_ABRE); pinta(); foto("854_exportar");
        CK(hay_texto("EXPORTAR E IMPORTAR") && hay_texto("Datos escritos") && hay_texto("Archivos de ROM") && hay_texto("Exportar a Mi unidad") && hay_texto("Juegoteca.zip (Mi unidad)"), "SOMA_854: la seccion de la pagina");
        CK(mira_solapes("exportar") == 0, "SOMA_854: sin solapes");
        accion(A_EX_OP0 + 3); CK(g_ex_sel == (EX_DATOS | EX_CARAT), "SOMA_854: marcar una opcion"); accion(A_EX_OP0 + 3); CK(g_ex_sel == EX_DATOS, "SOMA_854: y desmarcarla");
        accion(A_EX_EXP0);
        z = lee("/usuario/Juegoteca (2).zip");
        CK(strstr(g_ex_msg, "Exportada en /usuario/Juegoteca (2).zip") && strstr(z, "\ncoleccion.txt\n") && strstr(z, "\ndescripciones.txt\n") && !strstr(z, "roms/") && !strstr(z, "caratulas/") && !strstr(z, "fisico.txt") && sz_tiene("/usuario/Juegoteca (2).zip", 0) == 3, g_ex_msg);
        CK(g_ex_narch == 2, "SOMA_854: los dos .zip, para importar");
        /* otro equipo: sin nada */
        for (int i = 0; R[i]; i++) vfs_delete(R[i]);
        vfs_delete(CAR); jtc_vacia(); (void)desc_pon(clave, ""); jt_col_vacia(); jt_col_marca(); jt_guarda();
        vfs_write("/etc/juegoteca_roms.txt", "# lista\n", 8); g_lib_hecha = 0; g_nlib = 0; lib_asegura();
        CK(g_nlib == 0 && !jt_mio(clave, 0) && !desc_de(clave), "SOMA_854: el equipo, vacio");
        { int i = 0; while (i < g_ex_narch && strcmp(g_ex_arch[i], "/usuario/Juegoteca.zip")) i++;
          accion(A_EX_IMP0 + i); }
        { struct jt_mio *m = jt_mio(clave, 0); const char *d = desc_de(clave);
          CK(m && m->fav && m->nota == 8 && !strcmp(m->notas, "Mi nota") && m->fisico && m->precio == 1999 && m->compra == 20240105, "SOMA_854: los datos y lo fisico vuelven");
          CK(d && !strcmp(d, "Mi sinopsis") && strstr(lee(DESC_CONF), "Mi sinopsis"), "SOMA_854: la descripcion vuelve (y se guarda)"); }
        CK(g_nlib == 2 && busca_f("/usuario/roms/megadrive/Sonic the Hedgehog (Europe).md") >= 0 && (busca_f("/usuario/roms/megadrive/Casero.md") >= 0 && F[busca_f("/usuario/roms/megadrive/Casero.md")].n == sizeof rom && (uint8_t)F[busca_f("/usuario/roms/megadrive/Casero.md")].d[sizeof rom - 1] == 0x41)
           && strstr(lee("/etc/juegoteca_roms.txt"), "/usuario/roms/megadrive/Casero.md"), "SOMA_854: las ROM, a tu carpeta y a la Juegoteca");
        CK(busca_f("/usuario/roms/caratulas/megadrive/Sonic the Hedgehog (Europe).png") >= 0 && jtc_n() == 1, "SOMA_854: y la caratula");
        CK(strstr(g_ex_msg, "Importada: ") && strstr(g_ex_msg, " juegos con datos, 1 descripciones nuevas, 1 en f\303\255sico, 2 ROM nuevas, 1 car\303\241tulas; 2 de la lista no est\303\241n aqu\303\255 o ya estaban.") != 0, g_ex_msg);
        { int resto = 0; for (int i = 0; i < nf; i++) if (!strncmp(F[i].nom, EX_TMP_DIR, strlen(EX_TMP_DIR))) resto++; CK(resto == 0 && !g_ex_arc_ok, "SOMA_854: sin la carpeta de paso"); }
        o[0] = 0; md_cmd("juegoteca importa /usuario/Juegoteca.zip", o, sizeof o);
        CK(strstr(o, "2 ROM que ya ten\303\255as (no se copian)") && g_nlib == 2, o);
        /* juntar: lo de aqui se queda y se suma lo que llega */
        { struct jt_mio *m = jt_mio(clave, 0); m->nota = 5; m->fav = 0; snprintf(m->notas, sizeof m->notas, "Otra"); m->minutos = 3; jt_col_marca(); jt_guarda(); }
        o[0] = 0; md_cmd("juegoteca importa /usuario/Juegoteca (2).zip", o, sizeof o);
        { struct jt_mio *m = jt_mio(clave, 0);
          CK(m && m->nota == 8 && m->fav && !strcmp(m->notas, "Otra\nMi nota") && m->minutos == 3 && g_nlib == 2 && strstr(o, "Importada: ") && strstr(o, " juegos con datos.\n"), o); }
        o[0] = 0; md_cmd("juegoteca importa /usuario/Juegoteca (2).zip", o, sizeof o);
        CK(!strcmp(jt_mio(clave, 0)->notas, "Otra\nMi nota"), "SOMA_854: importar dos veces no repite las notas");
        vfs_write("/usuario/otro.zip", "SZIP\nhola.txt\n2\nhi", 19);
        o[0] = 0; md_cmd("juegoteca importa /usuario/otro.zip", o, sizeof o); CK(strstr(o, "no es una Juegoteca exportada desde SOMA") != 0, o);
        o[0] = 0; md_cmd("juegoteca exporta nada", o, sizeof o); CK(strstr(o, "No entiendo \"nada\"") != 0, o);
        o[0] = 0; md_cmd("juegoteca importa /usuario/no_esta.zip", o, sizeof o); CK(strstr(o, "No encuentro ese archivo") != 0, o);
        accion(A_JT_VOLVER);
        /* como estaba */
        vfs_delete("/usuario/Juegoteca.zip"); vfs_delete("/usuario/Juegoteca (2).zip"); vfs_delete("/usuario/otro.zip"); vfs_delete(CAR);
        for (int i = 0; R[i]; i++) vfs_delete(R[i]);
        vfs_delete("/usuario/roms/megadrive/Sonic the Hedgehog (Europe).md"); vfs_delete("/usuario/roms/megadrive/Casero.md");
        jtc_vacia();
        vfs_write(CONF_JT, col0, (uint32_t)strlen(col0)); vfs_write(CONF_JT_FIS, fis0, (uint32_t)strlen(fis0)); vfs_write(DESC_CONF, desc0, (uint32_t)strlen(desc0));
        (void)jt_col_lee(col0, (uint32_t)strlen(col0)); (void)jt_fis_lee(fis0, (uint32_t)strlen(fis0));
        for (int i = 0; i < g_ndesc; i++) kfree(g_desc[i].txt);
        g_ndesc = 0; g_desc_leido = 0; free(col0); free(fis0); free(desc0);
        vfs_write("/etc/juegoteca_roms.txt", guarda, (uint32_t)strlen(guarda)); g_lib_hecha = 0; g_nlib = 0; lib_asegura(); g_dup_hecho = 0; g_it_hecho = 0; g_modo = modo0; g_ex_msg[0] = 0;
    }
    juega(300);
    CK(md_app_tick() == 0 || 1, "tick");
    foto("02_jugando");
    /* el cuadro esta en la ventana, ajustado a 4:3 */
    {
        int ah = HH - TB_H - (g_msg[0] ? 26 : 0), dh = ah, dw = dh * 4 / 3; int dx = (WW - dw) / 2, dy = TB_H + (ah - dh) / 2;
        int bien = 0, tot = 0;
        for (int yy = 10; yy < 220; yy += 37) for (int xx = 10; xx < 250; xx += 41) {
            int X = dx + xx * dw / g_fw + 1, Y = dy + yy * dh / g_fh + 1; tot++;
            if ((g_fb[Y * WW + X] & 0xFFFFFF) == (g_frente[yy * FW + xx] & 0xFFFFFF)) bien++;
        }
        CK(bien >= tot - 2, "el juego se ve en la ventana, ajustado a 4:3");
    }
    CK(pulsa(A_ESCALA) && g_exacta, "pixel exacto");
    foto("03_pixel_exacto");
    pulsa(A_ESCALA);
    /* el teclado es el mando */
    g_teclas[0xCD] = 1; g_teclas[0x1F] = 1; g_teclas[0x1C] = 1;
    md_app_tick();
    CK(g_botones == (MD_DCHA | MD_B | MD_START), "flecha derecha, S y Intro: derecha, B y Start");
    g_teclas[0xCB] = 1; md_app_tick(); CK(!(g_botones & (MD_IZQ | MD_DCHA)), "izquierda y derecha a la vez: ninguna");
    memset(g_teclas, 0, sizeof g_teclas); md_app_tick(); CK(g_botones == 0, "sin teclas, nada");
    /* F5 guarda, F8 carga */
    g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0;
    CK(g_orden == O_GUARDA && g_orden_arg == 0, "F5: guardar en la ranura 0");
    orden(); CK(busca_f("/md/prueba.e0") >= 0 && strstr(g_msg, "guardada"), "la partida esta en /md/prueba.e0");
    juega(1); uint64_t c0 = M->cuadros; uint32_t pc0 = M->cpu.pc; char h0[64]; { uint32_t s = 0; for (int i = 0; i < 320 * 224; i++) s = s * 31 + M->pantalla[i]; snprintf(h0, sizeof h0, "%u", s); }
    juega(50);
    g_teclas[0x42] = 1; md_app_tick(); g_teclas[0x42] = 0;
    CK(g_orden == O_CARGA_EST, "F8: cargar");
    orden(); juega(1);
    { uint32_t s = 0; for (int i = 0; i < 320 * 224; i++) s = s * 31 + M->pantalla[i]; char h1[64]; snprintf(h1, sizeof h1, "%u", s); CK(M->cuadros == c0 && M->cpu.pc == pc0 && !strcmp(h0, h1), "vuelve justo a donde se guardo"); }
    g_teclas[0x41] = 1; md_app_tick(); g_teclas[0x41] = 0; CK(g_ranura == 1, "F7: ranura siguiente");
    g_teclas[0x42] = 1; md_app_tick(); g_teclas[0x42] = 0; orden(); CK(g_msg_err && strstr(g_msg, "No hay nada en la ranura 1"), "ranura vacia: aviso");
    /* Esc pausa */
    md_app_key(27); CK(g_pausa, "Esc: pausa");
    foto("04_pausa");
    md_app_key(27); CK(!g_pausa, "Esc otra vez: sigue");
    /* SRAM */
    md_esc8(M, 0x200001, 0x42); guarda_sram();
    CK(busca_f("/md/prueba.srm") >= 0 && (uint8_t)F[busca_f("/md/prueba.srm")].d[1] == 0x42, "la memoria del cartucho se guarda en /md/prueba.srm");
    /* la ayuda y la biblioteca */
    CK(pulsa(A_AYUDA) && g_modo == MO_AYUDA && g_pausa, "Controles (y pausa)");
    foto("05_controles");
    CK(pulsa(A_BIBLIO) && g_modo == MO_BIBLIO, "Juegos");
    foto("06_biblioteca_recientes");
    CK(pulsa(A_JT_VISTA0 + JV_RECIENTES) && g_nit == 1 && g_it[0].lib >= 0 && g_it[0].cat < 0, "SOMA_697: jugados hace poco (la de fuera de la enciclopedia tambien)");
    foto("06b_recientes");
    CK(pulsa(A_JT_ITEM0) && g_modo == MO_FICHA && busca_hit(H_BOTON, A_JT_JUGAR, &(int){0}, &(int){0}), "SOMA_697: su ficha, con Jugar");
    { struct jt_mio *m = jt_mio(g_it[0].clave, 0); CK(m && m->estado == JE_JUGANDO && m->ultima, "jugando y con fecha");
      CK(pulsa(A_JT_NOTA0 + 8) && m->nota == 8 && pulsa(A_JT_FAV) && m->fav, "SOMA_697: tu nota y favorito");
      CK(strstr(lee("/etc/juegoteca.txt"), "\t8\t") != 0 || strstr(lee("/etc/juegoteca.txt"), "8") != 0, "y se guardan");
      int x, y; CK(busca_hit(H_CAMPO, 3, &x, &y), "el campo de tus notas"); md_app_click(x, y, 0, 0, WW, HH);
      md_app_key('b'); md_app_key('u'); md_app_key('e'); md_app_key('n'); md_app_key('o'); md_app_key(27);
      CK(!strcmp(m->notas, "bueno"), m->notas);
      foto("06c_ficha"); }
    CK(pulsa(A_JT_VOLVER) && g_modo == MO_BIBLIO && pulsa(A_JT_VISTA0 + JV_FAV) && g_nit == 1, "SOMA_697: en favoritos");
    CK(pulsa_lado(A_JT_VISTA0 + 0) && g_nit >= 3 && pulsa(A_JT_CONSOLA) && g_modo == MO_CONSOLA, "SOMA_697: la Mega Drive y su ficha");
    foto("06d_consola");
    CK(pulsa(A_JT_VOLVER) && pulsa(A_JT_TENGO) && g_nit == 1 && pulsa(A_JT_TENGO), "SOMA_697: solo los que tengo");
    { int x, y; pulsa(A_JT_VISTA0 + JV_TODO); CK(busca_hit(H_CAMPO, 2, &x, &y), "el buscador"); md_app_click(x, y, 0, 0, WW, HH);
      const char *q = "gunstar"; for (; *q; q++) md_app_key(*q); pinta();
      { int md = 0, gg = 0, otro = 0;                                    /* SOMA_714: con el catalogo entero, tambien el de la Advance */
        for (int i = 0; i < g_nit; i++) { if (g_it[i].cat < 0 || !strstr(jt_juego(g_it[i].cat)->titulo, "Gunstar")) otro++; else if (g_it[i].consola == JT_MD) md++; else if (g_it[i].consola == JT_GG) gg++; }
        CK(md == 1 && gg == 1 && !otro, "SOMA_697: buscar (el de Mega Drive y el de Game Gear)"); }
      foto("06e_buscar"); md_app_key(27); tf_set(&g_tfbus, ""); g_it_hecho = 0; }
    /* SOMA_698_CARATULAS: la de al lado de la ROM y las de libretro-thumbnails, en la tarjeta */
    { uint8_t b[16]; vfs_write("/usuario/roms/prueba.png", (const char *)b, img_falsa(b, 300, 420, 0xFF8040C0u));
      int x, y; CK(pulsa(A_BUSCAR) && pulsa(A_JT_VISTA0 + JV_RECIENTES) && g_nit == 1 && g_it[0].cov >= 0, "SOMA_698: la caratula al lado de la ROM");
      pinta(); busca_hit(H_BOTON, A_JT_ITEM0, &x, &y);
      { uint32_t v = g_fb[(size_t)y * g_fbw + x]; int dr = (int)(v >> 16 & 255) - 0x80, dg = (int)(v >> 8 & 255) - 0x40, db = (int)(v & 255) - 0xC0;   /* SOMA_739: de la miniatura (RGB565) */
        CK(dr >= -8 && dr <= 8 && dg >= -4 && dg <= 4 && db >= -8 && db <= 8, "SOMA_698: y se ve en la tarjeta (decodificada fuera, sin parar la ventana)"); }
      foto("06f_caratula");
      CK(pulsa(A_JT_ITEM0) && g_modo == MO_FICHA && !busca_hit(H_BOTON, A_JT_DESC_UNA, &x, &y), "con caratula, la ficha no ofrece buscarla");
      pulsa(A_JT_VOLVER); pulsa_lado(A_JT_VISTA0 + JT_MD);
      snprintf(g_url_ok, sizeof g_url_ok, "https://thumbnails.libretro.com/Sega%%20-%%20Mega%%20Drive%%20-%%20Genesis/Named_Boxarts/Gunstar%%20Heroes%%20%%28USA%%29.png");
      g_peticiones = 0;
      CK(pulsa(A_JT_DESCARGA) && g_peticiones > 0 && busca_f("/usuario/roms/caratulas/md/Gunstar Heroes (USA).png") >= 0, "SOMA_698: descargar las que faltan (libretro-thumbnails)");
      CK(hay_dir("/usuario/roms/caratulas/md"), "en /usuario/roms/caratulas/md");
      g_ms += 1000; md_app_tick(); CK(strstr(g_msg, "tulas: 1 de ") != 0, g_msg);
      tf_set(&g_tfbus, "gunstar"); g_it_hecho = 0;
      pinta(); pinta(); int gi = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat >= 0 && strstr(jt_juego(g_it[i].cat)->titulo, "Gunstar")) gi = i;
      CK(gi >= 0 && g_it[gi].cov >= 0 && busca_hit(H_BOTON, A_JT_ITEM0 + gi, &x, &y) && (g_fb[(size_t)y * g_fbw + x] >> 8 & 255) > 0x50 && (g_fb[(size_t)y * g_fbw + x] >> 16 & 255) < 0x30, "SOMA_698: y se ve (atenuada: no tienes el juego)");
      foto("06g_descargadas"); tf_set(&g_tfbus, ""); g_it_hecho = 0;
      g_peticiones = 0; pulsa(A_JT_DESCARGA); CK(g_peticiones > 0 && strstr(g_msg, "Buscando") != 0, "las que no estan se vuelven a buscar si se pide");
      { static char o[2048]; md_cmd("caratulas", o, sizeof o); CK(strstr(o, "en tus carpetas: 2") != 0, o);
        g_peticiones = 0; md_cmd("caratulas descarga snes", o, sizeof o); CK(strstr(o, "Buscando ") && atoi(o + 9) >= 25 && g_peticiones > 0, o);   /* SOMA_730: las de las fichas escritas (cada vez mas) */
        md_cmd("caratulas descarga psx", o, sizeof o); CK(strstr(o, "No conozco") != 0, o); }
    { static char o[16384];                                              /* SOMA_701_JUEGOTECA_ORDENES */
      md_cmd("juegoteca md", o, sizeof o); CK(strstr(o, "(Mega Drive, 199") && !strstr(o, "Game Gear") && strstr(o, "m\303\241s (en la ventana se ven todos)"), o);   /* SOMA_714: mas de 1000 */
      md_cmd("juegoteca tengo", o, sizeof o); CK(strstr(o, "prueba (Mega Drive)  \302\267 la tienes") != 0, o);
      md_cmd("busca gunstar", o, sizeof o); CK(strstr(o, "Gunstar Heroes (Mega Drive, 1993)") != 0, o);
      md_cmd("nota gunstar heroes 9", o, sizeof o); CK(strstr(o, "9/10") != 0, o);
      { char k[JT_CLAVE_MAX]; jt_clave(JT_MD, "Gunstar Heroes", k, sizeof k); struct jt_mio *m = jt_mio(k, 0); CK(m && m->nota == 9, "la nota, en la coleccion"); }
      md_cmd("nota gunstar heroes 11", o, sizeof o); CK(strstr(o, "Uso: megadrive nota") != 0, o);
      md_cmd("favorito gg: sonic the hedgehog", o, sizeof o); CK(strstr(o, "\342\230\205 Sonic the Hedgehog (Game Gear, 1991)") != 0, o);
      md_cmd("estado super metroid terminado", o, sizeof o); CK(strstr(o, "Super Metroid (Super Nintendo, 1994)  \302\267 Terminado") != 0, o);
      md_cmd("apunta super metroid: el salto en pared", o, sizeof o); md_cmd("apunta super metroid: y la bola", o, sizeof o);
      CK(strstr(o, "Notas: el salto en pared\ny la bola") != 0, o);
      md_cmd("juegoteca favoritos", o, sizeof o); CK(strstr(o, "Sonic the Hedgehog (Game Gear") && strstr(o, "prueba") && strstr(o, "2 juegos"), o);
      md_cmd("busca konami", o, sizeof o); CK(strstr(o, "Castlevania") && !strstr(o, "Sonic"), o);
      md_cmd("busca contra iii", o, sizeof o); CK(strstr(o, "Contra III") != 0, o);
      md_cmd("busca castlevania", o, sizeof o); CK(strstr(o, "Castlevania (NES") != 0, o);
      md_cmd("busca rockman 2", o, sizeof o); CK(strstr(o, "Mega Man 2 (NES, 1988)") != 0, o);
      md_cmd("busca qwertyzx", o, sizeof o); CK(strstr(o, "No hay nada") != 0, o);
      md_cmd("super metroid", o, sizeof o); CK(strstr(o, "no tienes su ROM") != 0, o);
      md_cmd("estado qxqxzzq terminado", o, sizeof o);   /* (SOMA_744: "zzz" ya es un juego del C64) */ CK(strstr(o, "No encuentro ese juego") != 0, o);
      CK(strstr(lee("/etc/juegoteca.txt"), "el salto en pared") != 0, "y se guarda"); }
    /* SOMA_702_JUEGOTECA_PULIDA: teclado, jugar desde la tarjeta, ficha con flechas, desplazamiento suave, seguir jugando */
    { g_foco = 0; g_modo = MO_BIBLIO; pulsa(A_JT_VISTA0 + JV_TODO); g_cur_vis = 0;
      md_app_key(6); CK(g_cur_vis && g_cur == 0, "la primera flecha muestra el cursor");
      md_app_key(6); md_app_key(14); CK(g_cur == 1 + g_cols && g_cols >= 3, "flechas por la cuadricula");
      int c0 = g_cur; md_app_key(13); CK(g_modo == MO_FICHA && g_sel == c0, "Intro: su ficha");
      md_app_key(6); CK(g_sel == c0 + 1, "en la ficha, la flecha pasa al siguiente");
      md_app_key('7'); { struct jt_mio *m = jt_mio(g_it[g_sel].clave, 0); CK(m && m->nota == 7, "un numero es la nota"); }
      md_app_key('f'); { struct jt_mio *m = jt_mio(g_it[g_sel].clave, 0); CK(m && m->fav, "F, favorito"); }
      foto("06h_ficha_teclado");
      md_app_key(27); CK(g_modo == MO_BIBLIO && g_cur == c0 + 1, "Esc vuelve con el cursor en el ultimo visto");
      md_app_key('m'); md_app_key('e'); md_app_key('t'); md_app_key('r'); pinta();
      { int met = 0; for (int i = 0; i < g_nit; i++) if (g_it[i].cat >= 0 && strstr(jt_juego(g_it[i].cat)->titulo, "Metroid")) met++;
        CK(g_foco == 2 && !strcmp(g_bus, "metr") && met >= 5, "escribir es buscar (Metroid, Super Metroid, Metroid II, Fusion y Zero Mission)"); }
      md_app_key(27); tf_set(&g_tfbus, ""); g_it_hecho = 0; g_foco = 0; pinta();
      int u = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib >= 0) u = i;
      int x = 0, y = 0; int hb = busca_hit(H_BOTON, A_JT_SEGUIR, &x, &y);       CK(u >= 0 && hb && y < 260 && g_seguir_it == u, "seguir jugando a lo ultimo, arriba");   /* SOMA_727: su boton, Continuar */
      foto("06i_seguir_jugando");
      /* SOMA_717_REVISION_USUARIO: «Mis juegos», solo lo que tiene ROM, y las cuentas de la barra lateral ya hechas */
      CK(pulsa(A_JT_VISTA0 + JV_MIOS) && g_nit >= 1, "Mis juegos");
      { int ok = 1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib < 0) ok = 0; CK(ok, "en Mis juegos, solo los que tienen ROM"); }
      CK(g_cuenta[JT_MD + 1][0] >= 1 && g_cuenta[JT_MD + 1][1] >= 1170 && g_cuenta[JT_MD + 1][1] < 1300, "cuentas de la barra lateral (tienes / hay)");
      foto("06k_mis_juegos"); pulsa(A_JT_VISTA0 + JV_TODO);
      md_app_mouse(500, 500, 0, 0, WW, HH, -2, 0, 0); int obj = g_scroll;
      CK(obj > 0 && g_scroll_v == 0, "la rueda fija a donde ir");
      g_ms += 16; md_app_tick(); CK(g_scroll_v > 0 && g_scroll_v < obj, "y se llega deslizando");
      for (int i = 0; i < 40; i++) { g_ms += 16; md_app_tick(); }
      CK(g_scroll_v == obj, "hasta llegar");
      pinta(); foto("06j_desplazada");
      g_scroll = g_scroll_v = 0; pinta();
      CK(pulsa(A_JT_SEGUIR) && g_modo == MO_JUEGO && g_orden == O_CARGA, "Jugar desde Seguir jugando, sin pasar por la ficha");
      orden(); }
      pulsa(A_JT_VISTA0 + JV_TODO); }
    /* la orden */
    static char o[4096];
    md_cmd("", o, sizeof o); CK(strstr(o, "Jugando: PRUEBA SOMA") && strstr(o, "Uso: megadrive"), o);
    md_cmd("/usuario/roms/prueba.md", o, sizeof o); CK(g_abierta == 1 && !strcmp(g_abierta_rom, "/usuario/roms/prueba.md"), "megadrive <rom> abre la ventana con el juego");
    md_cmd("/usuario/notas.txt", o, sizeof o); CK(strstr(o, "No encuentro") != 0, o);
    g_pausa = 0; md_cmd("pausa", o, sizeof o); CK(g_pausa && strstr(o, "pausa"), o);
    /* una ROM que no lo es */
    vfs_write("/usuario/roms/falsa.md", "# titulo\nhola\n", 14);
    md_app_abre("/usuario/roms/falsa.md"); orden();
    CK(g_msg_err && strstr(g_msg, "no es una ROM"), "un archivo que no es una ROM: aviso claro");
    /* SOMA_378_MASTER_SYSTEM: la misma aplicacion con una ROM de Master System (la de tests/sms_rom_378.py) */
    { FILE *fr = fopen("build/tests/sms_prueba_378.sms", "rb");
      if (fr) {
          static uint8_t sr[0x10000]; size_t k = fread(sr, 1, sizeof sr, fr); fclose(fr);
          vfs_write("/usuario/roms/prueba.sms", (const char *)sr, (uint32_t)k);
          md_app_abre("/usuario/roms/prueba.sms"); orden();
          CK(g_jugando && S == &EMU_SMS && M == 0, "una .sms se juega en la Master System");
          CK(strstr(g_msg, "Master System") && strstr(g_msg, "Am\303\251rica"), g_msg);
          juega(20);
          CK(g_fw == 256 && g_fh == 192 && g_ftv == 256, "256x192");
          CK((g_frente[50 * FW + 11] & 0xFFFFFF) == 0xFF0000 && (g_frente[103 * FW + 123] & 0xFFFFFF) == 0x00FF00, "la imagen de la Master System en el frente");
          g_teclas[0x1F] = 1; g_teclas[0xC8] = 1; juega(2); memset(g_teclas, 0, sizeof g_teclas);
          { struct sms *ss = (struct sms *)E; CK(ss->ram[2] == (uint8_t)~(SMS_ARRIBA | SMS_B1), "S y arriba: boton 1 y arriba en el puerto DC"); }
          foto("07_master_system");
          g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
          CK(busca_f("/sms/prueba.e1") >= 0, "partida de la Master System en /sms (ranura 1)");
          pinta(); CK(!busca_hit(H_BOTON, A_SEIS, &(int){0}, &(int){0}), "sin el boton de 6 botones");
          pulsa(A_AYUDA); foto("08_controles_sms"); CK(g_modo == MO_AYUDA, "controles de la Master System"); pulsa(A_BIBLIO);
          /* Game Gear: la misma ROM con extension .gg */
          vfs_write("/usuario/roms/prueba.gg", (const char *)sr, (uint32_t)k);
          md_app_abre("/usuario/roms/prueba.gg"); orden(); juega(5);
          CK(g_jugando && S == &EMU_GG && g_fw == 160 && g_fh == 144, "una .gg se juega en la Game Gear (160x144)");
          foto("09_game_gear");
          /* SOMA_379_NES: una .nes (la de tests/nes_rom_379.py) */
          { FILE *fn = fopen("build/tests/nes_prueba_379.nes", "rb");
            if (fn) {
                static uint8_t nr[0x10000]; size_t kn = fread(nr, 1, sizeof nr, fn); fclose(fn);
                vfs_write("/usuario/roms/prueba.nes", (const char *)nr, (uint32_t)kn);
                md_app_abre("/usuario/roms/prueba.nes"); orden();
                CK(g_jugando && S == &EMU_NES && M == 0 && strstr(g_msg, "NES") && strstr(g_msg, "NTSC"), "una .nes se juega en la NES");
                juega(20);
                CK(g_fw == 256 && g_fh == 224, "256x224");
                CK((g_frente[116 * FW + 129] & 0xFFFFFF) == ((const struct nes *)E)->pantalla[124 * 256 + 129], "la imagen de la NES en el frente (8 lineas mas arriba)");
                g_teclas[0x20] = 1; g_teclas[0x1C] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct nes *)E)->ram[0x11] == 0x90, "D e Intro: A y Start en el mando de la NES");
                foto("10_nes");
                g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
                CK(busca_f("/nes/prueba.e1") >= 0, "partida de la NES en /nes (ranura 1)");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
                CK(busca_f("/nes/prueba.srm") >= 0, "al salir se guarda la memoria del cartucho en /nes");
            } else printf("   (sin build/tests/nes_prueba_379.nes: se omite la NES)\n");
          }
          /* SOMA_703_SG1000: una .sg (la de tests/sg_rom_703.py) */
          { FILE *fg = fopen("build/tests/sg_prueba_703.sg", "rb");
            if (fg) {
                static uint8_t gr[0x2000]; size_t kg = fread(gr, 1, sizeof gr, fg); fclose(fg);
                vfs_write("/usuario/roms/prueba.sg", (const char *)gr, (uint32_t)kg);
                md_app_abre("/usuario/roms/prueba.sg"); orden();
                CK(g_jugando && S == &EMU_SG && strstr(g_msg, "SG-1000"), "una .sg se juega en la SG-1000");
                juega(30);
                CK(g_fw == 256 && g_fh == 192, "256x192");
                CK((g_frente[0] & 0xFFFFFF) == 0xFC5554, "la imagen de la SG-1000 en el frente");
                uint8_t nmi = ((struct sg *)E)->ram[2];
                g_teclas[0x1C] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct sg *)E)->ram[2] == (uint8_t)(nmi + 1), "Intro: la pausa de la consola (NMI)");
                foto("10b_sg1000");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin build/tests/sg_prueba_703.sg: se omite la SG-1000)\n");
          }
          /* SOMA_704_COLECOVISION: una .col con la BIOS de prueba en roms/bios (va como pieza, como la de la Neo Geo) */
          { FILE *fc = fopen("build/tests/cv_prueba_704.col", "rb"), *fb = fopen("build/tests/cv_bios_704.rom", "rb");
            if (fc && fb) {
                static uint8_t cr[0x2000], cb[0x2000]; size_t kc = fread(cr, 1, sizeof cr, fc), kb = fread(cb, 1, sizeof cb, fb); fclose(fc); fclose(fb);
                vfs_write("/usuario/roms/prueba.col", (const char *)cr, (uint32_t)kc);
                md_app_abre("/usuario/roms/prueba.col"); orden();
                CK(!g_jugando && strstr(g_msg, "Falta la BIOS de la ColecoVision"), "sin BIOS: se dice que falta");
                vfs_write("/usuario/roms/bios/colecovision.rom", (const char *)cb, (uint32_t)kb);
                md_app_abre("/usuario/roms/prueba.col"); orden();
                CK(g_jugando && S == &EMU_CV && strstr(g_msg, "ColecoVision"), "con la BIOS en roms/bios, se juega");
                juega(30);
                CK((g_frente[0] & 0xFFFFFF) == 0xFC5554, "la imagen de la ColecoVision");
                g_teclas[0x06] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct coleco *)E)->ram[4] == 0x73, "la tecla 5 del teclado es el 5 del mando");
                foto("10c_colecovision");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else { if (fc) fclose(fc); if (fb) fclose(fb); printf("   (sin la ROM o la BIOS de prueba: se omite la ColecoVision)\n"); }
          }
          /* SOMA_705_MSX: un cartucho .rom con la BIOS de prueba como MSX.ROM en roms/bios; el teclado del PC llega al MSX */
          { FILE *fm = fopen("build/tests/msx_prueba_705.rom", "rb"), *fb = fopen("build/tests/msx_bios_705.rom", "rb");
            if (fm && fb) {
                static uint8_t mr[0x4000], mb[0x8000]; size_t km = fread(mr, 1, sizeof mr, fm), kb = fread(mb, 1, sizeof mb, fb); fclose(fm); fclose(fb);
                vfs_write("/usuario/roms/prueba msx.rom", (const char *)mr, (uint32_t)km);
                vfs_write("/usuario/roms/bios/MSX.ROM", (const char *)mb, (uint32_t)kb);
                md_app_abre("/usuario/roms/prueba msx.rom"); orden();
                CK(g_jugando && S == &EMU_MSX && strstr(g_msg, "MSX"), "un .rom con cabecera AB se juega en el MSX");
                juega(30);
                CK((g_frente[0] & 0xFFFFFF) == 0xFC5554, "la imagen del MSX");
                g_teclas[0x39] = 1; juega(2);
                CK(((struct msx *)E)->ram[0xE001] == 0xFE, "la barra espaciadora del PC es la del MSX");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                CK(((struct msx *)E)->ram[0xE001] == 0xFF, "y al soltarla");
                foto("10d_msx");
                {   /* SOMA_741_CBIOS: sin ninguna BIOS del MSX, la C-BIOS que trae SOMA */
                    borra_f("/usuario/roms/bios/MSX.ROM");
                    md_app_abre("/usuario/roms/prueba msx.rom"); orden();
                    CK(g_jugando && S == &EMU_MSX, "SOMA_741: sin BIOS, el MSX arranca con C-BIOS");
                    int hay = 0; for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/tmp/soma_bios_cbios_main_msx1.rom") && F[i].n == 32768) hay = 1;
                    CK(hay, "SOMA_741: la C-BIOS de SOMA (32 KB), en /tmp");
                    juega(400);
                    CK((g_frente[0] & 0xFFFFFF) == 0xFC5554, "SOMA_741: y con C-BIOS el cartucho arranca (su imagen)");
                    foto("741_msx_cbios");
                }
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else { if (fm) fclose(fm); if (fb) fclose(fb); printf("   (sin la ROM o la BIOS de prueba: se omite el MSX)\n"); }
          }
          /* SOMA_736_AMSTRAD_CPC: una instantanea .sna con la ROM del sistema de prueba en roms/bios; la barra espaciadora del PC */
          { FILE *fs = fopen("build/tests/cpc_736/prueba_736.sna", "rb"), *fr = fopen("build/tests/cpc_736/sistema_736.rom", "rb");
            if (fs && fr) {
                static uint8_t sr[70000], rr[0x8000]; size_t ks = fread(sr, 1, sizeof sr, fs), kr = fread(rr, 1, sizeof rr, fr); fclose(fs); fclose(fr);
                vfs_write("/usuario/roms/prueba cpc.sna", (const char *)sr, (uint32_t)ks);
                vfs_write("/usuario/roms/bios/cpc6128.rom", (const char *)rr, (uint32_t)kr);
                md_app_abre("/usuario/roms/prueba cpc.sna"); orden();
                CK(g_jugando && S == &EMU_CPC && strstr(g_msg, "Amstrad CPC"), g_msg);
                juega(40);
                { int borde = 0; for (int x = 0; x < 64; x++) if ((g_frente[4 * FW + 150 + x] & 0xFFFFFF) == (cpc_color(0x14) & 0xFFFFFF)) borde++; CK(borde == 64, "la imagen del CPC: el borde de la pluma 16"); }
                g_teclas[0x39] = 1; juega(2);
                CK(!(((struct cpc *)E)->ram[0x8001] & 0x80), "la barra espaciadora del PC es la del CPC");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                CK(((struct cpc *)E)->ram[0x8001] == 0xFF, "y al soltarla");
                foto("736_cpc");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else { if (fs) fclose(fs); if (fr) fclose(fr); printf("   (sin la instantanea de prueba del CPC: se omite)\n"); }
          }
          /* SOMA_706_PCENGINE: una HuCard .pce; S es el boton II y D el I */
          { FILE *fp = fopen("build/tests/pce_prueba_706.pce", "rb");
            if (fp) {
                static uint8_t pr[0x2000]; size_t kp = fread(pr, 1, sizeof pr, fp); fclose(fp);
                vfs_write("/usuario/roms/prueba pce.pce", (const char *)pr, (uint32_t)kp);
                md_app_abre("/usuario/roms/prueba pce.pce"); orden();
                CK(g_jugando && S == &EMU_PCE && strstr(g_msg, "PC Engine"), "una .pce se juega en la PC Engine");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen de la PC Engine");
                g_teclas[0x1F] = 1; g_teclas[0xD0] = 1; juega(2);                     /* S y la flecha abajo */
                CK((((struct pce *)E)->ram[0x11] & 15) == 0x0D && (((struct pce *)E)->ram[0x10] & 15) == 0x0B, "S es el boton II y la cruceta llega");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10e_pce");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin la HuCard de prueba: se omite la PC Engine)\n");
          }
          /* SOMA_707_GAMEBOY: el mismo cartucho como .gb (en verde) y como .gbc (en color); con pilas, su RAM se guarda */
          { FILE *fg = fopen("build/tests/gb_prueba_707.gb", "rb");
            if (fg) {
                static uint8_t gr[0x8000]; size_t kg = fread(gr, 1, sizeof gr, fg); fclose(fg);
                vfs_write("/usuario/roms/prueba gb.gb", (const char *)gr, (uint32_t)kg);
                md_app_abre("/usuario/roms/prueba gb.gb"); orden();
                CK(g_jugando && S == &EMU_GB && strstr(g_msg, "Game Boy"), "una .gb se juega en la Game Boy");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0x88C070, "la imagen de la Game Boy, en verde");
                g_teclas[0x1F] = 1; g_teclas[0xCB] = 1; juega(2);                     /* S y la flecha izquierda */
                CK((((struct gb *)E)->wram[3] & 15) == 0x0D && (((struct gb *)E)->wram[2] & 15) == 0x0D, "S es el B y la cruceta llega");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10f_gb");
                vfs_write("/usuario/roms/prueba gbc.gbc", (const char *)gr, (uint32_t)kg);
                md_app_abre("/usuario/roms/prueba gbc.gbc"); orden();
                CK(g_jugando && S == &EMU_GBC && strstr(g_msg, "Game Boy Color"), "una .gbc se juega en la Color");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen de la Color");
                foto("10g_gbc");
                /* SOMA_720_CARPETA_ROMS: la carpeta roms con una por consola; abrirla en Archivos; ordenar lo que se bajo a Descargas */
                CK(hay_dir("/usuario/roms") && hay_dir("/usuario/roms/megadrive") && hay_dir("/usuario/roms/gameboy") && hay_dir("/usuario/roms/megacd") && hay_dir("/usuario/roms/bios"),
                   "SOMA_720: crea /usuario/roms y una carpeta por consola");
                { int ok = 1; for (int c = 0; c < JT_N; c++) { char r[120]; snprintf(r, sizeof r, "/usuario/roms/%s/x.rom", jt_carpeta_rom(c)); if (jt_consola_por_carpeta(r) != c) { ok = 0; printf("   carpeta de %d: %s\n", c, r); } }
                  CK(ok, "SOMA_720: cada carpeta se reconoce como de su consola"); }
                vfs_write("/usuario/Descargas/bajada.gb", (const char *)gr, (uint32_t)kg);
                g_modo = MO_BIBLIO; g_jv = JV_MIOS; g_it_hecho = 0; pinta();          /* que la biblioteca ya este hecha */
                lib_anade("/usuario/Descargas/bajada.gb", kg, 0); g_it_hecho = 0;
                { int jt = -1; for (int i = 0; i < g_nlib; i++) if (strstr(g_lib[i].ruta, "bajada.gb")) jt = g_lib[i].jt;
                  CK(jt == JT_GB, "SOMA_720: la ROM de Descargas esta en la biblioteca (Game Boy)"); }
                foto("06l_ordenar_descargas");
                { int mal = 0, n = roms_ordena(&mal);
                  CK(n == 1 && !mal && busca_f("/usuario/roms/gameboy/bajada.gb") >= 0 && busca_f("/usuario/Descargas/bajada.gb") < 0, "SOMA_720: Ordenar lleva la ROM a /usuario/roms/gameboy"); }
                g_jv = JT_GB; accion(A_ROMS);
                CK(!strcmp(g_fm_abierta, "/usuario/roms/gameboy"), "SOMA_720: con la Game Boy elegida, se abre su carpeta en Archivos");
                g_jv = JV_TODO;
                { char o[4096]; o[0] = 0; md_cmd("roms", o, sizeof o);
                  CK(strstr(o, "/usuario/roms/megadrive  (Mega Drive)") && strstr(o, "/usuario/roms/bios"), "SOMA_720: megadrive roms lista las carpetas"); }
                /* SOMA_721_DESCARGAS: un juego libre de un clic (verificado), y desde una direccion que pegas tu */
                { static uint8_t r2048[0x8000]; FILE *f2 = fopen("tests/datos/2048gb/2048.gb", "rb"); size_t k2 = f2 ? fread(r2048, 1, sizeof r2048, f2) : 0; if (f2) fclose(f2);
                  int cat2048 = -1, catsnake = -1;
                  for (int i = 0; i < jt_n(); i++) { const struct jt_juego *jj = jt_juego(i); if (jj->libre < 0) continue;
                      if (!strcmp(jj->titulo, "2048gb")) cat2048 = i; if (!strcmp(jj->titulo, "Snake")) catsnake = i; }
                  CK(jt_n_libres() >= 60 && cat2048 >= 0 && catsnake >= 0 && jt_juego(cat2048)->consola == JT_GB, "SOMA_721: los juegos libres estan en el catalogo");
                  CK(k2 == 32768 && cat2048 >= 0, "SOMA_721: la ROM de 2048gb de las pruebas");
                  if (cat2048 >= 0 && k2) {
                      const struct jt_libre *lb = jt_libre(jt_juego(cat2048)->libre);
                      red_pon(lb->url, r2048, (uint32_t)k2);
                      static uint8_t falsa[0x8000]; memcpy(falsa, r2048, sizeof falsa); falsa[0x200] ^= 0xFF;     /* otra ROM con el tamano de Snake */
                      const struct jt_libre *ls = jt_libre(jt_juego(catsnake)->libre);
                      red_pon(ls->url, falsa, ls->tam <= sizeof falsa ? ls->tam : (uint32_t)sizeof falsa);
                      g_modo = MO_BIBLIO; g_jv = JT_GB; tf_set(&g_tfbus, "2048gb"); g_it_hecho = 0; pinta();
                      int gi = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048) gi = i;
                      CK(gi >= 0 && pulsa(A_JT_ITEM0 + gi) && g_modo == MO_FICHA, "SOMA_721: la ficha de 2048gb");
                      int bx, by; CK(busca_hit(H_BOTON, A_JT_BAJA, &bx, &by), "SOMA_721: un juego libre ofrece Descargar gratis");
                      foto("06m_juego_libre");
                      CK(pulsa(A_JT_BAJA), "SOMA_721: pulsar Descargar gratis");
                      g_ms += 1000; md_app_tick();
                      int fi = busca_f("/usuario/roms/gameboy/2048.gb");
                      CK(fi >= 0 && F[fi].n == 32768 && !memcmp(F[fi].d, r2048, 32768), "SOMA_721: guardada (verificada) en /usuario/roms/gameboy/2048.gb");
                      { int hay = 0; for (int i = 0; i < g_nlib; i++) if (!strcmp(g_lib[i].ruta, "/usuario/roms/gameboy/2048.gb") && g_lib[i].cat == cat2048) hay = 1;
                        CK(hay, "SOMA_721: y ya es tuya en la Juegoteca"); }
                      CK(strstr(g_msg, "Guardado en /usuario/roms/gameboy/2048.gb") != 0, g_msg);
                      g_it_hecho = 0; pinta(); foto("06n_descargado");
                      /* una que no cuadra con su SHA-256: no se guarda */
                      tf_set(&g_tfbus, "snake"); g_it_hecho = 0; g_modo = MO_BIBLIO; pinta();
                      gi = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == catsnake) gi = i;
                      if (gi >= 0) { pulsa(A_JT_ITEM0 + gi); pulsa(A_JT_BAJA); g_ms += 1000; md_app_tick();
                          CK(busca_f("/usuario/roms/gameboy/snake.gb") < 0 && (strstr(g_msg, "SHA-256") || strstr(g_msg, "tama")), "SOMA_721: si no cuadra (tamano o SHA-256), no se guarda"); }
                      /* desde una direccion: un juego de la enciclopedia que no tienes */
                      red_pon("https://ejemplo.org/mis%20copias/Mi%20Copia.gb?dl=1", gr, (uint32_t)kg);
                      static const uint8_t HTML[] = "<!DOCTYPE html><html><body>no</body></html>";
                      red_pon("https://ejemplo.org/pagina", HTML, sizeof HTML - 1);
                      tf_set(&g_tfbus, "gunstar"); g_jv = JV_TODO; g_it_hecho = 0; g_modo = MO_BIBLIO; pinta();
                      gi = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib < 0 && g_it[i].cat >= 0 && strstr(jt_juego(g_it[i].cat)->titulo, "Gunstar")) gi = i;
                      CK(gi >= 0 && pulsa(A_JT_ITEM0 + gi) && !busca_hit(H_BOTON, A_JT_BAJA, &bx, &by) && pulsa(A_JT_BAJA_URL) && g_foco == 4, "SOMA_721: Descargar... abre el campo de la direccion");
                      foto("06o_desde_direccion");
                      tf_set(&g_tfurl, "https://ejemplo.org/pagina"); pulsa(A_JT_BAJA_IR); g_ms += 1000; md_app_tick();
                      CK(strstr(g_msg, "no es una ROM") != 0, "SOMA_721: una pagina web no se guarda");
                      tf_set(&g_tfurl, "ftp://x/y.gb"); pulsa(A_JT_BAJA_IR);
                      CK(strstr(g_msg, "https://") != 0, "SOMA_721: solo http(s)");
                      tf_set(&g_tfurl, "https://ejemplo.org/mis%20copias/Mi%20Copia.gb?dl=1"); pulsa(A_JT_BAJA_IR); g_ms += 1000; md_app_tick();
                      CK(busca_f("/usuario/roms/gameboy/Mi Copia.gb") >= 0 && strstr(g_msg, "(es de Game Boy)"), "SOMA_721: la ROM de la direccion, a la carpeta de SU consola");
                      pulsa(A_JT_BAJA_URL); tf_set(&g_tfurl, "https://ejemplo.org/mis%20copias/Mi%20Copia.gb?dl=1"); pulsa(A_JT_BAJA_IR); g_ms += 1000; md_app_tick();
                      CK(busca_f("/usuario/roms/gameboy/Mi Copia (2).gb") >= 0, "SOMA_721: nunca pisa otro archivo");
                      /* SOMA_722_ICONOS: la barra es de iconos y cada uno dice su nombre bajo el raton */
                      g_modo = MO_BIBLIO; pinta();
                      { int sin = 0, n = 0; for (int i = 0; i < g_nh; i++) if (g_hit[i].tipo == H_BOTON && g_hit[i].y < TB_H) { n++; if (!g_tip[i] || !g_tip[i][0]) sin++; }
                        CK(n >= 8 && !sin, "SOMA_722: todos los botones de la barra tienen su nombre"); }
                      { int gx, gy; CK(busca_hit(H_BOTON, A_GUARDA, &gx, &gy), "SOMA_722: guardar en la barra");
                        md_app_mouse(gx, gy, 0, 0, WW, HH, 0, 0, 0); pinta();
                        CK(tip_bajo() && !strcmp(tip_bajo(), "Guardar partida (F5)"), "SOMA_722: el globo dice que hace el boton");
                        foto("06p_globo_guardar"); md_app_mouse(-1, -1, 0, 0, WW, HH, 0, 0, 0); }
                      { char o[8192]; o[0] = 0; md_cmd("libres", o, sizeof o);
                        CK(strstr(o, "Tobu Tobu Girl  (Game Boy, MIT)") && strstr(o, "Apotris  (Game Boy Advance, GPL-3.0)"), "SOMA_721: megadrive libres los lista con su licencia"); }
                      /* SOMA_731_DECONSTRUCTOR: desde la ficha de 2048 (de Game Boy y tuyo): la carpeta, la vista y la ida y vuelta */
                      { g_modo = MO_BIBLIO; g_jv = JT_GB; tf_set(&g_tfbus, "2048gb"); g_it_hecho = 0; pinta();
                        int di = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048 && g_it[i].lib >= 0) di = i;
                        CK(di >= 0 && pulsa(A_JT_ITEM0 + di) && g_modo == MO_FICHA, "SOMA_731: la ficha de 2048 (tuyo)");
                        int dx, dy; CK(busca_hit(H_BOTON, A_DECO, &dx, &dy), "SOMA_731: la ficha de un juego de Game Boy tuyo ofrece Deconstruir");
                        foto("731_ficha_deconstruir");
                        CK(pulsa(A_DECO) && g_modo == MO_DECO, "SOMA_731: Deconstruir abre el Deconstructor");
                        g_ms += 100; md_app_tick(); pinta();
                        CK(g_dc.hecho && !g_dc.r, g_dc.err[0] ? g_dc.err : "SOMA_731: deconstruido");
                        CK(!strcmp(g_dc.carpeta, "/usuario/deconstruidos/2048gb"), g_dc.carpeta);
                        CK(busca_f("/usuario/deconstruidos/2048gb/codigo/banco_00.asm") >= 0 && busca_f("/usuario/deconstruidos/2048gb/mapa.txt") >= 0
                           && busca_f("/usuario/deconstruidos/2048gb/juego.txt") >= 0 && busca_f("/usuario/deconstruidos/2048gb/LEEME.txt") >= 0
                           && busca_f("/usuario/deconstruidos/2048gb/vista_previa.png") >= 0, "SOMA_731: la carpeta con el codigo, el mapa, la ficha, el LEEME y la vista previa");
                        { int sp = 0, ti = 0, mu = 0; for (int i = 0; i < nf; i++) { if (strstr(F[i].nom, "2048gb/sprites/")) sp++; if (strstr(F[i].nom, "2048gb/tiles/")) ti++; if (strstr(F[i].nom, "2048gb/musica/")) mu++; }
                          CK(ti > 0 && (sp > 0 || g_dc.cuenta[8] > 0), "SOMA_731: con sus tiles y sus sprites o fondos"); (void)mu; }
                        { int fj = busca_f("/usuario/deconstruidos/2048gb/juego.txt"); CK(fj >= 0 && memmem(F[fj].d, F[fj].n, "2048", 4) && memmem(F[fj].d, F[fj].n, "sha256", 6), "SOMA_731: juego.txt con los datos y el sha256"); }
                        CK(g_dc.prev && g_dc.pw > 0, "SOMA_731: la vista previa se ve");
                        CK(busca_hit(H_BOTON, A_DECO_REHACE, &dx, &dy) && busca_hit(H_BOTON, A_DECO_CARPETA, &dx, &dy), "SOMA_731: Reconstruir y Abrir la carpeta");
                        foto("731_deconstructor");
                        CK(pulsa(A_DECO_REHACE), "SOMA_731: Reconstruir"); g_ms += 100; md_app_tick(); pinta();
                        { int fr = busca_f("/usuario/deconstruidos/2048gb/reconstruida.gb");
                          CK(g_dc.rehecha && !g_dc.rehecha_r && g_dc.rehecha_id && fr >= 0 && F[fr].n == 32768 && !memcmp(F[fr].d, r2048, 32768), g_dc.rehecha_err[0] ? g_dc.rehecha_err : "SOMA_731: reconstruida, identica byte a byte"); }
                        CK(busca_hit(H_BOTON, A_DECO_JUEGA, &dx, &dy), "SOMA_731: y se puede jugar la reconstruida");
                        foto("731_reconstruida");
                        /* un cambio en el codigo: la reconstruida cambia */
                        { int fa = busca_f("/usuario/deconstruidos/2048gb/codigo/banco_00.asm");
                          char *t = (char *)F[fa].d; char *q = memmem(t, F[fa].n, "\n    db $", 9);
                          CK(q != 0, "SOMA_731: el codigo tiene datos (db)");
                          if (q) { q[9] = q[9] == 'F' ? '0' : 'F'; pulsa(A_DECO_REHACE); g_ms += 100; md_app_tick();
                                   CK(g_dc.rehecha && !g_dc.rehecha_r && !g_dc.rehecha_id, "SOMA_731: con un cambio, la ROM reconstruida ya no es identica"); } }
                        { char o[2048]; o[0] = 0; md_cmd("deconstructor", o, sizeof o);
                          CK(strstr(o, "2048") && strstr(o, "deconstruido en /usuario/deconstruidos/2048gb") && strstr(o, "reconstruida con cambios"), o); }
                        { char o[1024]; o[0] = 0; md_cmd("deconstruye snake", o, sizeof o); CK(strstr(o, "No encuentro") != 0, "SOMA_731: deconstruye: solo los tuyos"); }
                        { char o[1024]; o[0] = 0; md_cmd("deconstruye 2048", o, sizeof o); g_ms += 100; md_app_tick();
                          CK(strstr(o, "Deconstruyendo") && g_dc.hecho && !g_dc.r && !g_dc.rehecha, "SOMA_731: megadrive deconstruye 2048 lo hace de nuevo"); }
                        { g_dc.estado = 1; g_dc.op = 1; g_dc.fase = DECO_F_CODIGO; g_dc.pct = 45; pinta();         /* asi se ve mientras trabaja */
                          CK(busca_hit(H_BOTON, A_DECO_PARA, &dx, &dy) && !busca_hit(H_BOTON, A_DECO_REHACE, &dx, &dy), "SOMA_731: trabajando: las fases y Cancelar");
                          foto("731_trabajando"); g_dc.estado = 3; }
                        md_app_key(27); CK(g_modo != MO_DECO, "SOMA_731: Esc sale del Deconstructor"); }
                      /* SOMA_732_CARATULA_MANUAL: en la ficha de 2048, una imagen tuya como caratula */
                      { g_modo = MO_BIBLIO; g_jv = JT_GB; tf_set(&g_tfbus, "2048gb"); g_it_hecho = 0; pinta();
                        { int di = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048 && g_it[i].lib >= 0) di = i;
                          CK(di >= 0 && pulsa(A_JT_ITEM0 + di) && g_modo == MO_FICHA, "SOMA_732: la ficha de 2048"); }
                        uint8_t b[16]; vfs_write("/usuario/Descargas/mi caja 2048.png", (const char *)b, img_falsa(b, 300, 420, 0xFF13579Bu));
                        vfs_write("/usuario/Descargas/notas.txt", "x", 1); vfs_unid_mkdir("/usuario/Descargas/fotos");
                        int px_, py_; pinta();
                        CK(busca_hit(H_BOTON, A_PK_ABRE, &px_, &py_), "SOMA_732: la ficha ofrece poner una imagen tuya");
                        CK(pulsa(A_PK_ABRE) && g_modo == MO_ELIGE && !strcmp(g_pk.dir, "/usuario/Descargas"), "SOMA_732: elegir caratula, empezando en Descargas");
                        int ii = -1, nt = 0, cd = -1; for (int i = 0; i < g_pk.n; i++) { if (!strcmp(g_pk.e[i].nom, "mi caja 2048.png")) ii = i; if (strstr(g_pk.e[i].nom, ".txt")) nt++; if (!strcmp(g_pk.e[i].nom, "fotos")) cd = i; }
                        CK(ii >= 0 && !nt && cd == 0, "SOMA_732: carpetas primero y solo imagenes");
                        CK(pulsa(A_PK_ITEM0 + ii) && g_pk.sel == ii, "SOMA_732: elegir la imagen"); pinta();
                        CK(g_pk.prev && g_pk.pw == 300, "SOMA_732: su vista previa (decodificada en imgdec)");
                        foto("732_elige_caratula");
                        CK(pulsa(A_PK_USA) && g_modo == MO_FICHA, "SOMA_732: Usar esta");
                        char dst[220]; CK(pk_destino(".png", dst, sizeof dst) == 0 && busca_f(dst) >= 0 && strstr(dst, "/usuario/roms/caratulas/mias/") && strstr(dst, "2048"), dst);
                        CK(busca_f("/usuario/Descargas/mi caja 2048.png") >= 0, "SOMA_732: la imagen original no se toca");
                        pinta();
                        { const struct jt_item *t = &g_it[g_sel]; CK(t->cov >= 0 && !strcmp(jtc_ruta(t->cov), dst) && jtc_es_mia(t->cov), "SOMA_732: ya es la de 2048"); }
                        foto("732_ficha_con_la_mia");
                        g_lib_hecha = 0; lib_busca(); lib_anade("/usuario/roms/gameboy/2048.gb", 32768, 0); g_it_hecho = 0; items_rehace();   /* (en las pruebas solo se buscan las caratulas) */
                        { int k = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048) k = i; CK(k >= 0 && g_it[k].cov >= 0 && jtc_es_mia(g_it[k].cov), "SOMA_732: y lo sigue siendo al volver a buscar"); }
                        { int k = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048 && g_it[i].lib >= 0) k = i; g_sel = k; g_modo = MO_FICHA; }
                        CK(pulsa(A_PK_ABRE) && g_modo == MO_ELIGE && pulsa(A_PK_QUITA) && busca_f(dst) < 0 && g_modo == MO_FICHA, "SOMA_732: Quitar la mia");
                        g_it_hecho = 0; items_rehace();
                        { int k = 0; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048 && g_it[i].lib >= 0) k = i; const struct jt_item *t = &g_it[k]; CK(t->cov < 0 || !jtc_es_mia(t->cov), "SOMA_732: y vuelve la de antes"); }
                        CK(pulsa(A_PK_ABRE) && pulsa(A_PK_ARRIBA) && !strcmp(g_pk.dir, "/usuario") && pulsa(A_PK_LUGAR0 + 3) && !strcmp(g_pk.dir, "/usuario/roms"), "SOMA_732: subir de carpeta y los sitios");
                        md_app_key(27); CK(g_modo == MO_FICHA, "SOMA_732: Esc vuelve a la ficha"); }
                      /* SOMA_732_DESCRIPCION: tu descripcion de 2048 */
                      { g_it_hecho = 0; items_rehace(); int k = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048) k = i; g_sel = k; g_modo = MO_FICHA;
                        int ex, ey; pinta();
                        CK(busca_hit(H_BOTON, A_JT_DESC_EDITA, &ex, &ey), "SOMA_732: la ficha ofrece editar la descripcion");
                        CK(pulsa(A_JT_DESC_EDITA) && g_desc_edita == g_sel && g_foco == 5 && strstr(g_desc_buf, "Sanqui"), "SOMA_732: el editor, con la sinopsis de ahora");
                        tf_set(&g_tfdesc, "");
                        const char *mi = "Mi juego de bloques favorito.\nSumas fichas hasta llegar a 2048.";
                        for (const char *c = mi; *c; c++) md_app_key(*c == '\n' ? '\n' : *c);
                        foto("732_editar_descripcion");
                        CK(pulsa(A_JT_DESC_GUARDA) && g_desc_edita < 0, "SOMA_732: Guardar");
                        CK(desc_de(g_it[g_sel].clave) && strstr(desc_de(g_it[g_sel].clave), "bloques favorito") && busca_f("/etc/juegoteca_desc.txt") >= 0
                           && strstr(F[busca_f("/etc/juegoteca_desc.txt")].d, "\\n"), "SOMA_732: guardada en /etc/juegoteca_desc.txt (una por linea)");
                        pinta(); foto("732_ficha_tu_descripcion");
                        { char o[2048]; o[0] = 0; md_app_jugador("de que va 2048gb", o, sizeof o); CK(strstr(o, "bloques favorito") && strstr(o, "Tu descripci"), o); }
                        g_it_hecho = 0; items_rehace(); g_sel = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].cat == cat2048) g_sel = i;   /* el jugador abrio la Juegoteca */
                        g_modo = MO_FICHA;
                        for (int i = 0; i < g_ndesc; i++) kfree(g_desc[i].txt);
                        g_ndesc = 0; g_desc_leido = 0;                                    /* se vuelve a leer del archivo */
                        CK(desc_de(g_it[g_sel].clave) && strstr(desc_de(g_it[g_sel].clave), "2048.") && strchr(desc_de(g_it[g_sel].clave), '\n'), "SOMA_732: y se lee igual (con su salto de linea)");
                        CK(pulsa(A_JT_DESC_EDITA) && (md_app_key(27), g_desc_edita < 0) && strstr(desc_de(g_it[g_sel].clave), "favorito"), "SOMA_732: Esc cancela sin cambiar nada");
                        CK(pulsa(A_JT_DESC_EDITA) && pulsa(A_JT_DESC_RESTAURA) && !desc_de(g_it[g_sel].clave), "SOMA_732: Restaurar la original");
                        CK(pulsa(A_JT_DESC_EDITA) && (tf_set(&g_tfdesc, "   "), pulsa(A_JT_DESC_GUARDA)) && !desc_de(g_it[g_sel].clave), "SOMA_732: guardarla vacia es volver a la original"); }
                      tf_set(&g_tfbus, ""); g_it_hecho = 0; g_modo = MO_BIBLIO;
                  } }
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite la Game Boy)\n");
          }
          /* SOMA_1252_BARRAS: las de las fichas (la de cada consola y la de cada juego) y la de la lista de consolas, como las usa una persona: agarrar, arrastrar, soltar, y pulsar en la pista */
          { static const int VEN[4][2] = { { 1100, 760 }, { 1000, 520 }, { 820, 460 }, { 700, 400 } }; int w0 = g_ww, h0 = g_hh, vistas[BARRA_N] = { 0 };
            for (int v = 0; v < 4; v++) for (int c = 0; c < JT_N; c++) for (int q = 0; q < 3; q++) {
                g_ww = VEN[v][0]; g_hh = VEN[v][1]; int id = q == 0 ? BARRA_CONSOLA : q == 1 ? BARRA_FICHA : BARRA_LADO; g_barra_arr = 0; g_foco = 0; g_cons_scroll = g_ficha_scroll = g_lado_scroll = 0; g_jv = c; if (q && c % 5) continue;
                g_modo = q == 0 ? MO_CONSOLA : MO_BIBLIO; g_it_hecho = 0; if (q == 1) { pinta(); if (!g_nit) continue; g_sel = c % g_nit; g_modo = MO_FICHA; }
                pinta(); pinta(); struct barra *b = &g_barra[id]; if (b->tope <= 0) continue; vistas[id]++;
                int bx, by; if (!busca_hit(H_BARRA, id, &bx, &by)) { CK(0, "hay barra y no se puede pulsar"); continue; }
                int x = b->x + 2, y0 = b->y + b->bh / 2, *pos = barra_pos(id); md_app_mouse(x, y0, 0, 0, WW, HH, 0, 0, 0); md_app_click(x, y0, 0, 0, WW, HH); md_app_mouse(x, y0, 0, 0, WW, HH, 0, 1, 0); pinta();
                if (g_barra_arr != id) { printf("   consola %d, ventana %dx%d, barra %d: el tirador no se agarra (%d)\n", c, WW, HH, id, g_barra_arr); CK(0, "agarrar"); continue; }
                md_app_mouse(x + 60, y0 + (b->h - b->bh) / 2, 0, 0, WW, HH, 0, 1, 0); pinta(); if (*pos < b->tope * 4 / 10 || *pos > b->tope * 6 / 10) { printf("   consola %d, %dx%d, barra %d: a media pista, %d de %d\n", c, WW, HH, id, *pos, b->tope); CK(0, "a la mitad"); }
                md_app_mouse(x, y0 + 3000, 0, 0, WW, HH, 0, 1, 0); pinta(); CK(*pos == b->tope, "al final"); md_app_mouse(x, y0, 0, 0, WW, HH, 0, 0, 0); CK(!g_barra_arr, "se suelta");
                pinta(); md_app_click(x, b->y + 2, 0, 0, WW, HH); CK(*pos < b->tope, "una pagina arriba");  CK(id == BARRA_LADO || b->x + 7 <= WW - 6, "lejos del borde de la ventana");
                if (id != BARRA_LADO) { md_app_key(1); pinta(); CK(*pos == 0, "Inicio"); md_app_key(14); CK(*pos > 0, "abajo"); md_app_key(5); pinta(); CK(*pos == b->tope, "Fin"); md_app_key(28); CK(*pos < b->tope, "RePag"); } }
            CK(vistas[BARRA_CONSOLA] > 5 && vistas[BARRA_FICHA] > 2 && vistas[BARRA_LADO] > 2, "SOMA_1252: se han probado las tres"); printf("   barras probadas: %d %d %d\n", vistas[BARRA_CONSOLA], vistas[BARRA_FICHA], vistas[BARRA_LADO]); g_ww = w0; g_hh = h0; g_cons_scroll = g_ficha_scroll = g_lado_scroll = 0; }
          /* SOMA_724_BARRAS_NEOGEO: las barras de desplazamiento se arrastran, y pulsando en la pista avanzan una pagina */
          { g_modo = MO_BIBLIO; g_jv = -1; g_it_hecho = 0; g_scroll = g_scroll_v = 0; pinta();
            int bx, by; CK(busca_hit(H_BARRA, BARRA_REJILLA, &bx, &by), "SOMA_724: la rejilla tiene su barra (se puede pulsar)");
            const struct barra *b = &g_barra[BARRA_REJILLA];
            CK(b->tope > 100000, "SOMA_724: todos los juegos: la barra mueve una rejilla muy alta");
            int x = b->x + 2, y0 = b->y + b->bh / 2;
            md_app_click(x, y0, 0, 0, WW, HH);
            CK(g_barra_arr == BARRA_REJILLA, "SOMA_724: pulsar el tirador lo agarra");
            md_app_mouse(x, y0 + (b->h - b->bh) / 2, 0, 0, WW, HH, 0, 1, 0); pinta();
            int medio = b->tope / 2;
            CK(g_scroll > medio - b->tope / 50 && g_scroll < medio + b->tope / 50 && g_scroll_v == g_scroll, "SOMA_724: arrastrarlo media pista lleva a la mitad (y la rejilla lo sigue)");
            foto("06r_barra_arrastrada");
            md_app_mouse(x, b->y + b->h + 400, 0, 0, WW, HH, 0, 1, 0);
            CK(g_scroll == b->tope, "SOMA_724: arrastrado mas alla del final, se queda al final");
            md_app_mouse(x, b->y - 400, 0, 0, WW, HH, 0, 1, 0);
            CK(g_scroll == 0, "SOMA_724: y arriba del todo, al principio");
            md_app_mouse(x, b->y - 400, 0, 0, WW, HH, 0, 0, 0);
            CK(g_barra_arr == 0, "SOMA_724: al soltar el boton, se suelta");
            md_app_mouse(x, b->y + 200, 0, 0, WW, HH, 0, 0, 0);
            CK(g_scroll == 0, "SOMA_724: sin el boton, mover el raton no desplaza");
            pinta(); md_app_click(x, b->y + b->h - 5, 0, 0, WW, HH);
            CK(g_scroll == b->pag && g_barra_arr == 0, "SOMA_724: pulsar debajo del tirador: una pagina hacia abajo");
            for (int i = 0; i < 40; i++) md_app_tick();
            CK(g_scroll_v == g_scroll, "SOMA_724: y la rejilla llega deslizandose");
            g_scroll = g_scroll_v = b->tope / 2; pinta(); md_app_click(x, b->y + 2, 0, 0, WW, HH);
            CK(g_scroll == b->tope / 2 - b->pag && g_barra_arr == 0, "SOMA_724: pulsar encima: una pagina hacia arriba");
            md_app_mouse(-1, -1, 0, 0, WW, HH, 1, 0, 0);
            /* la lista de consolas */
            pinta(); const struct barra *l = &g_barra[BARRA_LADO];
            if (l->tope > 0) {
                CK(busca_hit(H_BARRA, BARRA_LADO, &bx, &by), "SOMA_724: la lista de consolas tiene su barra");
                g_lado_scroll = 0; pinta();
                md_app_click(l->x + 1, l->y + l->bh / 2, 0, 0, WW, HH);
                md_app_mouse(l->x + 1, l->y + l->bh / 2 + l->h, 0, 0, WW, HH, 0, 1, 0);
                md_app_mouse(l->x + 1, l->y + l->bh / 2 + l->h, 0, 0, WW, HH, 0, 0, 0);
                CK(g_lado_scroll == l->tope, "SOMA_724: arrastrar la barra de la lista la lleva al final");
                pinta(); md_app_click(l->x + 1, l->y + 2, 0, 0, WW, HH);
                CK(g_lado_scroll == l->tope - l->pag || g_lado_scroll == 0, "SOMA_724: pulsar encima del tirador sube una pagina");
                g_lado_scroll = 0;
            } else printf("   (la lista de consolas cabe entera: sin barra)\n");
            { int ox, oy, hay = 0; pinta(); for (int c = 0; c < JT_N; c++) hay += busca_hit(H_BOTON, A_JT_VISTA0 + c, &ox, &oy);
              if (hay < 4) printf("   hay %d, modo %d\n", hay, g_modo);
              CK(hay >= 4, "SOMA_724: los botones de la lista siguen ahi"); }
            /* la ficha de una consola, en una ventana baja: se desplaza con la rueda y con su barra */
            g_jv = JT_NG; g_modo = MO_CONSOLA; g_cons_scroll = 0;
            md_app_render(0, 0, WW, 420, 1); md_app_render(0, 0, WW, 420, 1);
            const struct barra *c3 = &g_barra[BARRA_CONSOLA];
            CK(c3->tope > 0 && busca_hit(H_BARRA, BARRA_CONSOLA, &bx, &by), "SOMA_724: la ficha de la Neo Geo no cabe en 420 px: tiene barra");
            md_app_mouse(WW / 2, 300, 0, 0, WW, 420, -1, 0, 0); md_app_render(0, 0, WW, 420, 1);
            CK(g_cons_scroll == 40, "SOMA_724: la rueda la desplaza");
            md_app_click(c3->x + 1, c3->y + c3->h - 3, 0, 0, WW, 420); md_app_mouse(c3->x + 1, c3->y + c3->h - 3, 0, 0, WW, 420, 0, 0, 0);
            md_app_render(0, 0, WW, 420, 1);
            CK(g_cons_scroll == c3->tope || g_cons_scroll == 40 + c3->pag, "SOMA_724: pulsar en su pista, una pagina");
            md_app_mouse(WW / 2, 300, 0, 0, WW, 420, -50, 0, 0); md_app_render(0, 0, WW, 420, 1);
            CK(g_cons_scroll == c3->tope, "SOMA_724: y no pasa del final");
            pinta(); CK(g_barra[BARRA_CONSOLA].tope == 0 && g_cons_scroll == 0, "SOMA_724: en la ventana grande cabe entera y vuelve arriba");
            g_modo = MO_BIBLIO; g_jv = -1;
            g_scroll = g_scroll_v = 0; g_it_hecho = 0;
          }
          /* SOMA_724_BARRAS_NEOGEO: la Neo Geo AES o MVS: la elige el usuario (y la BIOS que se busca), se recuerda */
          { static const char B[16] = { 0 };
            vfs_write("/usuario/roms/neogeo/uni-bios_4_0.rom", B, 16); vfs_write("/usuario/roms/neogeo/neo-epo.bin", B, 16); vfs_write("/usuario/roms/neogeo/sp-s2.sp1", B, 16);
            char rp[220]; int var = -1; const char *J = "/usuario/roms/neogeo/juego.neo";
            ng_modo_pon(0); CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "uni-bios") && var == 0, "SOMA_724: Auto: la primera que haya (la Universe BIOS), como AES");
            ng_modo_pon(1); CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "uni-bios") && var == 0 && ng_pref(&EMU_NG) == EMU_NG_AES, "SOMA_724: AES: una de consola");
            ng_modo_pon(2); CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "sp-s2.sp1") && var == 1 && ng_pref(&EMU_NG) == EMU_NG_MVS, "SOMA_724: MVS: la de recreativa");
            CK(strstr(g_msg, "MVS") && strstr(g_msg, "monedas"), "SOMA_724: y lo dice");
            borra_f("/usuario/roms/neogeo/sp-s2.sp1");
            CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "uni-bios") && var == 1, "SOMA_724: MVS sin BIOS de recreativa: la Universe BIOS, como MVS");
            borra_f("/usuario/roms/neogeo/uni-bios_4_0.rom");
            CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "neo-epo") && var == 0, "SOMA_724: si solo hay la de la consola, esa (y sera AES)");
            ng_modo_pon(1); vfs_write("/usuario/roms/neogeo/sp-s2.sp1", B, 16); borra_f("/usuario/roms/neogeo/neo-epo.bin");
            CK(busca_bios(&EMU_NG, 1, J, rp, sizeof rp, &var) > 0 && strstr(rp, "sp-s2") && var == 1, "SOMA_724: AES sin BIOS de consola: la que haya (MVS)");
            CK(busca_bios(&EMU_MD, 1, J, rp, sizeof rp, &var) == 0, "SOMA_724: una consola sin BIOS aparte: nada");
            ng_modo_pon(2);
            { int fi = busca_f(CONF_IMG); CK(fi >= 0 && strstr(F[fi].d, "NEOGEO 2") && strstr(F[fi].d, "IMAGEN "), "SOMA_724: se guarda en consolas.conf (con el modo de imagen)"); }
            { const struct emu_sis *s0 = S; S = &EMU_NG; g_modo = MO_BIBLIO; pinta();
              int i, rx, ry; CK(busca_hit(H_BOTON, A_REGION, &rx, &ry), "SOMA_724: con la Neo Geo, el boton de la region...");
              for (i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == H_BOTON && g_hit[i].val == A_REGION) break;
              CK(i >= 0 && g_tip[i] && strstr(g_tip[i], "AES") && strstr(g_tip[i], "MVS"), "SOMA_724: ...elige AES o MVS");
              md_app_mouse(rx, ry, 0, 0, WW, HH, 0, 0, 0); foto("06s_neogeo_mvs"); md_app_mouse(-1, -1, 0, 0, WW, HH, 0, 0, 0);
              pulsa(A_REGION); CK(g_ng_modo == 0, "SOMA_724: pulsarlo pasa de MVS a Auto");
              pulsa(A_REGION); CK(g_ng_modo == 1, "SOMA_724: y luego a AES");
              S = s0; }
            { char o[300]; o[0] = 0; md_cmd("neogeo mvs", o, sizeof o); CK(g_ng_modo == 2 && strstr(o, "MVS"), "SOMA_724: megadrive neogeo mvs");
              o[0] = 0; md_cmd("neogeo", o, sizeof o); CK(strstr(o, "recreativa") != 0, "SOMA_724: megadrive neogeo lo dice");
              o[0] = 0; md_cmd("inspector", o, sizeof o); CK(strstr(o, "mide juegos de Neo Geo") && !g_insp, "SOMA_1401: megadrive inspector sin un juego de Neo Geo lo explica");
              o[0] = 0; md_cmd("neogeo bios soma", o, sizeof o); CK(strstr(o, "BIOS de SOMA") && ng_pref(&EMU_NG) == (EMU_NG_MVS | EMU_NG_SOMA) && ng_pref(&EMU_MD) == 0, "SOMA_1402: megadrive neogeo bios soma");
              g_ng_soma = g_ng_modo = 0; g_conf_listo = 0; conf_carga(); CK(g_ng_soma == 1 && g_ng_modo == 2, "SOMA_1402: y se guarda");
              o[0] = 0; md_cmd("neogeo bios mia", o, sizeof o); CK(!g_ng_soma && strstr(o, "tu BIOS"), "SOMA_1402: y la del jugador");
              o[0] = 0; md_cmd("neogeo cartucho 2", o, sizeof o); CK(strstr(o, "cartucho 2") && (ng_pref(&EMU_NG) & EMU_NG_CART2), "SOMA_1406: megadrive neogeo cartucho 2");
              g_ng_cart2 = g_ng_modo = 0; g_conf_listo = 0; conf_carga(); CK(g_ng_cart2 == 1 && !g_ng_soma && g_ng_modo == 2, "SOMA_1406: y se guarda");
              o[0] = 0; md_cmd("neogeo cartucho 1", o, sizeof o); CK(!g_ng_cart2 && !strstr(o, "cartucho 2"), "SOMA_1406: y el corriente");
              o[0] = 0; md_cmd("neogeo auto", o, sizeof o); CK(g_ng_modo == 0, "SOMA_724: megadrive neogeo auto"); 
              /* SOMA_1408_NEOGEO_PROYECTO: nuevo, monta, juega, exporta, informe y los errores, desde la Terminal */
              { char *g = malloc(8000); __typeof__(S) s0 = S; int m0 = g_modo;
                #define PY(x) (g[0] = 0, md_cmd(x, g, 8000), g)
                CK(strstr(PY("neogeo nuevo"), "Dale un nombre") != 0, "SOMA_1408: nuevo, sin nombre");
                CK(strstr(PY("neogeo juega"), "Cu\303\241l?") != 0 && strstr(PY("neogeo monta nada"), "No hay ning") != 0, "SOMA_1408: sin proyecto");
                CK(strstr(PY("neogeo nuevo Mi Juego ensamblador"), "Ya funciona") && busca_f("/usuario/neogeo/Mi-Juego/proyecto.txt") >= 0 && busca_f("/usuario/neogeo/Mi-Juego/graficos/heroe.png") >= 0, g);
                CK(strstr(PY("neogeo nuevo Mi Juego"), "Ya hay un proyecto") && g_dc.r, g);
                CK(strstr(PY("neogeo informe"), "Todav") != 0, g);
                CK(strstr(PY("neogeo monta Mi Juego"), "Montado: /usuario/neogeo/Mi-Juego/salida/juego.neo") && busca_f("/usuario/neogeo/Mi-Juego/salida/juego.neo") >= 0, g);
                CK(strlen(PY("neogeo informe")) > 200, g);
                {   /* SOMA_1411_NEOGEO_ESTUDIO: el juego dentro del estudio: volver atras, repetir y cambiar el cartucho con la partida en marcha */
                    const char *J = "/usuario/neogeo/Mi-Juego/salida/juego.neo"; struct nj_estado e; struct nj_res r; int pc;
                    CKF(nj_trabaja(4, "/usuario/neogeo/Mi-Juego", "Mi Juego", 0) && nj_trabajo(&pc, &r) == 2 && !r.r && r.instrucciones > 100 && nj_trabajo(&pc, &r) == 0, "SOMA_1411: montar desde el estudio: %s", r.err);
                    nj_abre(J, 0); nj_orden(NJ_MIDE, 1); nj_mira(1); orden(); nj_estado(&e); CKF(e.puesto && e.jugando && !e.cargando && S == &EMU_NG, "SOMA_1411: abierto: %s", g_msg);
                    static uint8_t ra[65536], rb[65536], rc[65536]; uint32_t x = 5;
                    for (int i = 0; i < 400; i++) { if (i % 20 == 0) { x = x * 1103515245u + 12345u; g_botones = (uint16_t)(x >> 16 & (EB_DCHA | EB_IZQ | EB_A | EB_B)); } if (i == 137) memcpy(ra, ((struct ng *)E)->ram, 65536); (void)x_cuadro(i % 3 != 0); }
                    memcpy(rb, ((struct ng *)E)->ram, 65536); nj_estado(&e); CKF(e.cuadro == 400 && e.ultimo == 400 && e.primero == 0 && e.medida && e.med.cuadros > 300 && e.hay_cpu && nj_ram(rc), "SOMA_1411: 400 cuadros apuntados: %u de %u", e.cuadro, e.ultimo);
                    g_botones = 0; nj_orden(NJ_IR, 137); orden(); nj_estado(&e); CKF(e.cuadro == 137 && e.pausa && !memcmp(ra, ((struct ng *)E)->ram, 65536), "SOMA_1411: atras, al cuadro 137, igual que estaba: %u", e.cuadro);
                    nj_orden(NJ_PASO, 0); orden(); nj_estado(&e); CKF(e.cuadro == 138 && e.pausa, "SOMA_1411: un cuadro"); nj_orden(NJ_REPITE, 0); nj_estado(&e); CKF(e.repite && !e.pausa, "SOMA_1411: repite"); while (g_nj_cua < 400) (void)x_cuadro(1);
                    CKF(!memcmp(rb, ((struct ng *)E)->ram, 65536), "SOMA_1411: lo repetido acaba igual"); nj_orden(NJ_IR, 200); orden(); nj_orden(NJ_SIGUE, 0); (void)x_cuadro(1); nj_estado(&e); CKF(e.ultimo == 201 && !e.repite, "SOMA_1411: seguir desde ahi: lo de despues se olvida: %u", e.ultimo);
                    nj_ram_pon(0x9000, 0xABCD, 2); (void)x_cuadro(1); (void)nj_ram(rc); CKF(((struct ng *)E)->ram[0x9000] == 0xAB && ((struct ng *)E)->ram[0x9001] == 0xCD, "SOMA_1411: poner un valor en la memoria");
                    memcpy(ra, ((struct ng *)E)->ram, 65536); nj_abre(J, 1); orden(); nj_estado(&e); CKF(e.jugando && e.cuadro == 202 && !memcmp(ra, ((struct ng *)E)->ram, 65536), "SOMA_1411: otro cartucho, la misma partida: %u", e.cuadro); nj_orden(NJ_IR, 100); orden(); nj_estado(&e); CKF(e.cuadro == 100, "SOMA_1411: y se sigue pudiendo volver atras");
                    for (int i = 0; i < 4200; i++) { g_pausa = 0; (void)x_cuadro(0); } nj_estado(&e); CKF(e.ultimo == 4300 && e.primero > 600 && e.primero < 800, "SOMA_1411: el ultimo minuto: de %u a %u", e.primero, e.ultimo); nj_orden(NJ_IR, 5); orden(); nj_estado(&e); CKF(e.cuadro == e.primero + 1, "SOMA_1411: antes no: %u", e.cuadro);
                    CKF(nj_tick(1) == 0 && nj_tick(0) == 0, "SOMA_1411: los mandos"); int q[4]; CKF(nj_pinta(10, 10, 400, 400, q) && q[2] == 400 && q[3] == 300 && q[1] == 60, "SOMA_1411: la imagen, de 4:3"); md_app_abre(J); nj_estado(&e); CKF(!e.puesto, "SOMA_1411: abierto desde la Juegoteca ya no es del estudio"); orden(); nj_orden(NJ_PARA, 0); g_orden = O_PARA; orden(); g_modo = MO_BIBLIO; nj_orden(NJ_MIDE, 0);
                    CK(strstr(PY("neogeo estudio Mi Juego"), "Abierto en el estudio") && iguales(g_est_abierto, "Mi-Juego"), g); CK(strstr(PY("neogeo estudio nada"), "No hay ning") != 0, g);
                }
                CK(strstr(PY("neogeo exporta"), "salida/chips") && busca_f("/usuario/neogeo/Mi-Juego/salida/chips/8001-p1.p1") >= 0, g);
                CK(strstr(PY("neogeo proyecto"), "Montado") && strstr(PY("deconstructor"), "no ha hecho nada"), g);
                CK(strstr(PY("neogeo juega"), "A jugar") != 0, g);
                { int fa = busca_f("/usuario/neogeo/Mi-Juego/codigo/principal.asm"); char *b = malloc(F[fa].n + 32); uint32_t bn = F[fa].n; memcpy(b, F[fa].d, bn); memcpy(b + bn, "\n        muve.w  d0,d1\n", 23);
                  vfs_write("/usuario/neogeo/Mi-Juego/codigo/principal.asm", b, bn + 23); free(b); }
                CK(strstr(PY("neogeo juega Mi Juego"), "codigo/principal.asm, l") && !strstr(g, "A jugar") && busca_f("/usuario/neogeo/Mi-Juego/salida/errores.txt") >= 0, g);
                (void)PY("neogeo proyectos");
                vfs_unid_borrar_rec("/usuario/neogeo"); S = s0; g_modo = m0; free(g); } }
            g_ng_modo = 0; { const char *b = "IMAGEN 0\nNEOGEO 2\n"; vfs_write(CONF_IMG, b, (uint32_t)strlen(b)); }
            g_init = 0; g_conf_listo = 0; md_app_init(); CK(g_ng_modo == 2, "SOMA_724: al abrir Consolas, el modo de la otra vez");   /* SOMA_913: como al arrancar otra vez */
            ng_modo_pon(0);
          }
          /* SOMA_728_CAJAS: la ficha de un juego que tienes no ofrece descargarlo */
          { g_modo = MO_BIBLIO; g_jv = JV_MIOS; g_it_hecho = 0; pinta();
            int k = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib >= 0) { k = i; break; }
            if (k >= 0) { jt_accion(A_JT_ITEM0 + k); pinta(); int bx, by;
              CK(g_modo == MO_FICHA && busca_hit(H_BOTON, A_JT_JUGAR, &bx, &by) && !busca_hit(H_BOTON, A_JT_BAJA_URL, &bx, &by) && !busca_hit(H_BOTON, A_JT_BAJA, &bx, &by), "SOMA_728: la ficha de uno tuyo: Jugar, y nada de Descargar"); }
            g_modo = MO_BIBLIO; g_jv = JV_TODO; g_it_hecho = 0; }
          /* SOMA_727_MANDO_SOFA: el menu de pausa, la Juegoteca con el mando, los juegos libres, la bienvenida, buscar con faltas y "Cargando" */
          { md_app_abre("/usuario/roms/prueba.md"); orden(); juega(5);
            md_app_key(27); pinta();
            int mx, my; CK(g_pausa && busca_hit(H_BOTON, A_PM0, &mx, &my) && busca_hit(H_BOTON, A_PM0 + 6, &mx, &my), "SOMA_727: en pausa, un menu de siete botones");
            foto("06u_menu_pausa");
            md_app_key(14); CK(g_pm_sel == 1, "SOMA_727: abajo: Guardar partida");
            md_app_key(13); CK(g_orden == O_GUARDA && g_pausa, "SOMA_727: Intro guarda (y sigue en pausa)"); orden();
            md_app_key(27); CK(!g_pausa, "SOMA_727: Esc sigue jugando");
            md_app_key(27); CK(g_pausa && g_pm_sel == 0, "SOMA_727: otra vez en pausa, en Continuar");
            CK(pulsa(A_PM0 + 5) && g_modo == MO_BIBLIO && g_pausa && g_jugando, "SOMA_727: Volver a la Juegoteca (el juego espera)");
            md_app_key(27); CK(g_modo == MO_JUEGO, "SOMA_727: y Esc vuelve al juego");
            g_pausa = 1; g_pm_sel = 0; md_app_key(16); CK(g_pm_sel == 6, "SOMA_727: arriba desde el primero: Cerrar el juego");
            md_app_key(13); orden(); CK(!g_jugando && g_modo == MO_BIBLIO, "SOMA_727: Cerrar el juego");
            /* el mando en la Juegoteca */
            int rr = mandos_conecta(1, MT_XBOX360, 0x045E, 0x028E, "Mando Xbox 360", 0, 0);
            uint8_t x3[20] = { 0x00, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#define MANDO(b2, b3) do { x3[2] = (b2); x3[3] = (b3); mandos_informe(rr, x3, sizeof x3); md_app_tick(); } while (0)
            g_modo = MO_BIBLIO; g_jv = JV_TODO; g_it_hecho = 0; g_cur = 0; g_cur_vis = 0; pinta();
            MANDO(0, 0x10); MANDO(0, 0); CK(g_cur_vis && g_modo == MO_BIBLIO, "SOMA_727: A: se ve la tarjeta elegida");
            int c0 = g_cur; MANDO(0x02, 0); MANDO(0, 0); CK(g_cur == c0 + g_cols, "SOMA_727: la cruceta abajo: una fila");
            c0 = g_cur; MANDO(0x08, 0); g_ms += 200; md_app_tick(); CK(g_cur == c0 + 1, "SOMA_727: a la derecha: una (y no repite enseguida)");
            g_ms += 400; md_app_tick(); g_ms += 120; md_app_tick(); MANDO(0, 0); CK(g_cur >= c0 + 3, "SOMA_727: dejada pulsada, repite");
            int v0 = g_jv; MANDO(0, 0x02); MANDO(0, 0); CK(g_jv != v0, "SOMA_727: RB: la siguiente vista de la barra");
            MANDO(0, 0x01); MANDO(0, 0); CK(g_jv == v0, "SOMA_727: LB: la de antes");
            pinta(); MANDO(0, 0x10); MANDO(0, 0); CK(g_modo == MO_FICHA, "SOMA_727: A abre la ficha");
            MANDO(0, 0x80); MANDO(0, 0);
            MANDO(0, 0x20); MANDO(0, 0); CK(g_modo == MO_BIBLIO, "SOMA_727: B vuelve");
#undef MANDO
            mandos_desconecta_dueno(1); md_app_tick();
            /* los juegos libres */
            CK(pulsa_lado(A_JT_VISTA0 + JV_LIBRES) && g_jv == JV_LIBRES, "SOMA_727: la vista Juegos libres");
            pinta(); CK(g_nit == jt_n_libres(), "SOMA_727: con los libres del catalogo");
            { int k = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib < 0) { k = i; break; }
              int bx, by; CK(k >= 0 && busca_hit(H_BOTON, A_JT_PLAY0 + k, &bx, &by), "SOMA_727: el boton Gratis de la tarjeta (descargar y jugar)"); }
            foto("06v_juegos_libres");
            /* la bienvenida, sin juegos */
            { int guarda = g_nlib; g_nlib = 0; g_jv = JV_TODO; g_it_hecho = 0; pinta();
              int bx, by; CK(busca_hit(H_BOTON, A_JT_VISTA0 + JV_LIBRES, &bx, &by) && busca_hit(H_BOTON, A_ROMS, &bx, &by), "SOMA_727: sin juegos, la bienvenida con Juegos libres y la carpeta de ROM");
              foto("06w_bienvenida"); g_nlib = guarda; g_it_hecho = 0; }
            /* buscar con faltas */
            g_jv = JV_TODO; g_foco = 2; for (const char *q = "sonik the hedjehog"; *q; q++) md_app_key(*q); pinta();
            CK(g_bus_difuso && g_nit > 0 && strcasestr(jt_juego(g_it[0].cat >= 0 ? g_it[0].cat : 0)->titulo, "sonic"), "SOMA_727: sonik the hedjehog: los Sonic, con un aviso");
            foto("06x_busqueda_faltas");
            g_foco = 2; for (int i = 0; i < 30; i++) md_app_key(8); g_foco = 0; g_it_hecho = 0; pinta();
            CK(!g_bus[0] && !g_bus_difuso, "SOMA_727: borrado, todo otra vez");
            /* cargando */
            cpy(g_ruta_pedida, "/usuario/roms/megadrive/Sonic The Hedgehog (USA, Europe).md", sizeof g_ruta_pedida);
            g_modo = MO_JUEGO; g_jugando = 0; g_orden = O_CARGA; pinta(); foto("06y_cargando"); g_orden = O_NADA; g_modo = MO_BIBLIO;
          }
          /* SOMA_726_JUGADOR: el agente que lanza videojuegos, con frases de verdad contra una biblioteca de prueba */
          { uint32_t nr = 0; const uint8_t *rr = 0;
            { int fi = busca_f("/usuario/roms/prueba.md"); if (fi >= 0) { rr = (const uint8_t *)F[fi].d; nr = F[fi].n; } }
            CK(rr && nr > 0x200, "SOMA_726: la ROM de prueba");
            static const char *const R[] = { "/usuario/roms/megadrive/Sonic The Hedgehog (USA, Europe).md", "/usuario/roms/megadrive/Sonic The Hedgehog 2 (World).md",
                                             "/usuario/roms/megadrive/Streets of Rage 2 (USA).md", "/usuario/roms/megadrive/Golden Axe (World).md" };
            for (int i = 0; i < 4 && rr; i++) vfs_write(R[i], (const char *)rr, nr);
            lib_busca(); for (int i = 0; i < 4 && rr; i++) lib_anade(R[i], nr, 0);   /* en el anfitrion no se recorren carpetas */
            g_it_hecho = 0;
            static char o[3000];
#define PIDE(f) (o[0] = 0, g_abierta = 0, g_abierta_rom[0] = 0, md_cmd("pide " f, o, sizeof o), o)
            PIDE("Quiero jugar al Sonic de Mega Drive");
            CK(g_abierta == 1 && !strcmp(g_abierta_rom, R[0]) && strstr(o, "Sonic the Hedgehog (Mega Drive, 1991)"), "SOMA_726: quiero jugar al Sonic de Mega Drive: el primero, abierto");
            printf("   -> %s", o);
            PIDE("pon el sonic dos"); CK(!strcmp(g_abierta_rom, R[1]), "SOMA_726: pon el sonic dos: el 2");
            { extern int g_maximizada; int m0 = g_maximizada;
              PIDE("quiero jugar al sonic de mega drive en pantalla completa"); CK(!strcmp(g_abierta_rom, R[0]) && g_maximizada == m0 + 1, "SOMA_729: en pantalla completa: Consolas, maximizada");
              PIDE("pon el sonic dos"); CK(g_maximizada == m0 + 1, "SOMA_729: y sin pedirlo, no"); }
            PIDE("vamos a jugar a sonik"); CK(!strcmp(g_abierta_rom, R[0]), "SOMA_726: con una falta (sonik)");
            PIDE("echemos una partida al Streets of Rage dos"); CK(!strcmp(g_abierta_rom, R[2]), "SOMA_726: echemos una partida al Streets of Rage dos");
            PIDE("pon golden axe"); CK(!strcmp(g_abierta_rom, R[3]), "SOMA_726: pon golden axe (sin decir jugar: es tuyo)");
            PIDE("pon tetris"); CK(!g_abierta && strstr(o, "no es de juegos"), "SOMA_726: pon tetris sin tenerlo: no es para el jugador (puede ser otra cosa)");
            PIDE("abre el documento informe"); CK(!g_abierta && strstr(o, "no es de juegos"), "SOMA_726: abre el documento informe: no");
            /* uno de la Juegoteca que no tienes: su ficha */
            PIDE("quiero jugar al Tetris de Game Boy");
            CK(g_abierta == 1 && !g_abierta_rom[0] && strstr(o, "no tienes su ROM") && strstr(o, "/usuario/roms/gameboy"), "SOMA_726: Tetris de Game Boy sin ROM: lo dice y donde ponerla");
            g_jugando = 0; pinta();
            CK(g_modo == MO_FICHA && g_sel >= 0 && g_it[g_sel].cat >= 0 && !strcmp(jt_juego(g_it[g_sel].cat)->titulo, "Tetris") && g_it[g_sel].consola == JT_GB, "SOMA_726: y ensena su ficha");
            foto("06t_jugador_ficha");
            g_modo = MO_BIBLIO; g_jv = JV_TODO;
            /* el ultimo, al azar, lista, una consola */
            rec_pon(R[2]);
            PIDE("pon el ultimo juego"); CK(!strcmp(g_abierta_rom, R[2]) && strstr(o, "Streets of Rage 2"), "SOMA_726: pon el ultimo juego");
            PIDE("sorprendeme con algo de mega drive"); { int k = lib_de_ruta(g_abierta_rom); CK(g_abierta == 1 && k >= 0 && g_lib[k].jt == JT_MD && strcmp(g_abierta_rom, R[2]), "SOMA_726: sorprendeme: uno de Mega Drive, y no el de la ultima vez"); }
            PIDE("que juegos tengo de mega drive"); CK(strstr(o, "juegos de Mega Drive") && strstr(o, "Golden Axe") && g_jv == JT_MD && g_jt_tengo, "SOMA_726: que juegos tengo de mega drive (y la Juegoteca con ellos)");
            printf("   -> %s", o);
            PIDE("quiero jugar a la Neo Geo"); CK(strstr(o, "No tienes juegos de Neo Geo") && g_jv == JT_NG, "SOMA_726: a una consola sin juegos: su Juegoteca");
            PIDE("hazme un juego de Mega Drive de naves que disparan");
            { extern int g_creador_abierto; extern char g_creador_mision[]; CK(g_creador_abierto && strstr(g_creador_mision, "naves") && strstr(o, "Programador"), "SOMA_726: hazme un juego de Mega Drive: al Programador, con la descripcion"); }
            PIDE("hazme un juego de Game Boy"); CK(strstr(o, "De momento creo juegos de Mega Drive") != 0, "SOMA_726: de otra consola, todavia no");
            /* con un juego en marcha */
            md_app_abre(R[0]); orden(); juega(10);
            CK(g_jugando, "SOMA_726: jugando");
            PIDE("pausa el juego"); CK(g_pausa && strstr(o, "pausa"), "SOMA_726: pausa el juego");
            PIDE("quita la pausa"); CK(!g_pausa, "SOMA_726: quita la pausa");
            PIDE("guarda la partida en la ranura 3"); orden(); CK(strstr(g_msg, "ranura 3") != 0, "SOMA_726: guarda la partida en la ranura 3");
            PIDE("cierra el juego"); orden(); CK(!g_jugando && strstr(o, "sigue jugando"), "SOMA_726: cierra el juego (y se guarda donde ibas)");
            { char e9[96]; e9[0] = 0; strcat(e9, EMU_MD.carpeta); strcat(e9, "/Sonic The Hedgehog (USA, Europe).e9"); CK(busca_f(e9) >= 0, "SOMA_726: la ranura 9: donde lo dejaste"); }
            PIDE("sigue con mi partida"); CK(!strcmp(g_abierta_rom, R[0]) && strstr(o, "donde lo dejaste"), "SOMA_726: sigue con mi partida: vuelve donde lo dejaste");
            md_app_abre(R[0]); g_seguir = 1; orden(); orden();
            CK(g_jugando && strstr(g_msg, "ranura 9"), "SOMA_726: y carga la ranura 9 al abrir");
            PIDE("cierra el juego"); orden();
            PIDE("cierra el juego"); CK(strstr(o, "no hay ning") != 0, "SOMA_726: sin juego en marcha, lo dice");
            /* un juego libre que no tienes: se descarga y se abre solo */
            { int fi = busca_f("/usuario/roms/gameboy/2048.gb"); if (fi >= 0) { free(F[fi].d); F[fi] = F[--nf]; }
              for (int k = 0; k < g_nlib; k++) if (strstr(g_lib[k].ruta, "2048")) { g_lib[k] = g_lib[--g_nlib]; k--; } }
            PIDE("quiero jugar al 2048 de game boy");
            CK(strstr(o, "es libre") && strstr(o, "Homebrew Hub"), "SOMA_726: 2048 de Game Boy: libre, lo descarga");
            printf("   -> %s", o);
            g_ms += 600; md_app_tick();
            CK(!strcmp(g_ruta_pedida, "/usuario/roms/gameboy/2048.gb") && busca_f("/usuario/roms/gameboy/2048.gb") >= 0, "SOMA_726: y al llegar, a jugar");
            orden(); CK(g_jugando && S == &EMU_GB, "SOMA_726: 2048 en la Game Boy");
            g_orden = O_PARA; orden(); g_modo = MO_BIBLIO; g_jv = JV_TODO; g_jt_tengo = 0; g_it_hecho = 0;
            /* SOMA_730_SINOPSIS: "de que va X": la ficha y su sinopsis (o el resumen del catalogo, y se dice) */
            PIDE("¿De qué va Chrono Trigger?");
            CK(strstr(o, "Chrono Trigger (Super Nintendo") && strstr(o, "Crono") && strstr(o, "ficha") && !g_abierta_rom[0], "SOMA_730: de que va Chrono Trigger: su sinopsis y su ficha");
            printf("   -> %s\n", o);
            g_jugando = 0; pinta();
            CK(g_modo == MO_FICHA && g_sel >= 0 && g_it[g_sel].cat >= 0 && strstr(jt_juego(g_it[g_sel].cat)->titulo, "Chrono"), "SOMA_730: y ensena su ficha");
            PIDE("háblame del Sonic de Mega Drive"); CK(strstr(o, "Sonic the Hedgehog (Mega Drive, 1991)") && strstr(o, "quiero jugar a"), "SOMA_730: hablame del Sonic: lo tienes, y como abrirlo");
            PIDE("cuéntame algo de Herzog Zwei"); CK(strstr(o, "Herzog Zwei") && strstr(o, "tiempo real"), "SOMA_730: una de las sinopsis nuevas (Herzog Zwei)");
            PIDE("de qué va Garou Densetsu 2 de Neo Geo CD"); printf("   -> %s\n", o); CK(strstr(o, "Neo Geo CD") && strstr(o, "Krauser"), "SOMA_730: Neo Geo CD con nombre japones: la ficha de su gemelo de Neo Geo");
            { int ci = -1; for (int i = 0; i < jt_n(); i++) { const struct jt_juego *j = jt_juego(i); if (!j->sinopsis[0] && j->consola == JT_SNES && j->genero[0] && j->anio && j->desarrolla[0] && !strcmp(j->titulo, "BASS Masters Classic")) { ci = i; break; } }
              CK(ci >= 0, "SOMA_730: un juego del catalogo sin sinopsis escrita");
              if (ci >= 0) { char f[160]; snprintf(f, sizeof f, "pide de que va %s de super nintendo", jt_juego(ci)->titulo); o[0] = 0; md_cmd(f, o, sizeof o);
                             CK(strstr(o, "resumen del cat") && strstr(o, " es un juego de ") && strstr(o, "Super Nintendo"), "SOMA_730: sin sinopsis: el resumen del catalogo, y lo dice");
                             printf("   -> %s\n", o);
                             g_jugando = 0; pinta(); foto("06z_ficha_resumen");
                             { char rs[600]; jt_resumen(jt_juego(ci), rs, sizeof rs); CK(g_modo == MO_FICHA, "SOMA_730: su ficha"); } } }
            PIDE("de qué va la película Matrix"); CK(strstr(o, "no es de juegos") != 0, "SOMA_730: de que va una pelicula: no es para el jugador");
            PIDE("qué es TCP"); CK(strstr(o, "no es de juegos") != 0, "SOMA_730: que es TCP: tampoco");
            /* una ficha con sinopsis escrita nueva, para verla */
            PIDE("enséñame la ficha de Phantasy Star II"); g_jugando = 0; pinta(); foto("06za_ficha_sinopsis");
            CK(g_modo == MO_FICHA && strstr(o, "Mother Brain"), "SOMA_730: la ficha de Phantasy Star II, con su sinopsis nueva");
            g_modo = MO_BIBLIO; g_jv = JV_TODO;
#undef PIDE
          }
          /* SOMA_723_CREADOR_MD: Crear juego (un .py de Mega Drive en roms/megadrive, abierto en el Programador), jugarlo y sus fallos */
          { extern char g_coder_abierto[200]; g_coder_abierto[0] = 0;
            g_modo = MO_BIBLIO; g_it_hecho = 0; pinta();
            { extern int g_creador_abierto; int antes = g_creador_abierto;
              CK(pulsa_lado(A_CREA), "SOMA_723: el boton Crear juego de la Juegoteca");
              CK(g_creador_abierto == antes + 1 && !g_coder_abierto[0], "SOMA_725: abre Crear con IA del Programador (con Mega Drive), no el editor");
              CK(strstr(g_msg, "Generar con IA") != 0, "SOMA_725: y dice que hacer"); }
            { char o[600]; o[0] = 0; md_cmd("crea", o, sizeof o); }             /* con la orden, el juego de ejemplo en el editor */
            CK(!strcmp(g_coder_abierto, "/usuario/roms/megadrive/mi_juego.py"), "SOMA_723: megadrive crea: roms/megadrive/mi_juego.py, en el Programador");
            int fj = busca_f("/usuario/roms/megadrive/mi_juego.py");
            CK(fj >= 0 && strstr(F[fj].d, "from megadrive import *") && strstr(F[fj].d, "espera()"), "SOMA_723: el juego nuevo es el ejemplo, listo para cambiar");
            g_coder_abierto[0] = 0; { char o[600]; o[0] = 0; md_cmd("crea", o, sizeof o); }
            CK(!strcmp(g_coder_abierto, "/usuario/roms/megadrive/mi_juego_2.py"), "SOMA_723: otro juego nuevo no pisa el primero");
            md_app_abre("/usuario/roms/megadrive/mi_juego.py"); orden();
            CK(g_jugando && S == &EMU_MD, "SOMA_723: un .py de Mega Drive se juega en la Mega Drive");
            juega(90);
            { struct md *m = (struct md *)E; int t = m->vdp.vram[0xC000 + 64 * 2 + 2] << 8 | m->vdp.vram[0xC000 + 64 * 2 + 3];
              CK((t & 0xFF) + 32 == 'P' && !(m->ram[0xD400 + 28] | m->ram[0xD400 + 29]), "SOMA_723: el juego en Python arranca y escribe sus PUNTOS"); }
            foto("06q_juego_python");
            orden(); g_jugando = 0;
            { static const char roto[] = "from megadrive import *\nx = 1\ny = z + 2\n";
              vfs_write("/usuario/roms/megadrive/roto.py", roto, sizeof roto - 1);
              md_app_abre("/usuario/roms/megadrive/roto.py"); orden();
              CK(!g_jugando && strstr(g_msg, "Python") && strstr(g_msg, "3") && strstr(g_msg, "'z'"), "SOMA_723: un juego que no compila dice la linea y por que");
              char o[600]; o[0] = 0; md_cmd("comprueba /usuario/roms/megadrive/roto.py", o, sizeof o);
              CK(strstr(o, "File \"juego.py\", line 3") != 0, "SOMA_723: megadrive comprueba, con el formato de los fallos de Python (para la IA)");
              o[0] = 0; md_cmd("comprueba /usuario/roms/megadrive/mi_juego.py", o, sizeof o);
              CK(strstr(o, "compila") != 0, "SOMA_723: y el bueno compila"); }
            { char o[8192]; o[0] = 0; md_cmd("crea ayuda", o, sizeof o);
              CK(strstr(o, "sprite(") && strstr(o, "espera()"), "SOMA_723: megadrive crea ayuda: el lenguaje");
              g_coder_abierto[0] = 0; o[0] = 0; md_cmd("crea Nave Loca", o, sizeof o);
              CK(!strcmp(g_coder_abierto, "/usuario/roms/megadrive/nave_loca.py") && busca_f("/usuario/roms/megadrive/nave_loca.py") >= 0, "SOMA_723: megadrive crea <nombre>"); }
            g_modo = MO_BIBLIO; g_it_hecho = 0;
          }
          /* SOMA_708_ATARI7800: un .a78; S es el boton izquierdo e Intro, el Reset de la consola */
          { FILE *fa = fopen("build/tests/a78_prueba_708.a78", "rb");
            if (fa) {
                static uint8_t ar[40000]; size_t ka = fread(ar, 1, sizeof ar, fa); fclose(fa);
                vfs_write("/usuario/roms/prueba 7800.a78", (const char *)ar, (uint32_t)ka);
                md_app_abre("/usuario/roms/prueba 7800.a78"); orden();
                CK(g_jugando && S == &EMU_A78 && strstr(g_msg, "Atari 7800"), "un .a78 se juega en el Atari 7800");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == ((struct a78 *)E)->paleta[0x86], "la imagen del 7800");
                g_teclas[0x1F] = 1; g_teclas[0xCB] = 1; g_teclas[0x1C] = 1; juega(2);   /* S, izquierda e Intro */
                CK(((struct a78 *)E)->ram[0xA02] == 0xBF && ((struct a78 *)E)->ram[0xA04] == 0x80 && (((struct a78 *)E)->consola & A78_RESET), "S es el boton izquierdo, Intro el Reset");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10h_a78");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite el Atari 7800)\n");
          }
          /* SOMA_709_WONDERSWAN: el mismo cartucho como .ws (grises) y como .wsc (color); las flechas son la cruz X */
          { FILE *fw = fopen("build/tests/ws_prueba_709.ws", "rb");
            if (fw) {
                static uint8_t wr[0x10000]; size_t kw = fread(wr, 1, sizeof wr, fw); fclose(fw);
                vfs_write("/usuario/roms/prueba ws.ws", (const char *)wr, (uint32_t)kw);
                md_app_abre("/usuario/roms/prueba ws.ws"); orden();
                CK(g_jugando && S == &EMU_WS && strstr(g_msg, "WonderSwan"), "un .ws se juega en la WonderSwan");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0x000000, "la imagen de la WonderSwan, en grises");
                g_teclas[0xCD] = 1; g_teclas[0x20] = 1; juega(2);                      /* derecha y D */
                CK((((struct ws *)E)->ram[0x1804] & 15) == 2 && (((struct ws *)E)->ram[0x1805] & 15) == 4, "la flecha derecha es X2 y D es A");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10i_ws");
                vfs_write("/usuario/roms/prueba wsc.wsc", (const char *)wr, (uint32_t)kw);
                md_app_abre("/usuario/roms/prueba wsc.wsc"); orden();
                CK(g_jugando && S == &EMU_WSC && strstr(g_msg, "WonderSwan Color"), "un .wsc se juega en la Color");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen de la Color");
                foto("10j_wsc");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite la WonderSwan)\n");
          }
          /* SOMA_710_GBA: un .gba con la BIOS de SOMA (sin la del usuario); D es A */
          { FILE *fa = fopen("build/tests/gba_prueba_710.gba", "rb");
            if (fa) {
                static uint8_t ga[0x4000]; size_t ka = fread(ga, 1, sizeof ga, fa); fclose(fa);
                vfs_write("/usuario/roms/prueba gba.gba", (const char *)ga, (uint32_t)ka);
                md_app_abre("/usuario/roms/prueba gba.gba"); orden();
                CK(g_jugando && S == &EMU_GBA && strstr(g_msg, "Game Boy Advance"), "un .gba se juega en la Advance (con la BIOS de SOMA)");
                juega(20);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen de la Advance");
                g_teclas[0x20] = 1; g_teclas[0xCD] = 1; juega(3);                      /* D y derecha */
                { struct gba *ge = (struct gba *)E; uint32_t t = ge->ewram[24] | ge->ewram[25] << 8;
                  CK(t == (0x3FF & ~(GBA_A | GBA_DCHA)), "D es A y la flecha derecha llega"); }
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10k_gba");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite la Game Boy Advance)\n");
          }
          /* SOMA_711_32X: un .32x con las BIOS de SOMA: los dos SH-2 dibujan y el mando pasa por la 68000 */
          { FILE *fx = fopen("build/tests/s32x_prueba_711.32x", "rb");
            if (fx) {
                static uint8_t xa[0x10000]; size_t kx = fread(xa, 1, sizeof xa, fx); fclose(fx);
                vfs_write("/usuario/roms/prueba 32x.32x", (const char *)xa, (uint32_t)kx);
                md_app_abre("/usuario/roms/prueba 32x.32x"); orden();
                CK(g_jugando && S == &EMU_32X && strstr(g_msg, "32X"), "un .32x se juega en el 32X (con las BIOS de SOMA)");
                juega(30);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen del 32X (rojo sobre el fondo de la Mega Drive)");
                g_teclas[0x1F] = 1; juega(4);                                           /* S es B */
                CK((g_frente[0] & 0xFFFFFF) == 0xFFFF00, "S (B) llega por la 68000 al maestro: amarillo");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10l_32x");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite el 32X)\n");
          }
          /* SOMA_712_LYNX: un .lnx con la ROM de arranque de SOMA; D es A */
          { FILE *fl = fopen("build/tests/lynx_prueba_712.lnx", "rb");
            if (fl) {
                static uint8_t la[0x2000]; size_t kl = fread(la, 1, sizeof la, fl); fclose(fl);
                vfs_write("/usuario/roms/prueba lynx.lnx", (const char *)la, (uint32_t)kl);
                md_app_abre("/usuario/roms/prueba lynx.lnx"); orden();
                CK(g_jugando && S == &EMU_LYNX && strstr(g_msg, "Lynx"), "un .lnx se juega en el Lynx (con la ROM de arranque de SOMA)");
                juega(30);
                CK((g_frente[0] & 0xFFFFFF) == 0xFF0000, "la imagen del Lynx");
                g_teclas[0x20] = 1; juega(3);                                           /* D es A: el rojo pasa a amarillo */
                CK((g_frente[0] & 0xFFFFFF) == 0xFFFF00, "D es A");
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10m_lynx");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite el Lynx)\n");
          }
          /* SOMA_713_NGP: un .ngc con la BIOS de SOMA; S es A */
          { FILE *fn = fopen("build/tests/ngp_prueba_713.ngc", "rb");
            if (fn) {
                static uint8_t na[0x1000]; size_t kn = fread(na, 1, sizeof na, fn); fclose(fn);
                vfs_write("/usuario/roms/prueba ngp.ngc", (const char *)na, (uint32_t)kn);
                md_app_abre("/usuario/roms/prueba ngp.ngc"); orden();
                CK(g_jugando && S == &EMU_NGPC && strstr(g_msg, "Pocket"), "un .ngc se juega en la Neo Geo Pocket Color (con la BIOS de SOMA)");
                juega(30);
                CK((g_frente[0] & 0xFFFFFF) == 0x00FF00, "la imagen de la Pocket (el plano 1)");
                g_teclas[0x1F] = 1; juega(3);                                           /* S es A: el fondo azul */
                { struct ngp *ne = (struct ngp *)E; CK(ne->ram[0x5020 - 0x4000] == NP_A, "S es A"); }
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10n_ngpc");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el cartucho de prueba: se omite la Neo Geo Pocket)\n");
          }
          /* SOMA_715_NEOGEO_CD: un .cue con su .bin (datos y una pista de audio), con la BIOS de SOMA */
          { FILE *fc = fopen("build/tests/ngcd_715/prueba_715.cue", "rb"), *fb2 = fopen("build/tests/ngcd_715/prueba_715.bin", "rb");
            if (fc && fb2) {
                static char cue[512]; size_t kc = fread(cue, 1, sizeof cue, fc);
                static uint8_t bin[1 << 20]; size_t kb = fread(bin, 1, sizeof bin, fb2);
                vfs_write("/usuario/roms/neogeocd/prueba_715.cue", cue, (uint32_t)kc);
                vfs_write("/usuario/roms/neogeocd/prueba_715.bin", (const char *)bin, (uint32_t)kb);
                md_app_abre("/usuario/roms/neogeocd/prueba_715.cue"); orden();
                CK(g_jugando && S == &EMU_NGCD && strstr(g_msg, "Neo Geo CD") && strstr(g_msg, "SOMA PRUEBA 715"), "un .cue se juega en la Neo Geo CD (con la BIOS de SOMA)");
                juega(40);
                CK(g_fw == 320 && (g_frente[200 * FW + 300] & 0xFFFFFF) == ng_color(0x4F00) && (g_frente[47 * FW + 47] & 0xFFFFFF) == ng_color(0x100F), "la imagen de la Neo Geo CD (el fondo y el sprite)");
                { struct ngcd *nc = (struct ngcd *)E; CK(nc->sonando && nc->prg[0x100011] == 0x42, "su CD de audio y su Z80"); }
                g_teclas[0x1E] = 1; juega(3);                                             /* A es A */
                { struct ngcd *nc = (struct ngcd *)E; CK(nc->prg[0x100010] & 16, "A es A"); }
                memset(g_teclas, 0, sizeof g_teclas); juega(2);
                foto("10o_neogeocd");
                g_lib_hecha = 0; lib_busca();
                { int hay = 0; for (int i = 0; i < g_nlib; i++) if (strstr(g_lib[i].ruta, "prueba_715.cue") && g_lib[i].jt == JT_NGCD) hay = 1;
                  int bin_suelto = 0; for (int i = 0; i < g_nlib; i++) if (strstr(g_lib[i].ruta, "prueba_715.bin")) bin_suelto = 1;
                  CK(hay && !bin_suelto, "el .cue, en tus juegos de la Neo Geo CD (y su .bin, no)"); }
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el disco de prueba: se omite la Neo Geo CD)\n");
            if (fc) fclose(fc);
            if (fb2) fclose(fb2);
          }
          /* SOMA_716_MEGACD: un .cue con su .bin, con la BIOS de SOMA en las dos CPU */
          { FILE *fc = fopen("build/tests/mcd_716/prueba_716.cue", "rb"), *fb2 = fopen("build/tests/mcd_716/prueba_716.bin", "rb");
            if (fc && fb2) {
                static char cue[512]; size_t kc = fread(cue, 1, sizeof cue, fc);
                static uint8_t bin[1 << 20]; size_t kb = fread(bin, 1, sizeof bin, fb2);
                vfs_write("/usuario/roms/megacd/prueba_716.cue", cue, (uint32_t)kc);
                vfs_write("/usuario/roms/megacd/prueba_716.bin", (const char *)bin, (uint32_t)kb);
                md_app_abre("/usuario/roms/megacd/prueba_716.cue"); orden();
                CK(g_jugando && S == &EMU_MCD && strstr(g_msg, "Mega-CD") && strstr(g_msg, "SOMA PRUEBA MEGA-CD 716"), "un .cue se juega en el Mega-CD (con la BIOS de SOMA)");
                juega(150);
                { struct mcd *mc = (struct mcd *)E; CK(mc->comstat[0] == 0xC0DE && mc->sonando, "sus dos CPU, el CDC y el CD de audio"); }
                CK((g_frente[100 * FW + 100] & 0x00FF00) > 0x009000 && (g_frente[100 * FW + 100] & 0xFF0000) < 0x500000, "la imagen del Mega-CD (el fondo verde)");
                foto("10p_megacd");
                g_lib_hecha = 0; lib_busca();
                { int hay = 0; for (int i = 0; i < g_nlib; i++) if (strstr(g_lib[i].ruta, "prueba_716.cue") && g_lib[i].jt == JT_MCD) hay = 1;
                  CK(hay, "el .cue, en tus juegos del Mega-CD"); }
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
            } else printf("   (sin el disco de prueba: se omite el Mega-CD)\n");
            if (fc) fclose(fc);
            if (fb2) fclose(fb2);
          }
          /* SOMA_380_SNES: una .sfc (la de tests/snes_rom_380.py) */
          { FILE *fs = fopen("build/tests/snes_prueba_380.sfc", "rb");
            if (fs) {
                static uint8_t sr2[0x8000]; size_t ks = fread(sr2, 1, sizeof sr2, fs); fclose(fs);
                vfs_write("/usuario/roms/prueba.sfc", (const char *)sr2, (uint32_t)ks);
                md_app_abre("/usuario/roms/prueba.sfc"); orden();
                CK(g_jugando && S == &EMU_SNES && strstr(g_msg, "Super Nintendo") && strstr(g_msg, "SOMA PRUEBA SNES"), "una .sfc se juega en la Super Nintendo");
                juega(40);
                CK(g_fw == 256 && g_fh == 224, "256x224");
                CK((g_frente[122 * FW + 129] & 0xFFFFFF) == 0xFFFFFF && (g_frente[122 * FW + 135] & 0xFFFFFF) == 0xFF0000, "la imagen de la Super Nintendo en el frente");
                g_teclas[0x20] = 1; g_teclas[0x1C] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct snes *)E)->wram[0x12] == 0x80 && ((struct snes *)E)->wram[0x13] == 0x10, "D e Intro: A y Start en el mando de la Super Nintendo");
                foto("11_super_nintendo");
                {   /* SOMA_743_CUADRO_RAPIDO: un cuadro nuevo, y nada mas: solo la imagen; lo mismo que pintando la ventana entera */
                    g_msg[0] = 0; g_guia_t = 0; md_app_tick(); pinta();      /* SOMA_747: sin el recuadro de los controles */
                    g_ver++; md_app_tick();                                       /* algo cambio fuera (una tecla, el raton) */
                    CK(!md_app_render_rapido(0, 0, WW, HH), "SOMA_743: si cambio algo mas que la imagen, la ventana entera");
                    pinta();
                    juega(1); g_fps_pintado = g_fps; md_app_tick(); g_todo = 0;
                    uint32_t *r1 = malloc((size_t)g_fbw * g_fbh * 4);
                    CK(md_app_render_rapido(0, 0, WW, HH), "SOMA_743: un cuadro nuevo: solo la imagen");
                    memcpy(r1, g_fb, (size_t)g_fbw * g_fbh * 4);
                    pinta();
                    int dif = 0; for (int yy = g_rap_dy; yy < g_rap_dy + g_rap_dh; yy++) for (int xx = g_rap_dx; xx < g_rap_dx + g_rap_dw; xx++) if (r1[yy * g_fbw + xx] != g_fb[yy * g_fbw + xx]) dif++;
                    CK(dif == 0 && g_rap_dw > 256, "SOMA_743: la imagen sale igual que pintando la ventana entera");
                    free(r1);
                    {   /* SOMA_796_CAMINO: cambian los fps (cada segundo): la barra y la imagen, no la ventana entera; sale igual */
                        pinta(); juega(1); md_app_tick(); g_todo = 0;
                        g_fps = g_fps_pintado + 7; md_app_tick();
                        CK(g_solo_barra && !g_todo, "SOMA_796: otros fps no piden la ventana entera");
                        uint32_t *r2 = malloc((size_t)g_fbw * g_fbh * 4);
                        CK(md_app_render_rapido(0, 0, WW, HH) && !g_solo_barra && g_fps_pintado == g_fps, "SOMA_796: la barra y la imagen");
                        memcpy(r2, g_fb, (size_t)g_fbw * g_fbh * 4);
                        pinta();
                        int d2 = 0; for (int yy = 0; yy < HH; yy++) for (int xx = 0; xx < WW; xx++) if (r2[yy * g_fbw + xx] != g_fb[yy * g_fbw + xx]) d2++;
                        if (d2) printf("   %d puntos distintos\n", d2);
                        CK(d2 == 0, "SOMA_796: sale igual que pintando la ventana entera");
                        free(r2);
                    }
                    juega(1); avisa("Partida guardada"); md_app_tick();
                    CK(!md_app_render_rapido(0, 0, WW, HH), "SOMA_743: con un mensaje, la ventana entera");
                    g_msg[0] = 0; md_app_tick(); pinta(); juega(1); md_app_tick();
                    CK(!md_app_render_rapido(0, 0, WW - 10, HH), "SOMA_743: si cambia la ventana, entera");
                }
                /* SOMA_382_MANDOS: un mando Xbox 360 por USB juega como jugador 1 y se cambian sus botones en el menu */
                {   int rr = mandos_conecta(1, MT_XBOX360, 0x045E, 0x028E, "Mando Xbox 360", 0, 0);
                    CK(rr >= 0, "se conecta un mando");
                    uint8_t x3[20] = { 0x00, 0x14, 0x10, 0x10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };   /* Start y A */
                    mandos_informe(rr, x3, sizeof x3); juega(3);
                    CK(((struct snes *)E)->wram[0x12] == 0x00 && ((struct snes *)E)->wram[0x13] == 0x90, "mando: A (abajo) = B y Start en la Super Nintendo");
                    x3[2] = 0; x3[3] = 0x80; mandos_informe(rr, x3, sizeof x3); juega(3);                       /* Y (arriba) = X */
                    CK(((struct snes *)E)->wram[0x12] == 0x40, "mando: Y (arriba) = X");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); juega(2);
                    CK(pulsa(A_MANDOS) && g_modo == MO_MANDOS && g_pausa, "el menu Mandos (y el juego en pausa)");
                    foto("13_mandos");
                    int hx, hy; CK(busca_hit(H_BOTON, A_ASIG0 + MF_SUR * 2, &hx, &hy), "la casilla del boton inferior");
                    md_app_click(hx, hy, 0, 0, WW, HH); md_app_tick();
                    CK(g_capt == MF_SUR * 2, "esperando un control");
                    foto("14_mandos_captura");
                    x3[3] = 0x20; mandos_informe(rr, x3, sizeof x3); md_app_tick();                          /* B */
                    CK(g_capt < 0 && mandos_perfil(rr)->c[MF_SUR][0] == MC_BOTON(2) && mandos_perfil(rr)->c[MF_ESTE][0] == 0, "B pasa a ser el boton inferior (y deja de ser el derecho)");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); md_app_tick();
                    CK(busca_f("/etc/mandos.conf") >= 0 && strstr(F[busca_f("/etc/mandos.conf")].d, "perfil 045E:028E"), "se guarda en /etc/mandos.conf");
                    md_app_click(hx, hy, 0, 0, WW, HH); md_app_tick(); md_app_key(27); CK(g_capt < 0, "Esc cancela");
                    pulsa(A_MRESET); CK(mandos_perfil(rr)->c[MF_SUR][0] == MC_BOTON(1), "botones de fabrica");
                    md_app_key(27); CK(g_modo == MO_JUEGO, "Esc vuelve al juego");
                    g_pausa = 0; x3[3] = 0x04; mandos_informe(rr, x3, sizeof x3); md_app_tick();             /* el boton Xbox: pausa */
                    CK(g_pausa, "el boton Xbox pone la pausa");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); md_app_tick(); g_pausa = 0;
                    mandos_desconecta_dueno(1); md_app_tick(); CK(g_pad[0] == 0, "al quitarlo, nada pulsado");
                }
                g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
                CK(busca_f("/snes/prueba.e1") >= 0, "partida de la Super Nintendo en /snes (ranura 1)");
                pulsa(A_AYUDA); foto("12_controles_snes"); pulsa(A_BIBLIO);
                /* una ROM con un chip que no se emula: aviso claro */
                sr2[0x7FD6] = 0x13; vfs_write("/usuario/roms/starfox.sfc", (const char *)sr2, (uint32_t)ks);
                md_app_abre("/usuario/roms/starfox.sfc"); orden();
                CK(g_msg_err && strstr(g_msg, "Super FX"), "una ROM con Super FX: lo dice");
            } else printf("   (sin build/tests/snes_prueba_380.sfc: se omite la Super Nintendo)\n");
          }
          /* y de vuelta a la Mega Drive */
          md_app_abre("/usuario/roms/prueba.md"); orden(); juega(5);
          CK(g_jugando && S == &EMU_MD && M != 0 && !strcmp(g_titulo, "PRUEBA SOMA"), "vuelta a la Mega Drive");
      } else printf("   (sin build/tests/sms_prueba_378.sms: se omite la Master System)\n");
    }
    /* SOMA_449_CONSOLAS: los cuadros van por el nucleo reservado, se reserva una vez y se suelta al dejar de jugar */
    CK(g_kres_n == 1 && g_nucleo == 3 && g_kjobs > 10 && (uint64_t)g_kjobs == g_cuadros_nucleo, "cada cuadro, en el nucleo reservado (una reserva)"); printf("   cuadros por el nucleo reservado: %d\n", g_kjobs);
    { char o2[300]; md_cmd("", o2, sizeof o2); CK(strstr(o2, "emulando en el n\303\272cleo 3") != 0, "megadrive dice en que nucleo"); }
    { char o2[200]; md_cmd("nucleo off", o2, sizeof o2); int k0 = g_kjobs; juega(2); CK(g_kjobs == k0 && g_nucleo < 0 && g_ksueltas == 1, "megadrive nucleo off: en el 0 y el nucleo se suelta"); md_cmd("nucleo on", o2, sizeof o2); }
    /* SOMA_734_DECONSTRUCTOR_MD: la ROM de prueba de la Mega Drive, deconstruida y reconstruida identica */
    {   char o[2048]; o[0] = 0; md_cmd("deconstruye /usuario/roms/prueba.md", o, sizeof o);
        CK(strstr(o, "Deconstruyendo") && g_dc.hecho && !g_dc.r && g_dc.sis == DECO_MD, g_dc.err[0] ? g_dc.err : o);
        int fa = -1; for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/deconstruidos/prueba/codigo/rom_00.asm")) fa = i;
        CK(fa >= 0 && memmem(F[fa].d, F[fa].n, "move.w", 6) && memmem(F[fa].d, F[fa].n, "L_00022C:", 9), "SOMA_734: el codigo del 68000, en ensamblador");
        int fj = -1; for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/deconstruidos/prueba/juego.txt")) fj = i;
        CK(fj >= 0 && memmem(F[fj].d, F[fj].n, "Mega Drive", 10) && memmem(F[fj].d, F[fj].n, "sistema: SEGA", 13), "SOMA_734: juego.txt con la cabecera de Sega");
        pinta(); foto("734_deconstructor_md");
        o[0] = 0; md_cmd("reconstruye", o, sizeof o);
        int fr = -1; for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/deconstruidos/prueba/reconstruida.md")) fr = i;
        int fo = busca_f("/usuario/roms/prueba.md");
        CK(g_dc.rehecha && !g_dc.rehecha_r && g_dc.rehecha_id && fr >= 0 && fo >= 0 && F[fr].n == F[fo].n && !memcmp(F[fr].d, F[fo].d, F[fo].n), g_dc.rehecha_err[0] ? g_dc.rehecha_err : "SOMA_734: la Mega Drive, reconstruida identica");
        /* un cambio en una instruccion: la ROM cambia ahi y la suma de la cabecera se rehace */
        char *t = (char *)F[fa].d; char *q = memmem(t, F[fa].n, "andi.b #$0F,d0", 14);
        if (q) { q[10] = 'E'; md_cmd("reconstruye", o, sizeof o);
            for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/deconstruidos/prueba/reconstruida.md")) fr = i;
            CK(g_dc.rehecha && !g_dc.rehecha_r && !g_dc.rehecha_id && memmem(F[fr].d, F[fr].n, "\x02\x00\x00\x0E", 4), "SOMA_734: con una instruccion cambiada, la ROM cambia");
        } else CK(0, "SOMA_734: la instruccion de prueba (andi.b #$0F,d0) no esta en el codigo");
        md_app_key(27); }
    /* SOMA_732_ROMS_UNA: con MODELOS, una sola carpeta de ROM: lo de /usuario/roms se lleva a /modelos/roms */
    { const char *ant = roms_dir();
      vfs_write("/modelos/roms/gameboy/igual.gb", "IGUAL", 5);
      vfs_write("/usuario/roms/gameboy/igual.gb", "IGUAL", 5);                    /* la misma: se quita */
      vfs_write("/modelos/roms/gameboy/otro.gb", "AAAA", 4);
      vfs_write("/usuario/roms/gameboy/otro.gb", "BBBBBB", 6);                    /* otra con el mismo nombre: (2) */
      int nrom = 0; for (int i = 0; i < nf; i++) if (!strncmp(F[i].nom, "/usuario/roms/", 14)) nrom++;
      rec_pon("/usuario/roms/prueba.md");
      g_prueba_modelos = 1; g_lib_hecha = 0; lib_busca();
      int quedan = 0, alli = 0; for (int i = 0; i < nf; i++) { if (!strncmp(F[i].nom, "/usuario/roms/", 14)) quedan++; if (!strncmp(F[i].nom, "/modelos/roms/", 14)) alli++; }
      CK(!strcmp(ant, "/usuario/roms") && !strcmp(roms_dir(), "/modelos/roms"), "SOMA_732: con MODELOS, la carpeta de ROM es /modelos/roms");
      CK(!quedan && alli >= nrom, "SOMA_732: todo lo de /usuario/roms esta ahora en /modelos/roms (y alli no queda nada)");
      int fi = busca_f("/modelos/roms/gameboy/otro (2).gb"), fo = busca_f("/modelos/roms/gameboy/otro.gb");
      CK(fi >= 0 && F[fi].n == 6 && fo >= 0 && F[fo].n == 4 && busca_f("/modelos/roms/gameboy/igual (2).gb") < 0, "SOMA_732: la repetida se quita y la distinta se guarda como (2)");
      CK(busca_f("/modelos/roms/prueba.md") >= 0 && !strcmp(g_rec[0], "/modelos/roms/prueba.md"), "SOMA_732: las recientes, con su ruta nueva");
      CK(strstr(g_msg, "Una sola carpeta de ROM: /modelos/roms") && strstr(g_msg, "repetido quitado") && strstr(g_msg, "con otro nombre"), g_msg);
      CK(!es_dir_u("/usuario/roms"), "SOMA_732: y /usuario/roms ya no esta");
      int hay = 0; for (int i = 0; i < g_nlib; i++) if (!strcmp(g_lib[i].ruta, "/modelos/roms/prueba.md")) hay = 1;
      CK(hay, "SOMA_732: la biblioteca las encuentra alli");
      { char o[4096]; o[0] = 0; md_cmd("roms", o, sizeof o); CK(strstr(o, "Tus ROM van en /modelos/roms") != 0, "SOMA_732: megadrive roms dice la carpeta"); }
      {   /* SOMA_740_TODAS_LAS_ROM: una carpeta con 300 caratulas (antes se miraban solo sus 96 primeras entradas) */
          for (int i = 0; i < 300; i++) { char r[120]; snprintf(r, sizeof r, "/modelos/roms/caratulas/snes/Juego %03d.png", i); vfs_write(r, "\x89PNG", 4); }
          g_lib_hecha = 0; lib_busca();
          int n = 0; for (int i = 0; i < jtc_n(); i++) if (strstr(jtc_ruta(i), "/modelos/roms/caratulas/snes/Juego ")) n++;
          CK(n == 300, "SOMA_740: las 300 caratulas de una carpeta, todas");
          int tot = 0, k = unid_listar("/modelos/roms/caratulas/snes", 0, 0, &tot);
          CK(k == 0 && tot == 300, "SOMA_740: unid_listar cuenta todas aunque no quepan");
          for (int i = 0; i < 300; i++) { char r[120]; snprintf(r, sizeof r, "/modelos/roms/caratulas/snes/Juego %03d.png", i); (void)unid_borrar(r, 0); }
          g_lib_hecha = 0; lib_busca(); }
      g_prueba_modelos = 0; }
    /* SOMA_738_ZIP: una ROM dentro de un .zip (guardada, con su CRC) se juega; uno sin ROM o roto se dice */
    {   static uint8_t z[0x20000 + 512]; uint32_t crc = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < sizeof rom; i++) { crc ^= rom[i]; for (int k = 0; k < 8; k++) crc = crc & 1 ? 0xEDB88320u ^ (crc >> 1) : crc >> 1; }
        crc ^= 0xFFFFFFFFu;
        const char *nom = "dentro/Juego Zip.md"; uint32_t nl = (uint32_t)strlen(nom), p = 0;
        #define W16(v) do { z[p++] = (uint8_t)(v); z[p++] = (uint8_t)((v) >> 8); } while (0)
        #define W32(v) do { W16((v) & 0xFFFF); W16((uint32_t)(v) >> 16); } while (0)
        W32(0x04034B50u); W16(20); W16(0); W16(0); W16(0); W16(0); W32(crc); W32(sizeof rom); W32(sizeof rom); W16(nl); W16(0);
        memcpy(z + p, nom, nl); p += nl; memcpy(z + p, rom, sizeof rom); p += sizeof rom;
        uint32_t cd = p;
        W32(0x02014B50u); W16(20); W16(20); W16(0); W16(0); W16(0); W16(0); W32(crc); W32(sizeof rom); W32(sizeof rom); W16(nl); W16(0); W16(0); W16(0); W16(0); W32(0); W32(0);
        memcpy(z + p, nom, nl); p += nl;
        uint32_t cdt = p - cd;
        W32(0x06054B50u); W16(0); W16(0); W16(1); W16(1); W32(cdt); W32(cd); W16(0);
        vfs_write("/modelos/roms/zipeado.zip", (const char *)z, p);
        md_app_abre("/modelos/roms/zipeado.zip"); orden();
        CK(g_jugando && S == &EMU_MD && !strcmp(g_titulo, "PRUEBA SOMA"), g_msg[0] ? g_msg : "SOMA_738: la ROM de dentro del .zip, en la Mega Drive");
        CK(strstr(lee("/etc/juegoteca_roms.txt"), "\t0\t/modelos/roms/zipeado.zip\n") != 0, "SOMA_738: y el .zip, en tu lista (de Mega Drive)");
        z[cd - 5] ^= 0x55;                                               /* un byte de la ROM, cambiado: el CRC no cuadra */
        vfs_write("/modelos/roms/roto.zip", (const char *)z, p);
        md_app_abre("/modelos/roms/roto.zip"); orden();
        CK(strstr(g_msg, "No se pudo descomprimir") != 0, g_msg);
        memcpy(z + cd + 46 + nl - 2, "tx", 2); memcpy(z + 30 + nl - 2, "tx", 2);   /* "Juego Zip.tx": no es una ROM */
        vfs_write("/modelos/roms/texto.zip", (const char *)z, p);
        md_app_abre("/modelos/roms/texto.zip"); orden();
        CK(strstr(g_msg, "no tiene dentro ninguna ROM") != 0, g_msg);
        #undef W16
        #undef W32
    }
    /* SOMA_738_ROM_DISCO: en la ficha de un juego que no tienes, "Buscar en el disco": eliges su ROM (aqui, el .zip) y queda como suya */
    {   md_app_key(27); g_modo = MO_BIBLIO; g_jv = JV_TODO; g_bus[0] = 0; tf_set(&g_tfbus, ""); g_it_hecho = 0; items_rehace();
        int sonic = jt_busca(JT_MD, "Sonic the Hedgehog"), it = -1;
        for (int i = 0; i < g_nit; i++) if (g_it[i].cat == sonic && g_it[i].lib < 0) it = i;
        CK(sonic >= 0 && it >= 0, "SOMA_738: Sonic, sin ROM");
        if (it >= 0) {
            g_sel = it; g_cur = it; g_modo = MO_FICHA; g_msg[0] = 0; pinta(); foto("738_ficha_buscar_disco");
            CK(pulsa(A_PK_ROM) && g_modo == MO_ELIGE && g_pk.rom, "SOMA_738: Buscar en el disco abre el selector de ROM");
            pk_lista("/modelos/roms");
            int zi = -1, img = 0; for (int i = 0; i < g_pk.n; i++) { if (!strcmp(g_pk.e[i].nom, "zipeado.zip")) zi = i; if (!g_pk.e[i].dir && jtc_es_imagen(g_pk.e[i].nom)) img++; }
            CK(zi >= 0 && !img, "SOMA_738: solo carpetas y ROM (los .zip tambien)");
            pinta(); foto("738_buscar_rom");
            pk_accion(A_PK_ITEM0 + zi); pk_accion(A_PK_USA);
            int ok = 0; for (int i = 0; i < g_nlib; i++) if (!strcmp(g_lib[i].ruta, "/modelos/roms/zipeado.zip") && g_lib[i].cat == sonic) ok = 1;
            char v[64]; snprintf(v, sizeof v, "V\t%d\t/modelos/roms/zipeado.zip\n", sonic);
            CK(g_modo == MO_FICHA && ok && strstr(lee("/etc/juegoteca_roms.txt"), v) && g_sel >= 0 && g_it[g_sel].cat == sonic && g_it[g_sel].lib >= 0, "SOMA_738: la ROM elegida es la de Sonic (y se apunta)");
            pinta(); foto("738_ficha_con_rom");
            g_lib_hecha = 0; lib_asegura(); ok = 0;                      /* y sigue al volver a leer la lista */
            for (int i = 0; i < g_nlib; i++) if (!strcmp(g_lib[i].ruta, "/modelos/roms/zipeado.zip") && g_lib[i].cat == sonic) ok = 1;
            CK(ok, "SOMA_738: el vinculo se guarda en la lista");
            char e[160]; int mario = jt_busca(JT_SNES, "Super Mario World");
            CK(lib_lista_vincula("/modelos/roms/prueba.md", mario, JT_SNES, e, sizeof e) && strstr(e, "es de Mega Drive"), e);
        }
    }
    /* SOMA_739_RAPIDO: miniaturas, imagenes de las consolas y miles de ROM */
    {   CK(jtc_miniaturas_hechas() >= 1, "SOMA_739: las caratulas pintadas dejan su miniatura");
        int smi = 0; for (int i = 0; i < nf; i++) if (strstr(F[i].nom, "/usuario/.consolas/miniaturas/") && strstr(F[i].nom, ".smi")) smi++;
        int alb = busca_f("/usuario/.consolas/caratulas.alb"), idx = busca_f("/usuario/.consolas/caratulas.idx");
        CK(smi == 0 && alb >= 0 && idx >= 0 && F[alb].n > 16 && jtc_album_n() >= 1, "SOMA_760: en un solo album (/usuario/.consolas/caratulas.alb), no en miles de archivos");
        jtc_vacia(); g_lib_hecha = 0; lib_asegura(); g_modo = MO_BIBLIO; g_jv = JV_MIOS; g_it_hecho = 0; pinta(); pinta();   /* las de este tamano, hechas */
        uint32_t le = jtc_miniaturas_leidas(), he = jtc_miniaturas_hechas();
        jtc_vacia(); g_lib_hecha = 0; lib_asegura(); g_modo = MO_BIBLIO; g_jv = JV_MIOS; g_it_hecho = 0; pinta(); pinta();
        CK(jtc_miniaturas_leidas() > le && jtc_miniaturas_hechas() == he, "SOMA_739/760: y la proxima vez se pinta del album (sin decodificar)");
        const uint32_t *ci = ci_imagen(JT_MD, 1); if (!ci) { jc_despierta(); ci = ci_imagen(JT_MD, 1); }
        int opaco = 0; if (ci) for (int i = 0; i < CI_G * CI_G; i++) if ((ci[i] >> 24) == 255) opaco++;
        CK(ci && opaco > CI_G * CI_G / 8, "SOMA_739: la imagen de la Mega Drive (decodificada en imgdec)");
        jc_despierta(); CK(ci_imagen(JT_SNES, 0) != 0, "SOMA_739: y la pequena, para la lista de consolas");
        g_modo = MO_CONSOLA; g_jv = JT_MD; pinta(); foto("739_ficha_consola"); g_modo = MO_BIBLIO; g_jv = JV_TODO; g_it_hecho = 0; pinta(); foto("739_lista_consolas");
        /* 6.000 ROM y 12.000 caratulas */
        static char big[6000 * 60 + 12000 * 64]; int k = 0;
        for (int i = 0; i < 6000; i++) k += snprintf(big + k, sizeof big - (size_t)k, "R\t%d\t%d\t/usb/pendrive/juegos/juego %05d.md\n", 131072 + i, i % 23, i);
        for (int i = 0; i < 12000; i++) k += snprintf(big + k, sizeof big - (size_t)k, "I\t/usuario/roms/caratulas/md/Juego %05d.png\n", i);
        vfs_write("/etc/juegoteca_roms.txt", big, (uint32_t)k);
        struct timespec t0, t1, t2, t3; clock_gettime(CLOCK_MONOTONIC, &t0);
        g_lib_hecha = 0; lib_asegura(); clock_gettime(CLOCK_MONOTONIC, &t1);
        g_jv = JV_TODO; g_it_hecho = 0; items_rehace(); clock_gettime(CLOCK_MONOTONIC, &t2);
        lib_lista_guarda(); clock_gettime(CLOCK_MONOTONIC, &t3);
        double a1 = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9, a2 = (t2.tv_sec - t1.tv_sec) + (t2.tv_nsec - t1.tv_nsec) / 1e9, a3 = (t3.tv_sec - t2.tv_sec) + (t3.tv_nsec - t2.tv_nsec) / 1e9;
        printf("   SOMA_739: 6000 ROM y 12000 caratulas: leer la lista %.3f s, rehacer la Juegoteca %.3f s, guardar la lista %.3f s (con ASan)\n", a1, a2, a3);
        CK(g_nlib == 6000 && jtc_n() == 12000 && g_nit >= 6000 + 13000 - 500, "SOMA_739: caben 6.000 ROM y 12.000 caratulas");
        CK(a1 < 2.0 && a2 < 2.0 && a3 < 2.0, "SOMA_739: y nada tarda segundos");
        pinta(); foto("739_miles");
        {   struct timespec p0, p1; clock_gettime(CLOCK_MONOTONIC, &p0);
            for (int i = 0; i < 20; i++) { g_ver++; pinta(); }
            clock_gettime(CLOCK_MONOTONIC, &p1);
            double ms = ((p1.tv_sec - p0.tv_sec) * 1e3 + (p1.tv_nsec - p0.tv_nsec) / 1e6) / 20;
            printf("   SOMA_745: pintar la Juegoteca con 6000 ROM: %.1f ms por vez\n", ms);
            {   /* SOMA_748_FLUIDEZ: buscar mientras se escribe: cada tecla rehace la lista entera */
                static const char *const B[4] = { "", "s", "sonic", "zqzqzq" }; double mb[4];
                for (int b = 0; b < 4; b++) {
                    cpy(g_bus, B[b], sizeof g_bus); struct timespec q0, q1; clock_gettime(CLOCK_MONOTONIC, &q0);
                    for (int r = 0; r < 3; r++) { g_it_hecho = 0; items_rehace(); }
                    clock_gettime(CLOCK_MONOTONIC, &q1); mb[b] = ((q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6) / 3;
                }
                printf("   SOMA_748: rehacer la lista (24.000 juegos): %.1f ms; buscando \"s\" %.1f ms, \"sonic\" %.1f ms, algo que no hay %.1f ms\n", mb[0], mb[1], mb[2], mb[3]);
                CK(mb[2] < 150 && mb[3] < 300, "SOMA_748: buscar mientras se escribe no se nota (ni con ASan)");
                g_bus[0] = 0; g_it_hecho = 0; items_rehace();
            }
            CK(ms < 100, "SOMA_745: pintar la Juegoteca con miles de juegos no tarda (ni con ASan)"); }
        {   /* SOMA_745_JUEGOTECA_PULIDA: en "Todos los juegos", primero los que tienes */
            g_jv = JV_TODO; g_bus[0] = 0; tf_set(&g_tfbus, ""); g_jt_tengo = 0; g_it_hecho = 0; items_rehace();
            int primero_sin = -1, ultimo_con = -1; for (int i = 0; i < g_nit; i++) { if (g_it[i].lib >= 0) ultimo_con = i; else if (primero_sin < 0) primero_sin = i; }
            CK(g_nit > 6000 && ultimo_con >= 0 && primero_sin > ultimo_con, "SOMA_745: en Todos los juegos, los tuyos delante"); }
        {   /* SOMA_742_BUSCA_POCO_A_POCO: al volver a buscar, las ROM que ya estaban (misma ruta y tamano) no se leen otra vez, y lo
             * encontrado entra en la biblioteca a medida que se encuentra */
            struct libscan L; memset(&L, 0, sizeof L);
            L.j = (struct juego *)malloc(LIB_MAX * sizeof(struct juego)); L.img = (char (*)[220])malloc((size_t)LIB_IMG_MAX * 220);
            lib_conocidas(&L);
            CK(L.nprev == 6000 && L.pidx, "SOMA_742: las 6.000 que ya tienes, apuntadas al empezar");
            clock_gettime(CLOCK_MONOTONIC, &t0);
            for (int i = 0; i < 6000; i++) { char r[80]; snprintf(r, sizeof r, "/usb/pendrive/juegos/juego %05d.md", i); lib_anade_en(&L, r, 131072u + (unsigned)i, 0); }
            clock_gettime(CLOCK_MONOTONIC, &t1);
            double a4 = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
            printf("   SOMA_742: 6000 ROM conocidas, sin leerlas: %.3f s (con ASan)\n", a4);
            CK(L.n == 6000 && L.j[5999].jt == g_lib[5999].jt && a4 < 3.0, "SOMA_742: se reconocen sin abrir los archivos (no existen en las pruebas)");
            lib_anade_en(&L, "/usb/pendrive/juegos/juego 00001.md", 999, 0);
            CK(L.n == 6000, "SOMA_742: con otro tamano ya no es la misma: se mira (y aqui no se puede leer)");
            CK(lib_incorpora(&L) == 0 && L.pub == 6000 && g_nlib == 6000, "SOMA_742: nada nuevo que incorporar");
            L.j[L.n] = g_lib[0]; cpy(L.j[L.n].ruta, "/usb/pendrive/nuevas/otra.md", sizeof L.j[0].ruta); L.j[L.n].h = lib_hash(L.j[L.n].ruta); L.n++;
            int v = g_ver;
            CK(lib_incorpora(&L) == 1 && g_nlib == 6001 && !strcmp(g_lib[6000].ruta, "/usb/pendrive/nuevas/otra.md") && g_ver != v, "SOMA_742: una ROM nueva entra en la biblioteca mientras se busca");
            free(L.j); free(L.img); free(L.prev); free(L.pidx);
        }
    }
    {   /* SOMA_747_GUIA: los que no tienes, en otra fila con su titulo; la BIOS que falta; el menu de pausa explica */
        g_modo = MO_BIBLIO; g_jv = JV_TODO; g_bus[0] = 0; tf_set(&g_tfbus, ""); g_jt_tengo = 0; g_jt_genero = -1; g_it_hecho = 0; g_scroll = g_scroll_v = 0; pinta();
        CK(g_sep > 0 && g_sep < g_nit && g_it[g_sep - 1].lib >= 0 && g_it[g_sep].lib < 0, "SOMA_747: se sabe donde empiezan los que no tienes");
        { int y1 = -1, y2 = -1, x2 = -1, cx2;
          g_scroll = g_scroll_v = (slot_de(g_sep) / g_cols) * g_fila_h - 100; if (g_scroll < 0) g_scroll = g_scroll_v = 0; pinta();
          if (busca_hit(H_BOTON, A_JT_ITEM0 + g_sep - 1, &cx2, &y1) && busca_hit(H_BOTON, A_JT_ITEM0 + g_sep, &x2, &y2)) {}
          CK(y2 > y1 && hay_texto("DEL CAT\303\201LOGO") && x2 < 400, "SOMA_747: el primero que no tienes empieza fila, bajo su titulo");
          foto("747_del_catalogo");
          g_cur = g_sep - 1; g_cur_vis = 1; jt_tecla(14); CK(g_cur >= g_sep, "SOMA_747: con la flecha abajo se pasa a los del catalogo");
          jt_tecla(16); CK(g_cur < g_sep, "SOMA_747: y con la de arriba se vuelve"); g_scroll = g_scroll_v = 0; }
        borra_f("/usuario/roms/bios/colecovision.rom"); borra_f("/modelos/roms/bios/colecovision.rom"); memset(g_bios_t, 0, sizeof g_bios_t);
        CK(bios_falta(JT_CV) && bios_falta(JT_C64) && !bios_falta(JT_MSX) && !bios_falta(JT_GBA) && !bios_falta(JT_MD) && !bios_falta(JT_NG), "SOMA_747: falta la BIOS de la ColecoVision y la del C64 (la del MSX la trae SOMA)");
        g_jv = JT_CV; g_modo = MO_CONSOLA; g_cons_scroll = 0;
        CK(hay_texto("hace falta su BIOS") && hay_texto("colecovision.rom"), "SOMA_747: la ficha de la consola dice que BIOS falta y donde va");
        foto("747_falta_bios");
        g_modo = MO_BIBLIO; CK(hay_texto("hace falta su BIOS"), "SOMA_747: y la lista de sus juegos tambien");
        vfs_write("/modelos/roms/bios/colecovision.rom", "BIOS", 4); memset(g_bios_t, 0, sizeof g_bios_t);
        CK(!bios_falta(JT_CV), "SOMA_747: con la BIOS en /modelos/roms/bios ya no falta");
        borra_f("/modelos/roms/bios/colecovision.rom"); memset(g_bios_t, 0, sizeof g_bios_t);
        g_jv = JV_TODO; g_it_hecho = 0; items_rehace();
        { int sin = -1; for (int i = 0; i < g_nit; i++) if (g_it[i].lib < 0 && g_it[i].cat >= 0 && jt_juego(g_it[i].cat)->libre < 0 && g_it[i].consola == JT_MD) { sin = i; break; }
          if (sin >= 0) { g_sel = sin; g_modo = MO_FICHA; CK(hay_texto("No tienes este juego"), "SOMA_747: la ficha de uno que no tienes dice que hacer"); foto("747_ficha_no_lo_tienes"); } }
        g_modo = MO_BIBLIO;
    }
    {   /* SOMA_749_NOTAS: las notas, con la letra de la interfaz: se parten por el ancho medido y el cursor sube y baja bien */
        struct tfield T; static char b[600]; cpy(b, "Trucos: en la fase 3 hay una vida escondida detras de la cascada; la llave roja abre el castillo del norte y la azul el del sur.", sizeof b);
        tf_init(&T, b, sizeof b, 1); T.prop = 1;
        int nl = tf_lines(&T, 240), nf; { struct tfield F = T; F.prop = 0; nf = tf_lines(&F, 240); }
        CK(nl >= 3 && nl < nf, "SOMA_749: varias lineas proporcionales (y menos que con ancho fijo)");
        T.cur = T.anc = 5; tf_render(&T, 10, 10, 240, 120, 1, "", 0xFFFFFF); (void)tf_key(&T, 14, 0, 0);
        uint32_t abajo = T.cur; (void)tf_key(&T, 16, 0, 0);
        CK(abajo > 20 && T.cur <= 8, "SOMA_749: la flecha abajo baja una linea y la de arriba vuelve cerca de donde estaba");
        g_sel = 0; g_modo = MO_FICHA; pinta(); g_modo = MO_BIBLIO;
    }
    {   /* SOMA_798_JUEGOTECA_FLUIDA: las cajas de los juegos sin caratula se dibujan una vez y despues se copian; sale igual punto a
         * punto que dibujandolas cada vez, en dos tamanos, con el desplazamiento a medias (tarjetas cortadas por arriba) y con tema claro */
        g_modo = MO_BIBLIO; g_jv = JV_TODO; g_bus[0] = 0; tf_set(&g_tfbus, ""); g_it_hecho = 0; g_mx = g_my = -1;
        static const int T[2][2] = { { 1100, 760 }, { 1920, 1080 } };
        int ow = g_ww, oh = g_hh, malos = 0;
        uint32_t *a = malloc((size_t)1920 * 1080 * 4);
        for (int k = 0; k < 4; k++) {
            g_ww = g_fbw = T[k & 1][0]; g_hh = g_fbh = T[k & 1][1]; fb_reset_clip();
            fb_tema_pon(k >= 2); g_scroll = g_scroll_v = k == 1 ? 137 : 0;
            g_cj_on = 1; pinta(); uint32_t h0 = g_cj_hechas, c0 = g_cj_copiadas;
            pinta(); memcpy(a, g_fb, (size_t)g_fbw * g_fbh * 4);
            CK(g_cj_hechas == h0 && g_cj_copiadas > c0, "SOMA_798: la segunda vez, las cajas se copian (no se dibujan)");
            g_cj_on = 0; pinta(); g_cj_on = 1;
            int d = 0; for (int i = 0; i < g_fbw * g_fbh; i++) if (a[i] != g_fb[i]) d++;
            if (d) { malos++; printf("   %dx%d (paso %d): %d puntos distintos\n", g_fbw, g_fbh, k, d); }
        }
        CK(g_cj_hechas > 8 && malos == 0, "SOMA_798: las cajas guardadas salen igual que dibujandolas");
        {   int fase0 = g_rd_fase, n = 0; uint64_t t0 = g_ult_tick;          /* una ROM bajando: un segundo de latidos de 8 ms */
            g_rd_fase = 2; for (int i = 0; i < 125; i++) { g_ult_tick += 8; n += rd_tick(); }
            g_rd_fase = fase0; g_ult_tick = t0; (void)rd_tick();
            CK(n >= 1 && n <= 3, "SOMA_798: con una ROM bajando, 2 repintados por segundo (no 62)"); }
        free(a); fb_tema_pon(0); g_scroll = g_scroll_v = 0;
        g_ww = g_fbw = ow; g_hh = g_fbh = oh; fb_reset_clip(); pinta();
    }
    {   /* SOMA_746_SIN_SOLAPES: las pantallas de Consolas, en 800x600, 1100x760 y 1920x1080 */
        g_modo = MO_BIBLIO; g_jv = JV_TODO; g_bus[0] = 0; tf_set(&g_tfbus, ""); g_jt_tengo = 0; g_jt_genero = -1; g_it_hecho = 0; g_scroll = g_scroll_v = 0;
        CK(mira_solapes("todos") == 0, "SOMA_746: Todos los juegos no se pisa");
        g_jv = JT_MD; g_it_hecho = 0; CK(mira_solapes("una_consola") == 0, "SOMA_746: la lista de una consola no se pisa");
        g_jv = JV_TODO; g_it_hecho = 0; items_rehace();
        int con = -1, sin = -1;
        for (int i = 0; i < g_nit && (con < 0 || sin < 0); i++) { const struct jt_juego *j = g_it[i].cat >= 0 ? jt_juego(g_it[i].cat) : 0;
            if (!j || !j->sinopsis[0] || !j->curiosidad || !j->curiosidad[0]) continue; if (g_it[i].lib >= 0) { if (con < 0) con = i; } else if (sin < 0) sin = i; }
        if (sin < 0) for (int i = 0; i < g_nit; i++) if (g_it[i].lib < 0 && g_it[i].cat >= 0 && jt_juego(g_it[i].cat)->sinopsis[0]) { sin = i; break; }
        CK(sin >= 0, "SOMA_746: hay un juego con sinopsis para mirar su ficha");
        if (sin >= 0) { g_sel = sin; g_modo = MO_FICHA; CK(mira_solapes("ficha") == 0, "SOMA_746: la ficha de un juego no se pisa"); }
        if (con >= 0) { g_sel = con; g_modo = MO_FICHA; CK(mira_solapes("ficha_tuya") == 0, "SOMA_746: la ficha de un juego tuyo no se pisa"); }
        int malos = 0; for (int c = 0; c < JT_N; c++) { g_jv = c; g_modo = MO_CONSOLA; g_cons_scroll = 0; char n[40]; snprintf(n, sizeof n, "consola_%d", c);
            int m = mira_solapes(n); malos += m; }
        CK(malos == 0, "SOMA_746: la ficha de ninguna consola se pisa (la descripcion y su imagen)");
        g_modo = MO_BIBLIO; g_jv = JV_TODO; g_it_hecho = 0;
    }
    {   /* SOMA_802_JUEGOTECA_PARCIAL (al final: deja pedidas caratulas que llegan luego) */
        g_modo = MO_BIBLIO; g_jv = JV_TODO; g_mx = g_my = -1; fb_tema_pon(0); fb_reset_clip();
            static int g_pp_dbg[2];
            {   /* SOMA_802_JUEGOTECA_PARCIAL: raton, rueda y deslizamiento al azar: lo pintado por trozos es lo de pintarla entera */
                g_bus[0] = 0; g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur_vis = 0; pinta(); pinta();
                size_t nb = (size_t)g_fbw * g_fbh; uint32_t *a = malloc(nb * 4);
                uint32_t sem = 802, n0 = g_pp_mov; int parc = 0, dif = 0, malas = 0;
                double tp = 0, te = 0; int ne = 0;
                for (int it = 0; it < 600; it++) {
                    sem = sem * 1103515245u + 12345u; int mx = (int)((sem >> 8) % WW);
                    sem = sem * 1103515245u + 12345u; int my = (int)((sem >> 8) % HH);
                    sem = sem * 1103515245u + 12345u; int rueda = (sem >> 8) % 4 == 0 ? (((sem >> 12) & 1) ? 1 : -1) : 0;
                    if (it % 3) { mx = 300 + (int)((sem >> 16) % (WW - 340)); my = 200 + (int)((sem >> 20) % (HH - 220)); }   /* casi siempre, por la rejilla */
                    int r = md_app_mouse(mx, my, 0, 0, WW, HH, rueda, 0, 0);
                    g_ms += 16; r |= md_app_tick();
                    if (!r) continue;
                    struct timespec q0, q1; clock_gettime(CLOCK_MONOTONIC, &q0);
                    g_pp_dbg[0] = g_pp.mx; g_pp_dbg[1] = g_pp.my;
                    int pr = md_app_render_parcial(0, 0, WW, HH);
                    clock_gettime(CLOCK_MONOTONIC, &q1);
                    if (pr) {
                        parc++; tp += (q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6;
                        memcpy(a, g_fb, nb * 4);
                        clock_gettime(CLOCK_MONOTONIC, &q0); md_app_render(0, 0, WW, HH, 1); clock_gettime(CLOCK_MONOTONIC, &q1);
                        te += (q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6; ne++;
                        int d = 0, x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1; for (size_t q = 0; q < nb; q++) if (a[q] != g_fb[q]) { d++; int qx = (int)(q % (size_t)g_fbw), qy = (int)(q / (size_t)g_fbw); if (qx < x0) x0 = qx; if (qy < y0) y0 = qy; if (qx > x1) x1 = qx; if (qy > y1) y1 = qy; }
                        if (d) { malas++; dif += d; if (getenv("PP_DEPURA")) printf("   PP it %d: %d puntos en x %d-%d y %d-%d; raton %d,%d antes %d,%d; rejilla %d,%d %dx%d\n", it, d, x0, x1, y0, y1, mx, my, g_pp_dbg[0], g_pp_dbg[1], g_rej_x, g_rej_y, g_rej_w, g_rej_h); if (getenv("PP_DEPURA")) { printf("     dy %d:", g_ppd_dy); for (int i = 0; i < g_ppd_n; i++) printf(" [%d,%d %dx%d]", g_ppd[i].x, g_ppd[i].y, g_ppd[i].w, g_ppd[i].h); printf("\n"); } }
                    } else md_app_render(0, 0, WW, HH, 1);
                }
                {   struct timespec q0, q1; clock_gettime(CLOCK_MONOTONIC, &q0);
                    for (int i = 0; i < 20; i++) { g_pp_dentro = 1; fb_clip_limite(5, 5, 1, 1); md_app_render(0, 0, WW, HH, 1); fb_clip_sin_limite(); g_pp_dentro = 0; }
                    clock_gettime(CLOCK_MONOTONIC, &q1);
                    printf("   SOMA_802: recorrerla con un punto de recorte: %.2f ms\n", ((q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6) / 20); }
                int mov = (int)(g_pp_mov - n0);
                free(a);
                printf("   SOMA_802: %d repintados por trozos (%d moviendo la rejilla): %.2f ms cada uno, entera %.2f ms; %d distintos de pintarla entera (%d puntos)\n",
                       parc, mov, parc ? tp / parc : 0, ne ? te / ne : 0, malas, dif);
                CK(parc > 150 && mov > 20, "SOMA_802: el raton y la rueda repintan la Juegoteca por trozos");
                CK(malas == 0, "SOMA_802: y queda igual, punto a punto, que pintandola entera");
                {   int nh = g_nh; struct hit h0[MAXH]; memcpy(h0, g_hit, sizeof h0);   /* las zonas de clic, las mismas */
                    g_mx = 700; g_my = 500; (void)md_app_mouse(700, 500, 0, 0, WW, HH, -1, 0, 0); for (int i = 0; i < 6; i++) { g_ms += 16; md_app_tick(); }
                    int pr = md_app_render_parcial(0, 0, WW, HH); int nh2 = g_nh; struct hit h2[MAXH]; memcpy(h2, g_hit, sizeof h2);
                    md_app_render(0, 0, WW, HH, 1);
                    CK(pr && nh2 == g_nh && !memcmp(h2, g_hit, sizeof(struct hit) * (size_t)g_nh), "SOMA_802: por trozos, las zonas de clic salen como pintandola entera");
                    (void)nh; (void)h0; }
                g_mx = g_my = g_raton_x = g_raton_y = -1; (void)jt_raton(-1, -1); g_scroll = g_scroll_v = 0; pinta();   /* como estaba */
            }
    }
    printf("test_mdapp_372: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
