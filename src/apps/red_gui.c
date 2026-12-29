/* SOMA_437_RED: la ventana Red. A la izquierda, el mapa: Internet arriba, el router en el centro y cada equipo alrededor, con su
 * icono segun lo que es (ordenador, movil, impresora, television...). Mientras se barre, un radar gira desde el router y los
 * equipos van apareciendo. A la derecha, la ficha del equipo elegido (nombre, tipo, IP, MAC, fabricante, ping, servicios) con lo
 * que se puede hacer (abrir su web, volver a probarlo, ponerle nombre, copiar la IP) y la lista de todos. */
#include "red_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "red.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "idt.h"
#include "textfield.h"
#include "clipboard.h"
#include "cortafuegos.h"   /* SOMA_611_CORTAFUEGOS */
#include "tcp.h"

#define C_WIN   0x00080D18
#define C_CARD  0x00101827
#define C_LINE  0x0023304A
#define C_TXT   0x00E5EAF2
#define C_DIM   0x008B98AE
#define C_FAINT 0x00566379
#define C_ACC   0x0038BDF8
#define C_VERDE 0x0034D399
#define C_AMBAR 0x00FBBF24
#define C_ROJO  0x00F87171

int  keyboard_last_mods(void);
void gui_open_browser(const char *url);

static int g_ini, g_sel = -1, g_hover = -1, g_lscroll, g_edit;
static uint32_t g_ver = 1, g_visto;
static char g_alias[48], g_msg[160]; static uint32_t g_msg_col = C_DIM;
static struct tfield g_ta;

static int s_len(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static void s_cpy(char *d, const char *s, int max) { int i = 0; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static void s_cat(char *d, const char *s, int max) { int i = s_len(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; d[i] = 0; }
static void s_num(char *d, int v, int max) { char b[16]; int k = 0; if (v < 0) { s_cat(d, "-", max); v = -v; } do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 15); while (k) { char c[2] = { b[--k], 0 }; s_cat(d, c, max); } }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int bold) { return has_wf() ? wf_width(s, (uint32_t)s_len(s), px, bold ? WF_BOLD : 0) : s_len(s) * 8; }
static void tx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold)
{
    int n = s_len(s); if (n <= 0) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, bold ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int w, int top, int h, const char *s, int px, uint32_t col, int bold) { tx(x + (w - tw(s, px, bold)) / 2, top, h, s, px, col, bold); }
/* texto recortado con "..." a un ancho */
static void txr(int x, int top, int h, const char *s, int px, uint32_t col, int bold, int w)
{
    if (tw(s, px, bold) <= w) { tx(x, top, h, s, px, col, bold); return; }
    char b[96]; int n = s_len(s); if (n > 90) n = 90;
    while (n > 0) {
        int k = n; while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80) k--;
        n = k; for (int i = 0; i < n; i++) b[i] = s[i];
        b[n] = 0; s_cat(b, "\342\200\246", sizeof b);
        if (tw(b, px, bold) <= w) break;
        n--;
    }
    tx(x, top, h, b, px, col, bold);
}
static void boton(int x, int y, int w, int h, const char *s, int estilo)          /* 1 principal, 0 normal, -1 apagado, 2 peligro */
{
    uint32_t bg = estilo == 1 ? 0xFF0E7490u : estilo == 2 ? 0xFF7F1D1Du : estilo < 0 ? 0xFF141B29u : 0xFF1E293Bu;
    fb_fill_rrect_aa(x, y, w, h, 9, bg);
    if (estilo == 0) fb_stroke_rrect_aa(x, y, w, h, 9, 0xFF334155u);
    txc(x, w, y, h, s, 12, estilo < 0 ? C_FAINT : 0x00FFFFFF, 1);
}
static void linea(int x0, int y0, int x1, int y1, int grosor16, uint32_t argb) { fb_line_aa(x0 * 16, y0 * 16, x1 * 16, y1 * 16, grosor16, argb); }
static void circulo(int cx, int cy, int r, uint32_t argb) { fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, argb); }
static void aro(int cx, int cy, int r, uint32_t argb) { fb_stroke_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, argb); }

/* seno y coseno en milesimas, por tabla (sin coma flotante en el nucleo) */
static int seno1000(int g)
{
    static const int16_t T[91] = { 0,17,35,52,70,87,105,122,139,156,174,191,208,225,242,259,276,292,309,326,342,358,375,391,407,423,438,454,469,485,
        500,515,530,545,559,574,588,602,616,629,643,656,669,682,695,707,719,731,743,755,766,777,788,799,809,819,829,839,848,857,866,875,883,891,899,906,
        914,921,927,934,940,946,951,956,961,966,970,974,978,982,985,988,990,993,995,996,998,999,999,1000,1000 };
    g %= 360; if (g < 0) g += 360;
    if (g <= 90) return T[g];
    if (g <= 180) return T[180 - g];
    if (g <= 270) return -T[g - 180];
    return -T[360 - g];
}
static int coseno1000(int g) { return seno1000(g + 90); }

static uint32_t color_clase(int c)
{
    switch (c) {
    case RC_ROUTER: case RC_AP: return 0x0038BDF8;
    case RC_SOMA: return 0x00A78BFA;
    case RC_PC: case RC_SERVIDOR: case RC_VIRTUAL: return 0x0060A5FA;
    case RC_MOVIL: return 0x0034D399;
    case RC_IMPRESORA: return 0x00F59E0B;
    case RC_TV: case RC_CONSOLA: return 0x00F472B6;
    case RC_ALTAVOZ: return 0x00FB923C;
    case RC_CAMARA: return 0x00F87171;
    case RC_NAS: return 0x0022D3EE;
    case RC_IOT: return 0x00FACC15;
    case RC_RASPBERRY: return 0x00E11D48;
    default: return 0x0094A3B8;
    }
}
/* el icono de cada clase, con lineas y rectangulos (s = medio lado) */
static void icono(int c, int x, int y, int s, uint32_t col)
{
    uint32_t a = 0xFF000000u | col, g = (s * 16) / 9 > 20 ? (s * 16) / 9 : 20;
    switch (c) {
    case RC_ROUTER: case RC_AP:
        fb_stroke_rrect_aa(x - s, y - s / 4, 2 * s, s * 3 / 4, s / 5 + 1, a);
        linea(x - s / 2, y - s / 4, x - s * 3 / 4, y - s, (int)g, a); linea(x + s / 2, y - s / 4, x + s * 3 / 4, y - s, (int)g, a);
        for (int k = 0; k < 3; k++) circulo(x - s / 2 + k * s / 2, y + s / 8, s / 9 + 1, a);
        if (c == RC_AP) { aro(x, y - s / 3, s / 3, 0x80000000u | col); }
        break;
    case RC_SOMA: case RC_PC: case RC_VIRTUAL:
        fb_stroke_rrect_aa(x - s, y - s * 3 / 4, 2 * s, s * 5 / 4, s / 6 + 1, a);
        linea(x, y + s / 2, x, y + s * 3 / 4, (int)g, a); linea(x - s / 2, y + s * 3 / 4 + 1, x + s / 2, y + s * 3 / 4 + 1, (int)g, a);
        if (c == RC_SOMA) circulo(x, y - s / 8, s / 4, a);
        if (c == RC_VIRTUAL) fb_stroke_rrect_aa(x - s / 2, y - s / 2, s, s * 3 / 4, 2, 0x90000000u | col);
        break;
    case RC_MOVIL:
        fb_stroke_rrect_aa(x - s / 2, y - s, s, 2 * s, s / 4 + 1, a); circulo(x, y + s * 2 / 3, s / 9 + 1, a);
        break;
    case RC_IMPRESORA:
        fb_stroke_rrect_aa(x - s, y - s / 4, 2 * s, s * 3 / 4, s / 6 + 1, a);
        fb_stroke_rrect_aa(x - s / 2, y - s, s, s * 3 / 4, 2, a); fb_fill_rrect_aa(x - s / 2, y + s / 4, s, s / 2, 2, a);
        break;
    case RC_TV:
        fb_stroke_rrect_aa(x - s, y - s * 2 / 3, 2 * s, s * 7 / 6, s / 6 + 1, a); linea(x - s / 3, y + s * 3 / 4, x + s / 3, y + s * 3 / 4, (int)g, a);
        break;
    case RC_ALTAVOZ:
        fb_stroke_rrect_aa(x - s * 2 / 3, y - s, s * 4 / 3, 2 * s, s / 3 + 1, a); aro(x, y + s / 4, s / 3 + 1, a); circulo(x, y - s / 2, s / 8 + 1, a);
        break;
    case RC_CAMARA:
        fb_stroke_rrect_aa(x - s, y - s / 2, 2 * s, s, s / 4 + 1, a); aro(x, y, s / 3 + 1, a); circulo(x, y, s / 8 + 1, a);
        break;
    case RC_NAS: case RC_SERVIDOR:
        for (int k = 0; k < 3; k++) { fb_stroke_rrect_aa(x - s * 3 / 4, y - s + k * s * 2 / 3, s * 3 / 2, s / 2, 2, a); circulo(x + s / 2, y - s * 3 / 4 + k * s * 2 / 3, s / 10 + 1, a); }
        break;
    case RC_IOT:
        aro(x, y - s / 4, s * 2 / 3, a); fb_fill_rrect_aa(x - s / 3, y + s / 2, s * 2 / 3, s / 3, 2, a);
        break;
    case RC_CONSOLA:
        fb_stroke_rrect_aa(x - s, y - s / 2, 2 * s, s, s / 2, a); linea(x - s / 2 - s / 5, y, x - s / 2 + s / 5, y, (int)g, a); linea(x - s / 2, y - s / 5, x - s / 2, y + s / 5, (int)g, a);
        circulo(x + s / 2, y - s / 6, s / 8 + 1, a); circulo(x + s / 3, y + s / 6, s / 8 + 1, a);
        break;
    case RC_RASPBERRY:
        for (int k = 0; k < 3; k++) circulo(x - s / 3 + k * s / 3, y - s / 6, s / 4, a);
        for (int k = 0; k < 2; k++) circulo(x - s / 6 + k * s / 3, y + s / 4, s / 4, a);
        break;
    default:
        txc(x - s, 2 * s, y - s, 2 * s, "?", s + 4, col, 1);
    }
}

/* ---------------------------------------------------------------- geometria */
struct lay { int x, y, w, h, mx, my, mw, mh, px, pw, ccx, ccy, rx, ry; };
static void lay(struct lay *L, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    L->x = (int)x; L->y = (int)y; L->w = (int)w; L->h = (int)h;
    L->pw = L->w >= 1100 ? 400 : 360; L->px = L->x + L->w - L->pw - 14;
    L->mx = L->x + 14; L->my = L->y + 14; L->mw = L->px - 12 - L->mx; L->mh = L->h - 28;
    L->ccx = L->mx + L->mw / 2; L->ccy = L->my + 92 + (L->mh - 92 - 40) / 2;        /* debajo de Internet y encima de la leyenda */
    L->rx = L->mw / 2 - 84; L->ry = (L->mh - 92 - 40) / 2 - 46;
    if (L->rx < 80) L->rx = 80;
    if (L->ry < 60) L->ry = 60;
}
/* posicion de cada equipo en el mapa (el router, en el centro; los demas alrededor, dejando libre la parte de arriba) */
static int pos(const struct lay *L, int i, int n, int router_i, int *x, int *y)
{
    if (i == router_i) { *x = L->ccx; *y = L->ccy; return 1; }
    int m = n - (router_i >= 0 ? 1 : 0), k = i - (router_i >= 0 && i > router_i ? 1 : 0);
    if (m <= 0) return 0;
    int anillo = m > 16 ? (k & 1) : 0, en = m > 16 ? (m + 1 - anillo) / 2 : m, j = m > 16 ? k / 2 : k;
    int hueco = 56, paso = en > 1 ? (360 - hueco) * 100 / en : 0;
    int ang = hueco / 2 + (paso * j + paso / 2) / 100;                        /* grados desde arriba, en el sentido de las agujas */
    int rx = anillo ? L->rx * 62 / 100 : L->rx, ry = anillo ? L->ry * 62 / 100 : L->ry;
    *x = L->ccx + rx * seno1000(ang) / 1000;
    *y = L->ccy - ry * coseno1000(ang) / 1000;
    return 1;
}

/* ---------------------------------------------------------------- estado */
void red_gui_init(void)
{
    if (!g_ini) { g_ini = 1; tf_init(&g_ta, g_alias, sizeof g_alias, 0); }
    struct red_vista v; red_vista(&v);
    if (!v.activo && !v.hecho && !v.n) red_escanea();                       /* la primera vez, se barre sola */
}
uint32_t red_gui_version(void) { struct red_vista v; red_vista(&v); return g_ver * 31u + v.ver; }
static uint32_t g_cx_firma; static int g_conx;   /* SOMA_611 */
int red_gui_tick(void)
{
    struct red_vista v; red_vista(&v);
    uint32_t x = v.ver + (v.activo ? (uint32_t)(timer_get_uptime_ms() / 60) : 0);   /* el radar */
    if (g_conx) {                                                 /* SOMA_611: las conexiones cambian solas; cada segundo */
        struct tcp_info_c l[32]; int n = tcp_lista(l, 32); uint32_t f = cf_firma() * 7u + (uint32_t)n * 131u;
        for (int i = 0; i < n; i++) f = f * 31u + l[i].estado + l[i].puerto_local * 3u + l[i].puerto_remoto;
        if (f != g_cx_firma) { g_cx_firma = f; return 1; }
    }
    if (x != g_visto) { g_visto = x; return 1; }
    return 0;
}
static int router_de(const struct red_vista *v)
{
    for (int i = 0; i < v->n; i++) { struct red_disp d; if (red_disp_lee(i, &d) && d.router) return i; }
    return -1;
}

/* ---------------------------------------------------------------- pintar */
static void pinta_mapa(const struct lay *L, const struct red_vista *v)
{
    fb_fill_rrect_aa(L->mx, L->my, L->mw, L->mh, 16, 0xFF000000u | 0x000A1222);
    fb_set_clip(L->mx, L->my, L->mw, L->mh);
    uint64_t t = timer_get_uptime_ms();
    /* rejilla de puntos */
    for (int yy = L->my + 20; yy < L->my + L->mh; yy += 28) for (int xx = L->mx + 20; xx < L->mx + L->mw; xx += 28) fb_fill_rect((uint32_t)xx, (uint32_t)yy, 1, 1, 0x001A2438);
    int ri = router_de(v);
    /* Internet arriba */
    int ix = L->ccx, iy = L->my + 52;
    circulo(ix - 18, iy + 4, 16, 0xFF1E3A5Fu); circulo(ix + 4, iy - 6, 21, 0xFF1E3A5Fu); circulo(ix + 24, iy + 6, 14, 0xFF1E3A5Fu); fb_fill_rrect_aa(ix - 34, iy + 4, 72, 18, 9, 0xFF1E3A5Fu);
    txc(ix - 50, 100, iy - 4, 22, "Internet", 12, 0x00BAE6FD, 1);
    linea(ix, iy + 24, L->ccx, L->ccy - 34, 32, ri >= 0 ? 0xC038BDF8u : 0x40475569u);
    /* radar mientras se barre */
    if (v->activo && v->fase == RF_BARRIDO) {
        int a0 = (int)((t / 8) % 360);
        for (int k = 0; k < 28; k++) {
            int a = a0 - k * 2, al = 150 - k * 5; if (al < 8) al = 8;
            int ex = L->ccx + (L->rx + 40) * seno1000(a) / 1000, ey = L->ccy - (L->ry + 40) * coseno1000(a) / 1000;
            linea(L->ccx, L->ccy, ex, ey, 24, ((uint32_t)al << 24) | 0x0038BDF8u);
        }
        for (int k = 1; k <= 3; k++) fb_stroke_rrect_aa(L->ccx - (L->rx + 40) * k / 3, L->ccy - (L->ry + 40) * k / 3, 2 * (L->rx + 40) * k / 3, 2 * (L->ry + 40) * k / 3, (L->ry + 40) * k / 3, 0x30475569u);
    }
    /* enlaces */
    for (int i = 0; i < v->n; i++) {
        if (i == ri) continue;
        struct red_disp d; if (!red_disp_lee(i, &d)) continue;
        int x, y; if (!pos(L, i, v->n, ri, &x, &y)) continue;
        uint32_t col = color_clase(d.clase);
        linea(L->ccx, L->ccy, x, y, i == g_sel ? 36 : 20, (i == g_sel ? 0xE0000000u : 0x70000000u) | col);
        if (v->activo && d.listo < 3) {                                           /* paquetes viajando mientras se prueba */
            int f = (int)((t / 6 + (uint64_t)i * 97) % 1000);
            circulo(L->ccx + (x - L->ccx) * f / 1000, L->ccy + (y - L->ccy) * f / 1000, 3, 0xFF000000u | col);
        }
    }
    /* nodos */
    for (int i = 0; i < v->n; i++) {
        struct red_disp d; if (!red_disp_lee(i, &d)) continue;
        int x, y; if (!pos(L, i, v->n, ri, &x, &y)) continue;
        int r = i == ri ? 34 : 26; uint32_t col = color_clase(d.clase);
        if (i == g_sel) { circulo(x, y, r + 9, 0x40000000u | col); aro(x, y, r + 9, 0xFF000000u | col); }
        else if (i == g_hover) circulo(x, y, r + 6, 0x30000000u | col);
        circulo(x, y, r, 0xFF0F172Au); aro(x, y, r, 0xFF000000u | col);
        if (d.yo) aro(x, y, r + 4, 0x90A78BFAu);
        icono(d.clase, x, y, r * 11 / 20, col);
        if (d.listo < 3 && v->activo) { int a = (int)((t / 4) % 360); circulo(x + (r + 2) * seno1000(a) / 1000, y - (r + 2) * coseno1000(a) / 1000, 3, 0xFFFFFFFFu); }
        const char *tit = red_titulo(&d);
        int lw = 150; char ip[20]; red_ip_txt(d.ip, ip, sizeof ip);
        int ty = y + r + 6;
        { int w0 = tw(tit, 12, 1); if (w0 > lw) w0 = lw; fb_fill_rrect_aa(x - w0 / 2 - 6, ty, w0 + 12, 34, 8, 0xB00A1222u); }
        int w1 = tw(tit, 12, 1); txr(x - (w1 > lw ? lw : w1) / 2, ty + 1, 18, tit, 12, i == g_sel ? 0x00FFFFFF : C_TXT, 1, lw);
        txc(x - 60, 120, ty + 17, 16, ip, 10, C_DIM, 0);
    }
    if (!v->n && !v->activo) txc(L->mx, L->mw, L->ccy - 12, 24, v->err[0] ? v->err : "Pulsa Escanear para ver qu\303\251 hay en tu red.", 13, v->err[0] ? C_ROJO : C_DIM, 0);
    /* leyenda */
    {   int lx = L->mx + 14, ly = L->my + L->mh - 26;
        static const int cl[] = { RC_ROUTER, RC_PC, RC_MOVIL, RC_IMPRESORA, RC_TV, RC_IOT };
        static const char *const nm[] = { "red", "ordenadores", "m\303\263viles", "impresoras", "tele/consola", "dom\303\263tica" };
        for (int k = 0; k < 6; k++) { circulo(lx + 5, ly + 9, 4, 0xFF000000u | color_clase(cl[k])); tx(lx + 14, ly, 18, nm[k], 10, C_FAINT, 0); lx += 22 + tw(nm[k], 10, 0); }
    }
    fb_reset_clip();
}
static int web_de(const struct red_disp *d, char *url, int cap)        /* la mejor direccion web del equipo (o 0) */
{
    static const uint16_t pr[] = { 443, 80, 8443, 8080, 8000, 5000 };
    char ip[20]; red_ip_txt(d->ip, ip, sizeof ip);
    for (unsigned k = 0; k < sizeof pr / sizeof pr[0]; k++) {
        int b = red_puerto_bit(pr[k]); if (b < 0 || !(d->puertos & (1u << b))) continue;
        url[0] = 0; s_cat(url, pr[k] == 443 || pr[k] == 8443 ? "https://" : "http://", cap); s_cat(url, ip, cap);
        if (pr[k] != 443 && pr[k] != 80) { s_cat(url, ":", cap); s_num(url, pr[k], cap); }
        s_cat(url, "/", cap);
        return 1;
    }
    return 0;
}
/* panel: la lista arriba (tantas filas como quepan dejando sitio a la ficha) y la ficha del elegido debajo */
struct fic { int ly, filas, y0, by, bw, ey; };
#define LH 28
static void ficha_lay(const struct lay *L, int n, struct fic *F)
{
    struct red_disp d; int hay = g_sel >= 0 && red_disp_lee(g_sel, &d);
    int top = L->y + 14, bottom = L->y + L->h - 14 - 26, ficha_h = hay ? 330 + (g_edit ? 44 : 0) : 170;   /* sin elegido, mas lista */
    F->ly = top + 96;
    F->filas = (bottom - ficha_h - (F->ly + 30)) / LH;
    if (F->filas > n) F->filas = n;
    if (F->filas < 2) F->filas = 2;
    F->y0 = F->ly + 30 + F->filas * LH + 12;
    F->by = F->y0 + 240; F->bw = (L->pw - 36) / 2; F->ey = F->by + 82;
}
static void pinta_panel(const struct lay *L, const struct red_vista *v)
{
    int x = L->px, w = L->pw, y = L->y + 14;
    fb_fill_rrect_aa(x, y, w, L->h - 28, 16, 0xFF000000u | C_CARD);
    /* cabecera */
    tx(x + 18, y + 10, 26, "Mi red", 18, C_TXT, 1);
    {   char t[80]; t[0] = 0; char ip[20]; red_ip_txt(v->mi_ip, ip, sizeof ip);
        if (v->mi_ip[0]) { s_cat(t, "SOMA ", sizeof t); s_cat(t, ip, sizeof t); s_cat(t, " \302\267 router ", sizeof t); red_ip_txt(v->gw, ip, sizeof ip); s_cat(t, ip, sizeof t); }
        tx(x + 18, y + 38, 18, t, 11, C_DIM, 0); }
    boton(x + w - 122, y + 12, 104, 34, v->activo ? "Parar" : "Escanear", v->activo ? 2 : 1);
    /* progreso */
    int py = y + 64;
    fb_fill_rrect_aa(x + 18, py, w - 36, 6, 3, 0xFF1E293Bu);
    if (v->progreso > 0) fb_fill_rrect_aa(x + 18, py, (w - 36) * v->progreso / 1000 < 6 ? 6 : (w - 36) * v->progreso / 1000, 6, 3, v->activo ? 0xFF38BDF8u : 0xFF34D399u);
    {   static const char *const F[] = { "", "1/3 \302\267 Buscando equipos", "2/3 \302\267 Nombres", "3/3 \302\267 Servicios", "Listo" };
        char t[220]; t[0] = 0; if (v->activo) { s_cat(t, F[v->fase < 5 ? v->fase : 0], sizeof t); s_cat(t, ": ", sizeof t); } s_cat(t, v->msg, sizeof t);
        if (v->err[0]) s_cpy(t, v->err, sizeof t);
        txr(x + 18, py + 10, 18, t, 11, v->err[0] ? C_ROJO : C_DIM, 0, w - 36); }
    struct fic F; ficha_lay(L, v->n, &F);
    /* lista */
    {   int ly = F.ly, x0 = x;
        fb_fill_rect((uint32_t)(x0 + 18), (uint32_t)(ly - 6), (uint32_t)(w - 36), 1, C_LINE);
        char t[40]; t[0] = 0; s_cat(t, "Equipos (", sizeof t); s_num(t, v->n, sizeof t); s_cat(t, ")", sizeof t); tx(x0 + 18, ly, 24, t, 12, C_TXT, 1);
        if (v->n > F.filas) tx(x0 + w - 18 - tw("rueda para ver m\303\241s", 10, 0), ly, 24, "rueda para ver m\303\241s", 10, C_FAINT, 0);
        int y0 = ly + 30;
        if (g_lscroll > v->n - F.filas) g_lscroll = v->n - F.filas;
        if (g_lscroll < 0) g_lscroll = 0;
        for (int k = 0; k < F.filas && k + g_lscroll < v->n; k++) {
            int i = k + g_lscroll; struct red_disp e; if (!red_disp_lee(i, &e)) break;
            int yy = y0 + k * LH;
            if (i == g_sel) fb_fill_rrect_aa(x0 + 12, yy, w - 24, LH - 2, 8, 0xFF1E293Bu);
            circulo(x0 + 28, yy + LH / 2 - 1, 5, 0xFF000000u | color_clase(e.clase));
            txr(x0 + 42, yy, LH - 2, red_titulo(&e), 12, C_TXT, i == g_sel, w - 42 - 130);
            char ip[20]; red_ip_txt(e.ip, ip, sizeof ip); tx(x0 + w - 18 - tw(ip, 11, 0), yy, LH - 2, ip, 11, C_DIM, 0);
        }
    }
    /* ficha del elegido */
    struct red_disp d; int hay = g_sel >= 0 && red_disp_lee(g_sel, &d);
    int fy = F.y0 - 10;
    fb_fill_rect((uint32_t)(x + 18), (uint32_t)(fy), (uint32_t)(w - 36), 1, C_LINE);
    if (!hay) {
        txc(x, w, fy + 90, 22, "Elige un equipo en el mapa", 13, C_DIM, 1);
        txc(x, w, fy + 114, 20, "o en la lista para ver qu\303\251 es y entrar en \303\251l.", 11, C_FAINT, 0);
    } else {
        uint32_t col = color_clase(d.clase);
        circulo(x + 50, fy + 50, 30, 0x30000000u | col); aro(x + 50, fy + 50, 30, 0xFF000000u | col); icono(d.clase, x + 50, fy + 50, 16, col);
        txr(x + 92, fy + 22, 24, red_titulo(&d), 16, C_TXT, 1, w - 110);
        tx(x + 92, fy + 48, 20, red_clase_nombre(d.clase), 12, col, 1);
        int ry = fy + 92; char t[120], ip[24];
        struct { const char *k; char v[120]; } fila[6]; int nf = 0;
        red_ip_txt(d.ip, ip, sizeof ip); fila[nf].k = "IP"; s_cpy(fila[nf++].v, ip, 120);
        red_mac_txt(d.mac, t, sizeof t); if (d.privada) s_cat(t, "  (privada)", sizeof t); fila[nf].k = "MAC"; s_cpy(fila[nf++].v, t, 120);
        fila[nf].k = "Fabricante"; s_cpy(fila[nf++].v, d.fab ? d.fab : d.privada ? "no se sabe (MAC privada o local)" : "desconocido", 120);
        t[0] = 0; if (d.nombre[0] && !d.yo) { s_cat(t, d.nombre, sizeof t); s_cat(t, "  (", sizeof t); s_cat(t, d.via, sizeof t); s_cat(t, ")", sizeof t); } else s_cat(t, d.yo ? "SOMA" : "no lo dice", sizeof t);
        fila[nf].k = "Nombre en la red"; s_cpy(fila[nf++].v, t, 120);
        t[0] = 0; if (d.yo) s_cat(t, "\342\200\224", sizeof t); else if (d.listo < 3) s_cat(t, "midiendo\342\200\246", sizeof t); else if (d.ping_ms < 0) s_cat(t, "no contesta al ping", sizeof t); else if (d.ping_ms < 1) s_cat(t, "menos de 1 ms", sizeof t); else { s_num(t, d.ping_ms, sizeof t); s_cat(t, " ms", sizeof t); }
        fila[nf].k = "Ping"; s_cpy(fila[nf++].v, t, 120);
        for (int k = 0; k < nf; k++) { tx(x + 18, ry, 20, fila[k].k, 11, C_FAINT, 0); txr(x + 130, ry, 20, fila[k].v, 12, C_TXT, 0, w - 148); ry += 22; }
        /* servicios */
        tx(x + 18, ry + 2, 20, "Servicios", 11, C_FAINT, 0);
        int cx = x + 130, cy = ry + 2, nserv = 0;
        for (int k = 0; k < RED_NPUERTOS; k++) {
            if (!(d.puertos & (1u << k))) continue;
            const char *s = red_puerto_nombre(RED_PUERTOS[k]); int cw = tw(s, 10, 0) + 14;
            if (cx + cw > x + w - 16) { cx = x + 130; cy += 24; }
            if (cy > F.by - 26) break;
            fb_fill_rrect_aa(cx, cy, cw, 20, 10, 0xFF000000u | 0x00172554); txc(cx, cw, cy, 20, s, 10, 0x00BAE6FD, 0); cx += cw + 6; nserv++;
        }
        if (!nserv) tx(x + 130, ry + 2, 20, d.yo ? "este equipo" : d.listo < 3 ? "probando\342\200\246" : "ninguno abierto de los conocidos", 11, C_DIM, 0);
        /* acciones */
        char url[64]; int web = web_de(&d, url, sizeof url);
        boton(x + 18, F.by, F.bw, 34, web ? "Abrir su web" : "Sin web", web ? 1 : -1);
        boton(x + 26 + F.bw, F.by, F.bw, 34, "Volver a probar", d.yo || v->activo ? -1 : 0);
        boton(x + 18, F.by + 42, F.bw, 34, g_edit ? "Cancelar" : "Ponerle nombre", d.yo ? -1 : 0);
        boton(x + 26 + F.bw, F.by + 42, F.bw, 34, "Copiar la IP", 0);
        if (g_edit) {
            tf_render(&g_ta, x + 18, F.ey, w - 36 - 96, 36, 1, "Por ejemplo: Impresora del sal\303\263n", C_TXT);
            boton(x + w - 18 - 88, F.ey, 88, 36, "Guardar", 1);
        }
    }
    if (g_msg[0]) txr(x + 18, L->y + L->h - 14 - 28, 24, g_msg, 11, g_msg_col, 0, w - 36);
}
/* ---------------------------------------------------------------- SOMA_611_CORTAFUEGOS: conexiones y cortafuegos
 * En el sitio del mapa (boton «Conexiones» arriba a la derecha): el interruptor general, cada servicio (todos / red local / nadie),
 * el sigilo y la lista de conexiones TCP abiertas. */
#define CX_FILA 40
static const char *cx_servicio(uint16_t p)
{
    switch (p) { case 80: return "web"; case 443: return "web segura"; case 53: return "DNS"; case 22: return "SSH"; case 993: case 465: case 587: case 143: case 25: return "correo";
                 case 631: return "impresora"; case 8080: case 8087: return "web (local)"; case 123: return "hora"; default: return ""; }
}
static void cx_chip(int x, int y, int w, const char *t, int on, uint32_t col)
{
    fb_fill_rrect_aa(x, y, w, 28, 8, on ? (0xFF000000u | col) : 0xFF162033u);
    fb_stroke_rrect_aa(x, y, w, 28, 8, on ? (0xFF000000u | col) : 0xFF2A3854u);
    txc(x, w, y, 28, t, 12, on ? 0x00081018 : C_DIM, on);
}
static void cx_boton_vista(const struct lay *L) { boton(L->mx + L->mw - 150, L->my + 12, 136, 32, g_conx ? "Ver el mapa" : "Conexiones", 0); }
static void pinta_conx(const struct lay *L)
{
    int x = L->mx, y = L->my, w = L->mw;
    fb_fill_rrect_aa(L->mx, L->my, L->mw, L->mh, 16, 0xFF000000u | 0x000A1222);
    tx(x + 20, y + 12, 32, "Cortafuegos", 18, C_TXT, 1);
    tx(x + 20, y + 42, 18, "Lo que llega de fuera sin haberlo pedido. Lo que sale, y sus respuestas, no se toca.", 11, C_DIM, 0);
    int ry = y + 70, cw = 98;
    char t[96];
    /* interruptor general */
    tx(x + 20, ry, 28, "Todo lo que entra", 13, C_TXT, 1);
    cx_chip(x + w - 20 - 2 * cw - 8, ry, cw, "Seg\xC3\xBAn reglas", !cf_cerrado(), C_VERDE);
    cx_chip(x + w - 20 - cw, ry, cw, "Cortado", cf_cerrado(), C_ROJO);
    ry += CX_FILA;
    static const char *const NS[CF_NSERV] = { "Servidor web (puerto 80)", "Responder al ping" };
    for (int s2 = 0; s2 < CF_NSERV; s2++) {
        t[0] = 0; s_cat(t, NS[s2], sizeof t);
        tx(x + 20, ry, 28, t, 13, cf_cerrado() ? C_FAINT : C_TXT, 0);
        t[0] = 0; s_cat(t, "bloqueados ", sizeof t); s_num(t, (int)cf_bloqueados(s2), sizeof t);
        tx(x + 20 + tw(NS[s2], 13, 0) + 14, ry, 28, t, 11, C_FAINT, 0);
        int r = cf_regla(s2);
        cx_chip(x + w - 20 - 3 * cw - 16, ry, cw, "Todos", r == CF_TODOS, C_AMBAR);
        cx_chip(x + w - 20 - 2 * cw - 8, ry, cw, "Red local", r == CF_LOCAL, C_VERDE);
        cx_chip(x + w - 20 - cw, ry, cw, "Nadie", r == CF_NADIE, C_ROJO);
        ry += CX_FILA;
    }
    tx(x + 20, ry, 28, "Sigilo: no contestar en puertos cerrados", 13, C_TXT, 0);
    t[0] = 0; s_cat(t, "intentos ", sizeof t); s_num(t, (int)cf_bloqueados(CF_NSERV), sizeof t);
    tx(x + 20 + tw("Sigilo: no contestar en puertos cerrados", 13, 0) + 14, ry, 28, t, 11, C_FAINT, 0);
    cx_chip(x + w - 20 - 2 * cw - 8, ry, cw, "S\xC3\xAD", cf_sigilo(), C_VERDE);
    cx_chip(x + w - 20 - cw, ry, cw, "No", !cf_sigilo(), C_AMBAR);
    ry += CX_FILA + 14;
    fb_fill_rect((uint32_t)(x + 20), (uint32_t)ry, (uint32_t)(w - 40), 1, C_LINE);
    struct tcp_info_c l[32]; int n = tcp_lista(l, 32);
    t[0] = 0; s_cat(t, "Conexiones abiertas: ", sizeof t); s_num(t, n, sizeof t);
    tx(x + 20, ry + 10, 28, t, 14, C_TXT, 1);
    ry += 46;
    static const char *const EST[] = { "cerrada", "escucha", "conectando", "abriendo", "abierta", "cerrando", "cerrando", "cerrando", "cerrando", "cerrando" };
    fb_set_clip(x, ry, w, L->my + L->mh - ry - 8);
    for (int i = 0; i < n; i++) {
        int yy = ry + i * 30;
        if (yy > L->my + L->mh - 30) break;
        uint32_t col = l[i].estado == 1 ? C_ACC : l[i].estado == 4 ? C_VERDE : C_DIM;
        fb_fill_rrect_aa(x + 24, yy + 11, 8, 8, 4, 0xFF000000u | col);
        tx(x + 40, yy, 30, EST[l[i].estado < 10 ? l[i].estado : 0], 12, col, 0);
        t[0] = 0; s_cat(t, "puerto ", sizeof t); s_num(t, l[i].puerto_local, sizeof t);
        tx(x + 140, yy, 30, t, 12, C_TXT, 0);
        if (l[i].estado != 1) {
            char ip[20]; red_ip_txt(l[i].ip, ip, sizeof ip);
            t[0] = 0; s_cat(t, l[i].entrante ? "desde " : "con ", sizeof t); s_cat(t, ip, sizeof t); s_cat(t, ":", sizeof t); s_num(t, l[i].puerto_remoto, sizeof t);
            const char *sv = cx_servicio(l[i].entrante ? l[i].puerto_local : l[i].puerto_remoto);
            if (sv[0]) { s_cat(t, "  \xC2\xB7  ", sizeof t); s_cat(t, sv, sizeof t); }
            tx(x + 250, yy, 30, t, 12, C_DIM, 0);
            tx(x + w - 110, yy, 30, l[i].entrante ? "entrante" : "saliente", 11, l[i].entrante ? C_AMBAR : C_FAINT, 0);
        } else tx(x + 250, yy, 30, "esperando conexiones", 12, C_DIM, 0);
    }
    fb_reset_clip();
}
static int click_conx(const struct lay *L, int mx, int my)
{
    int x = L->mx, y = L->my, w = L->mw, cw = 98, ry = y + 70;
    if (my >= ry && my < ry + 28) { if (mx >= x + w - 20 - 2 * cw - 8 && mx < x + w - 20 - cw - 8) cf_pon_cerrado(0); else if (mx >= x + w - 20 - cw && mx < x + w - 20) cf_pon_cerrado(1); return 1; }
    ry += CX_FILA;
    for (int s2 = 0; s2 < CF_NSERV; s2++, ry += CX_FILA) {
        if (my < ry || my >= ry + 28) continue;
        if (mx >= x + w - 20 - 3 * cw - 16 && mx < x + w - 20 - 2 * cw - 16) cf_pon_regla(s2, CF_TODOS);
        else if (mx >= x + w - 20 - 2 * cw - 8 && mx < x + w - 20 - cw - 8) cf_pon_regla(s2, CF_LOCAL);
        else if (mx >= x + w - 20 - cw && mx < x + w - 20) cf_pon_regla(s2, CF_NADIE);
        return 1;
    }
    if (my >= ry && my < ry + 28) { if (mx >= x + w - 20 - 2 * cw - 8 && mx < x + w - 20 - cw - 8) cf_pon_sigilo(1); else if (mx >= x + w - 20 - cw && mx < x + w - 20) cf_pon_sigilo(0); return 1; }
    return 1;
}

void red_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused)
{
    (void)focused;
    if (!g_ini) red_gui_init();
    struct lay L; lay(&L, x, y, w, h);
    fb_fill_rect(x, y, w, h, C_WIN);
    struct red_vista v; red_vista(&v);
    if (g_sel >= v.n) g_sel = -1;
    if (g_conx) pinta_conx(&L); else pinta_mapa(&L, &v);    /* SOMA_611_CORTAFUEGOS */
    cx_boton_vista(&L);
    pinta_panel(&L, &v);
}

/* ---------------------------------------------------------------- raton y teclado */
static int nodo_en(const struct lay *L, int mx, int my)
{
    struct red_vista v; red_vista(&v); int ri = router_de(&v);
    for (int i = 0; i < v.n; i++) {
        int x, y; if (!pos(L, i, v.n, ri, &x, &y)) continue;
        int r = (i == ri ? 34 : 26) + 6;
        if ((mx - x) * (mx - x) + (my - y) * (my - y) <= r * r) return i;
        if (mx > x - 70 && mx < x + 70 && my > y + r && my < y + r + 34) return i;   /* tambien la etiqueta */
    }
    return -1;
}
static void elige(int i) { g_sel = i; g_edit = 0; g_msg[0] = 0; }
int red_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    struct lay L; lay(&L, x, y, w, h); g_ver++;
    struct red_vista v; red_vista(&v);
    if (mx >= L.mx + L.mw - 150 && mx < L.mx + L.mw - 14 && my >= L.my + 12 && my < L.my + 44) { g_conx = !g_conx; return 1; }   /* SOMA_611 */
    if (g_conx && mx < L.px) return click_conx(&L, mx, my);
    if (mx < L.px) { int i = nodo_en(&L, mx, my); elige(i); return 1; }
    int px = L.px, pw = L.pw, top = L.y + 14;
    if (mx >= px + pw - 122 && mx < px + pw - 18 && my >= top + 12 && my < top + 46) {
        if (v.activo) red_cancela(); else { int r = red_escanea(); if (r == -2) { s_cpy(g_msg, "Ya hay un barrido en marcha.", sizeof g_msg); g_msg_col = C_AMBAR; } g_sel = -1; }
        return 1;
    }
    struct fic F; ficha_lay(&L, v.n, &F);
    struct red_disp d; int hay = g_sel >= 0 && red_disp_lee(g_sel, &d);
    if (hay && my >= F.by && my < F.by + 76) {
        int col = mx < px + 18 + F.bw + 4 ? 0 : 1, fila = my >= F.by + 42;
        if (!fila && !col) { char url[64]; if (web_de(&d, url, sizeof url)) { gui_open_browser(url); return 2; } return 1; }
        if (!fila && col) { if (!d.yo && !v.activo) { if (red_repasa(g_sel) == 0) { s_cpy(g_msg, "Probando otra vez sus servicios y el ping\342\200\246", sizeof g_msg); g_msg_col = C_DIM; } } return 1; }
        if (fila && !col) { if (!d.yo) { g_edit = !g_edit; if (g_edit) tf_set(&g_ta, d.alias); } return 1; }
        if (fila && col) { char ip[20]; red_ip_txt(d.ip, ip, sizeof ip); if (clip_set_text(ip, 0) == 0) { s_cpy(g_msg, "IP copiada al portapapeles.", sizeof g_msg); g_msg_col = C_VERDE; } return 1; }
    }
    if (hay && g_edit && my >= F.ey && my < F.ey + 36) {
        if (mx >= px + pw - 18 - 88) { if (red_renombra(g_sel, g_alias) == 0) { s_cpy(g_msg, "Nombre guardado.", sizeof g_msg); g_msg_col = C_VERDE; } g_edit = 0; return 1; }
        if (tf_hit(&g_ta, mx, my)) { tf_press(&g_ta, mx, my, keyboard_shift_held()); return 1; }
    }
    int y0 = F.ly + 30;
    if (my >= y0 && my < y0 + F.filas * LH) { int i = (my - y0) / LH + g_lscroll; if (i >= 0 && i < v.n) elige(i); return 1; }
    return 1;
}
int red_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    struct lay L; lay(&L, x, y, w, h);
    int r = 0;
    if (held && g_edit) r |= tf_drag(&g_ta, mx, my, held);
    int hv = mx < L.px ? nodo_en(&L, mx, my) : -1;
    if (hv != g_hover) { g_hover = hv; r = 1; }
    if (wheel && mx >= L.px) { g_lscroll -= rueda_filas(wheel, 1); /* SOMA_928_RUEDA_UNICA */ r = 1; }
    if (r) g_ver++;
    return r;
}
int red_gui_key(char c)
{
    g_ver++;
    if (g_edit) {
        if (c == 27) { g_edit = 0; return 1; }
        int md = keyboard_last_mods(), ctrl = (md & 1) || keyboard_ctrl_held(), shift = (md & 2) || keyboard_shift_held();
        int r = tf_key(&g_ta, c, ctrl, shift);
        if (r == TF_ENTER) { if (red_renombra(g_sel, g_alias) == 0) { s_cpy(g_msg, "Nombre guardado.", sizeof g_msg); g_msg_col = C_VERDE; } g_edit = 0; }
        return 1;
    }
    if (c == 27) { if (g_sel >= 0) { g_sel = -1; return 1; } return 0; }
    struct red_vista v; red_vista(&v);
    if (c == '\t' || c == 'j') { if (v.n) g_sel = (g_sel + 1) % v.n; return 1; }
    if (c == 'k') { if (v.n) g_sel = g_sel <= 0 ? v.n - 1 : g_sel - 1; return 1; }
    if (c == 'r' || c == 'R') { if (!v.activo) red_escanea(); return 1; }
    if (c == 'c' || c == 'C') { g_conx = !g_conx; return 1; }   /* SOMA_611: Conexiones */
    return 1;
}
int red_gui_clip_op(int op) { g_ver++; if (g_edit) { tf_clip(&g_ta, op); return 1; } return 0; }
