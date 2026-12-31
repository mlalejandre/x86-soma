/* SOMA_1411_NEOGEO_ESTUDIO: lo que necesitan las pruebas de la ventana del estudio (tests/test_ng_141x.c): el framebuffer y la letra de verdad, un
 * disco en memoria, el montador de verdad y la consola de verdad detras de neo_juego.h. Incluye neo_est.c. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "neo_proy.h"
#include "neo_prue.h"
#include "neo_ens.h"
#include "ng.h"
#include "mandos.h"
#include "fb.h"
#include "exfat.h"
#include "web_img.h"
#include "png_enc.h"
#include "emu_sis.h"
#include "neo_juego.h"
static int n_ck, fallos;
static void ck(int ok, int lin, const char *f, ...) { n_ck++; if (ok) return; fallos++; va_list a; va_start(a, f); printf("FALLO %s:%d: ", __FILE__, lin); vprintf(f, a); va_end(a); printf("\n"); }
#define CK(c, ...) ck((c) != 0, __LINE__, __VA_ARGS__)
void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t t_ms = 1000;
uint64_t timer_get_uptime_ms(void) { return t_ms; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
int keyboard_last_mods(void) { return (g_ctrl ? 1 : 0) | (g_shift ? 2 : 0); }
static uint8_t t_teclas[256]; static uint32_t t_pad;
static uint8_t t_veces[256]; uint8_t teclado_veces(uint8_t c) { return t_veces[c]; }   /* SOMA_1435_NEOGEO_TECLAS */
int teclado_pulsada(uint8_t c) { return t_teclas[c]; }
static char g_clip[65536];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; return 0; }
uint32_t clip_seq(void) { return 1; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
int acceso_usuario(void) { return 1; }
int acceso_carpeta(int tipo, char *out, uint32_t cap) { (void)tipo; snprintf(out, cap, "/usuario/Documentos"); return 0; }
static char t_abierta[300]; void gui_open_file_manager(const char *d) { snprintf(t_abierta, sizeof t_abierta, "%s", d); }

/* ---- el disco */
#define NF_MAX 900
static struct { char nom[200]; uint8_t *d; uint32_t n; } F[NF_MAX]; static int NF; static int t_lleno;
static int busca(const char *r) { for (int i = 0; i < NF; i++) if (!strcmp(F[i].nom, r)) return i; return -1; }
int vfs_write(const char *r, const char *d, uint32_t n) { if (t_lleno) return -1; int i = busca(r); if (i < 0) { if (NF >= NF_MAX) return -1; i = NF++; snprintf(F[i].nom, sizeof F[i].nom, "%s", r); F[i].d = 0; } free(F[i].d); F[i].d = malloc(n + 1); memcpy(F[i].d, d, n); F[i].d[n] = 0; F[i].n = n; return (int)n; }
char *vfs_read_alloc(const char *r, uint32_t *n) { int i = busca(r); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *n = F[i].n; return b; }
int vfs_size(const char *r) { int i = busca(r); return i < 0 ? -1 : (int)F[i].n; }
int vfs_read_at(const char *r, uint64_t off, void *b, uint32_t n) { int i = busca(r); if (i < 0) return -1; if (off >= F[i].n) return 0; if (n > F[i].n - off) n = (uint32_t)(F[i].n - off); memcpy(b, F[i].d + off, n); return (int)n; }   /* SOMA_1441_NEOGEO_GRABA */
int vfs_delete(const char *r) { int i = busca(r); if (i < 0) return -1; free(F[i].d); F[i] = F[--NF]; return 0; }
int vfs_unid_mkdir(const char *r) { (void)r; return 0; }
int vfs_unid_borrar_rec(const char *r) { size_t l = strlen(r); for (int i = NF - 1; i >= 0; i--) if (!strncmp(F[i].nom, r, l) && F[i].nom[l] == '/') vfs_delete(F[i].nom); return 0; }
int vfs_format_list_ext(int all, const char *dir, char *out, uint32_t max) { (void)all; (void)dir; if (max) out[0] = 0; return 0; }
int unid_listar(const char *r, struct exfat_dirent *o, int max, int *tot)
{
    int n = 0; size_t l = strlen(r); static char v[NF_MAX][128];
    for (int i = 0; i < NF; i++) { if (strncmp(F[i].nom, r, l) || F[i].nom[l] != '/') continue; const char *p = F[i].nom + l + 1, *b = strchr(p, '/'); size_t k = b ? (size_t)(b - p) : strlen(p); char q[128]; snprintf(q, sizeof q, "%.*s", (int)k, p); int ya = 0; for (int j = 0; j < n; j++) ya |= !strcmp(v[j], q); if (ya) continue; snprintf(v[n], 128, "%s", q); if (n < max && o) { memset(&o[n], 0, sizeof o[n]); snprintf(o[n].name, sizeof o[n].name, "%s", q); o[n].is_dir = b != 0; o[n].size = F[i].n; } n++; }
    *tot = n; return n < max ? n : max;
}
static const char *T(const char *r) { char b[300]; snprintf(b, sizeof b, "%s", r); int i = busca(b); return i < 0 ? "" : (const char *)F[i].d; }

/* ---- la pantalla */
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
uint32_t fb_get_width(void) { return (uint32_t)g_fbw; }
uint32_t fb_get_height(void) { return (uint32_t)g_fbh; }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { (void)r; fb_fill_rect_alpha(x, y, w, 1, c); fb_fill_rect_alpha(x, y + h - 1, w, 1, c); fb_fill_rect_alpha(x, y, 1, h, c); fb_fill_rect_alpha(x + w - 1, y, 1, h, c); }
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w16, uint32_t col)
{
    double ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, r = w16 / 32.0; if (r < 0.5) r = 0.5;
    int minx = (int)(ax < bx ? ax : bx) - (int)r - 2, maxx = (int)(ax > bx ? ax : bx) + (int)r + 2, miny = (int)(ay < by ? ay : by) - (int)r - 2, maxy = (int)(ay > by ? ay : by) + (int)r + 2; double dx = bx - ax, dy = by - ay, L2 = dx * dx + dy * dy;
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) { double px = x + 0.5, py = y + 0.5, t = L2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / L2 : 0; if (t < 0) t = 0; if (t > 1) t = 1; double qx = ax + t * dx - px, qy = ay + t * dy - py, c = r + 0.5 - __builtin_sqrt(qx * qx + qy * qy); if (c <= 0) continue; if (c > 1) c = 1; fb_fill_rect_alpha(x, y, 1, 1, ((uint32_t)(c * ((col >> 24) & 255)) << 24) | (col & 0xFFFFFF)); }
}
void fb_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c) { fb_line_aa(x0 * 16, y0 * 16, x1 * 16, y1 * 16, 16, 0xFF000000u | c); }
void fb_fill_circle(int32_t x, int32_t y, int32_t r, uint32_t c) { fb_fill_rrect_aa(x - r, y - r, 2 * r, 2 * r, r, 0xFF000000u | c); }
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *p, int32_t sw, int32_t sh, int32_t st) { uint32_t *q = malloc((size_t)(dw * dh) * 4); for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) q[y * dw + x] = 0xFF000000u | p[y * sh / dh * st + x * sw / dw]; fb_blit(dx, dy, q, dw, dh, dw); free(q); }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
uint32_t *deco_png_lee(const uint8_t *d, uint32_t n, uint32_t *w, uint32_t *h, const char **err);
int wi_decode_fit(const uint8_t *d, uint32_t n, struct wimg *o, int mw, int mh) { (void)mw; (void)mh; uint32_t w, h; const char *e; uint32_t *p = deco_png_lee(d, n, &w, &h, &e); if (!p) return -1; o->px = p; o->w = (int)w; o->h = (int)h; return 0; }
void wi_free(struct wimg *o) { free(o->px); o->px = 0; }

/* ---- la consola y los trabajos, como md_estudio.inc y md_atras.inc pero en el acto */
static struct ng *N; static uint8_t t_bios[NG_BIOS_TAM], t_sfix[NG_SFIX_TAM]; static uint8_t *t_rom;
static struct nj_estado J; static uint8_t *t_est[60]; static uint32_t t_est_c[60], t_ent[3700]; static uint32_t t_rep; static int t_mira, t_viva;
static int t_trab, t_op; static struct nj_res t_res; static uint8_t t_ram[65536]; static int t_hay_ram; static uint32_t t_abiertas, t_vivas, t_boton, t_ruido;
static char t_carp[200];
static int es_e(void *c, const char *r, const uint8_t *d, uint32_t n) { (void)c; char b[300]; snprintf(b, sizeof b, "%s/%s", t_carp, r); return vfs_write(b, (const char *)d, n) < 0 ? -1 : 0; }
static int es_l(void *c, const char *r, uint8_t **d) { (void)c; char b[300]; snprintf(b, sizeof b, "%s/%s", t_carp, r); uint32_t n; char *t = vfs_read_alloc(b, &n); if (!t) return -1; *d = (uint8_t *)t; return (int)n; }
static uint32_t t_trozos;                                                 /* SOMA_1434_NEOGEO_DESMONTADO: lo leido a trozos */
static int es_t(void *c, const char *r, uint32_t off, uint8_t *d, uint32_t n, uint32_t *tot) { (void)c; char b[300]; snprintf(b, sizeof b, "%s/%s", t_carp, r); int i = busca(b); if (i < 0) return -1; if (tot) *tot = F[i].n; if (off >= F[i].n) return 0; if (n > F[i].n - off) n = F[i].n - off; memcpy(d, F[i].d + off, n); t_trozos += n; return (int)n; }
static const struct deco_es T_ES = { 0, es_e, es_l, 0, 0, es_t };
const char *nj_base_des(void) { return "/usuario/deconstruidos"; }
const char *nj_base(void) { return "/usuario/neogeo"; }
static int t_cancela; void nj_cancela(void) { t_cancela = 1; }
int nj_trabaja(int op, const char *carpeta, const char *nombre, const char *plantilla)
{
    if (t_trab) return 0;
    struct deco_res r; snprintf(t_carp, sizeof t_carp, "%s", carpeta); memset(&t_res, 0, sizeof t_res); t_res.op = op;
    t_res.r = op == 3 ? neo_proy_nuevo(&T_ES, nombre, plantilla, &r, t_res.err, sizeof t_res.err) : neo_proy_hace(op, &T_ES, &r, t_res.err, sizeof t_res.err); t_res.instrucciones = r.instrucciones; t_res.tam = r.rom_tam; t_res.avisos = r.cambios; t_trab = 3; t_op = op; return 1;
}
int nj_trabajo(int *pct, struct nj_res *r) { if (pct) *pct = 50; if (!t_trab) return 0; if (--t_trab) return 1; *r = t_res; return 2; }
static void t_dep_mira(void);
static void t_cuadro(uint32_t b)
{
    uint32_t c = J.cuadro; if (c % 60 == 0) { int i = c / 60 % 60; if (!t_est[i]) t_est[i] = malloc(ng_estado_tam()); ng_estado_guarda(N, t_est[i], ng_estado_tam()); t_est_c[i] = c + 1; }
    if (c < t_rep) b = t_ent[c % 3600]; else { t_rep = 0; t_ent[c % 3600] = b; J.ultimo = c + 1; }
    static int16_t s[8192]; N->mandos[0] = (uint16_t)b; ng_cuadro(N); { int k = ng_son_saca(&N->son, s, 4096); for (int i = 0; i < k * 2; i++) t_ruido += (uint32_t)abs(s[i]) > 300; } J.cuadro = c + 1; J.seq++; J.repite = t_rep > J.cuadro; t_dep_mira(); if (t_mira && c % 10 == 5) { memcpy(t_ram, N->ram, 65536); t_hay_ram = 1; }
}
static int t_carga(const char *neo) { int i = busca(neo); if (i < 0) return 0; free(t_rom); t_rom = malloc(F[i].n); memcpy(t_rom, F[i].d, F[i].n); const uint8_t *pz[NGP_N] = { t_bios, t_sfix, 0, 0 }; uint32_t pt[NGP_N] = { NG_BIOS_TAM, NG_SFIX_TAM, 0, 0 }; int x = ng_carga(N, t_rom, F[i].n, pz, pt, 0); ng_son_pon_salida(&N->son, 48000); N->destino = N->pantalla; ng_mide(N, 1); return !x; }
void nj_estado(struct nj_estado *e) { *e = J; if (N && J.puesto) { e->med = N->med; e->medida = 1; e->hay_cpu = t_hay_ram; e->pc = N->cpu.pc; for (int i = 0; i < 8; i++) { e->d[i] = N->cpu.d[i]; e->a[i] = N->cpu.a[i]; } } }
uint32_t nj_tick(int mando)
{
    if (J.jugando && !J.pausa) { uint32_t b = 0; if (mando) { b = t_boton; } t_cuadro(b); }
    return mando && J.jugando ? t_pad & 1u << MF_PAUSA : t_pad;
}
int nj_pinta(int x, int y, int w, int h, int r[4])
{
    if (!J.jugando) return 0;
    int dh = h, dw = dh * 4 / 3; if (dw > w) { dw = w; dh = dw * 3 / 4; } r[0] = x + (w - dw) / 2; r[1] = y + (h - dh) / 2; r[2] = dw; r[3] = dh; fb_blit_scale(r[0], r[1], dw, dh, N->pantalla, NG_ANCHO, NG_ALTO, NG_ANCHO); return 1;
}
static void t_ir(uint32_t t) { if (!J.ultimo) return; if (t < 1) t = 1; if (t > J.ultimo) t = J.ultimo; uint32_t c = (t - 1) / 60 * 60; if (t_est_c[c / 60 % 60] != c + 1) return; ng_estado_carga(N, t_est[c / 60 % 60], ng_estado_tam()); J.cuadro = c; t_rep = J.ultimo; while (J.cuadro < t) t_cuadro(0); t_rep = J.cuadro; J.repite = 0; memcpy(t_ram, N->ram, 65536); }
void nj_orden(int o, uint32_t v)
{
    if (o == NJ_SONIDO) { J.sonido = (int)v; return; }
    if (o == NJ_MIDE || !J.puesto) return;
    if (o == NJ_PAUSA) J.pausa = 1; else if (o == NJ_SIGUE) J.pausa = 0; else if (o == NJ_PARA) { J.jugando = 0; J.puesto = 0; } else if (o == NJ_REPITE) { t_rep = J.ultimo; J.pausa = 0; } else if (o == NJ_REINICIA) { ng_reinicia(N); J.cuadro = J.ultimo = 0; J.pausa = 0; } else if (o == NJ_PASO) { J.pausa = 1; t_rep = J.cuadro < J.ultimo ? J.ultimo : 0; t_cuadro(0); t_rep = J.cuadro; } else if (o == NJ_IR) { J.pausa = 1; t_ir(v); }
}
void nj_abre(const char *neo, int vivo)
{
    uint8_t *e = 0; if (vivo && J.jugando) { e = malloc(ng_estado_tam()); ng_estado_guarda(N, e, ng_estado_tam()); if (vivo > 1) { ng_estado_z80_nuevo(e, ng_estado_tam()); J.cuadro = J.ultimo = 0; memset(t_est_c, 0, sizeof t_est_c); } t_vivas++; } else { J.cuadro = J.ultimo = 0; J.pausa = 0; memset(t_est_c, 0, sizeof t_est_c); t_hay_ram = 0; }
    J.puesto = 1; J.jugando = t_carga(neo); J.fps = 60; t_abiertas++; if (e) { CK(!ng_estado_carga(N, e, ng_estado_tam()), "la partida vale en el cartucho cambiado"); free(e); }
}
/* SOMA_1419_NEOGEO_DEPURADOR: lo mismo que hace md_app.c, aqui de una vez */
static struct ng_dep t_dep; static uint32_t t_dn, t_dp, t_dcor[NGD_MAX + 1], t_dpar[NGD_PARA]; static int t_dhay; static struct ngd_foto t_df; static uint8_t t_dram[65536]; static uint32_t t_dpide;
void nj_depura(const uint32_t *cor, uint32_t nc, const uint32_t *para, uint32_t np) { if (!t_dep.est0) { t_dep.est0_cap = ng_estado_tam(); t_dep.est0 = malloc(t_dep.est0_cap); } t_dn = nc; t_dp = np; if (nc) memcpy(t_dcor, cor, (nc + 1) * 4); if (np) memcpy(t_dpar, para, np * 4); ngd_pon(N, &t_dep, t_dcor, nc, t_dpar, np); t_dhay = 0; t_dpide++; }
int nj_perfil(uint32_t *cic, uint32_t *vec, uint32_t nc, uint32_t *cuadros) { if (N->deco_traza != ngd_traza || nc != t_dep.nc || (uint32_t)N->cuadros - t_dep.cua0 < 30) return 0; memcpy(cic, t_dep.cic, (nc + 2) * 4); memcpy(vec, t_dep.vec, (nc + 2) * 4); *cuadros = (uint32_t)N->cuadros - t_dep.cua0; ngd_cero(N, &t_dep); return 1; }
int nj_foto(struct ngd_foto *f, uint8_t *ram) { if (!t_dhay) return 0; *f = t_df; memcpy(ram, t_dram, 65536); t_dhay = 0; return 1; }
void nj_mira(int si) { t_mira = si; }
int nj_ram(uint8_t *o) { if (!t_hay_ram) return 0; memcpy(o, t_ram, 65536); return 1; }
void nj_ram_pon(uint32_t d, uint32_t v, int n) { while (n--) N->ram[(d + (uint32_t)n) & 0xFFFF] = (uint8_t)v, v >>= 8; }

static void t_dep_mira(void) { if (N->deco_traza == ngd_traza && t_dep.hay && !t_dhay) { t_df = t_dep.f; memcpy(t_dram, t_dep.ram, 65536); t_dep.hay = 0; t_dhay = 1; J.pausa = 1; } }
/* SOMA_1426_NEOGEO_PASOS: como nd_paso de md_atras.inc */
static uint32_t t_pasos, t_pasos_cuadro;
void nj_paso(int modo)
{
    if (!J.jugando) return;
    J.pausa = 1; t_dhay = 0; t_pasos++; int r = ngd_repite(N, &t_dep, (uint32_t)modo); if (r == 1) { t_dep_mira(); memcpy(t_ram, N->ram, 65536); return; }
    if (modo == NGD_SIGUE) { J.pausa = 0; return; }
    for (int i = 0; i < 180 && !t_dhay; i++) { t_rep = J.cuadro < J.ultimo ? J.ultimo : 0; t_cuadro(0); t_pasos_cuadro++; }
    t_rep = J.cuadro; J.pausa = 1; if (!t_dhay) { t_dep.modo = 0; ngd_engancha(N, &t_dep); }
}
void nj_vigila(uint32_t dir, int bytes) { if (!t_dep.est0) { t_dep.est0_cap = ng_estado_tam(); t_dep.est0 = malloc(t_dep.est0_cap); } ngd_vigila(N, &t_dep, dir, (uint32_t)bytes); }
int nj_video(uint16_t *vram, uint16_t *pal, uint32_t *reg) { if (!J.jugando || !(t_mira & 2)) return 0; memcpy(vram, N->vram, 0x8800 * 2); memcpy(pal, N->pal[N->pal_banco & 1], 8192); if (reg) { reg[0] = (uint32_t)N->pal_banco; reg[1] = (uint32_t)N->fix_cart; reg[2] = N->lspc_ctrl; } return 1; }
#include "hora.h"
static int t_seg; void hora_local(struct rtc_time *t) { memset(t, 0, sizeof *t); t->year = 2026; t->month = 12; t->day = 30; t->hour = 18; t->min = (uint8_t)(t_seg / 60 % 60); t->sec = (uint8_t)(t_seg % 60); t_seg += 7; }   /* SOMA_1422 */
#include "../src/apps/neo_est.c"

/* ---- manejar la ventana */
static int t_w = 1440, t_h = 860;
static void pinta(void) { neo_est_render(0, 0, (uint32_t)t_w, (uint32_t)t_h, 1); }
static void foto(const char *n)
{
    pinta(); const char *d = getenv("FOTO"); if (!d) return;
    pinta(); size_t cap = (size_t)(g_fbw * g_fbh) * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh)); size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, o, cap, wk); char b[300]; snprintf(b, sizeof b, "%s/%s.png", d, n); FILE *f = fopen(b, "wb"); if (f) { fwrite(o, 1, k, f); fclose(f); } free(o); free(wk);
}
static void pasa(int cuadros) { while (cuadros--) { t_ms += 17; (void)neo_est_tick(); } }
static int zona_de(int a, int v) { pinta(); int m = -1; for (int i = 0; i < g_nz; i++) if (g_z[i].a == a && g_z[i].v == v) m = i; return m; }
static int pulsa(int a, int v) { t_ms += 100; int i = zona_de(a, v); if (i < 0) return 0; struct zona z = g_z[i]; int x = z.x + z.w / 2, y = z.y + z.h / 2; (void)neo_est_mouse(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); (void)neo_est_click(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h); (void)neo_est_mouse(x, y, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); return 1; }
static void escribe_(const char *s) { for (; *s; s++) (void)neo_est_key(*s); }
static void ctrl(int c) { g_ctrl = 1; (void)neo_est_key((char)c); g_ctrl = 0; }
static void arrastra(int x0, int y0, int x1, int y1) { (void)neo_est_mouse(x0, y0, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); (void)neo_est_click(x0, y0, 0, 0, (uint32_t)t_w, (uint32_t)t_h); for (int i = 1; i <= 8; i++) { (void)neo_est_mouse(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 1, 0); pinta(); } (void)neo_est_mouse(x1, y1, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 0); }
static int nodo_de(const char *ruta) { for (int i = 0; i < g_nno; i++) if (g_no[i].tipo != N_TIT && igual(g_no[i].ruta, ruta)) return i; return -1; }
static int abre_nodo(const char *ruta) { pinta(); int i = nodo_de(ruta); if (i < 0) return 0; t_ms += 100; g_foco_juego = 0; elige(&g_no[i], g_pest, 0); pinta(); return 1; }
static int barra_de(const char *clave) { pinta(); for (int i = 0; i < g_nbar; i++) if (igual(g_bar[i].clave, clave)) return i; return -1; }
static int campo_de(const char *clave) { pinta(); for (int i = 0; i < g_ncam; i++) if (igual(g_cam[i].clave, clave)) return i; return -1; }
static int pop_de(const char *t) { for (int i = 0; i < g_pop.n; i++) if (empieza(g_pop.it[i], t) && (!g_pop.it[i][sl(t)] || g_pop.it[i][sl(t)] == '|')) return i; return -1; }
static const char *P(const char *rel) { static char b[300]; snprintf(b, sizeof b, "%s/%s", g_carpeta, rel); return T(b); }
static uint32_t rv(const char *n, int o, int k) { char b[80]; snprintf(b, sizeof b, " %s\n", n); const char *t = P("salida/simbolos.txt"), *p = strstr(t, b); if (!p) { CK(0, "no esta el simbolo %s", n); return 0; } while (p > t && p[-1] != '\n') p--; uint32_t a = (uint32_t)strtoul(p, 0, 16) + (uint32_t)o, v = 0; while (k--) v = v << 8 | ng_lee8(N, a++); return v; }
static void prepara(void) { setvbuf(stdout, 0, _IONBF, 0); (void)ce_inst_aparte(); g_fbw = t_w; g_fbh = t_h; g_fb = calloc((size_t)(g_fbw * g_fbh), 4); N = calloc(1, sizeof *N); ng_bios_soma(t_bios, t_sfix); J.sonido = 1; fb_reset_clip(); }
static int nuevo_proy(const char *plantilla) { (void)neo_est_tick(); int k = 0; while (neo_proy_plantilla(k) && strcmp(neo_proy_plantilla(k), plantilla)) k++; if (!pulsa(A_PLANT, k) || !pulsa(A_NUEVO, 0)) return 0; pasa(6); return hay_proy(); }
static int espera_monta(void) { for (int i = 0; i < 200 && (g_monta || g_monta_luego || g_cambio); i++) pasa(1); return !g_monta; }
