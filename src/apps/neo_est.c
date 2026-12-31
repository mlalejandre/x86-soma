/* SOMA_1411_NEOGEO_ESTUDIO: ver neo_est.h */
#include <stdint.h>
#include <stddef.h>
#include "neo_est.h"
#include "neo_juego.h"
#include "neo_proy.h"
#include "neo_textos.h"
#include "neo_textos.h"
#include "pc_letra8.h"                                                    /* SOMA_1426_NEOGEO_PASOS: las letras de la capa fija de la consola, para el visor */
#include "rueda.h"
#include "fb.h"
#include "web_font.h"
#include "web_img.h"
#include "textfield.h"
#include "selector.h"
#include "clipboard.h"
#include "codeedit.h"
#include "png_enc.h"
#include "mem.h"
#include "fs.h"
#include "exfat.h"
#include "hora.h"
#include "mandos.h"

extern int keyboard_shift_held(void);
extern uint64_t timer_get_uptime_ms(void);
extern int unid_listar(const char *ruta, struct exfat_dirent *out, int max, int *total);
extern int teclado_pulsada(uint8_t c); extern uint8_t teclado_veces(uint8_t c);   /* SOMA_1435_NEOGEO_TECLAS */

#define K_WIN   0x000E1420u
#define K_BAR   0x00161D2Cu
#define K_PANEL 0x00131A27u
#define K_CAJA  0x001B2435u
#define K_CAJA2 0x00243048u
#define K_LINE  0x00273247u
#define K_TXT   0x00E8ECF4u
#define K_DIM   0x008C99AFu
#define K_ACC   0x00F5B83Du          /* el dorado del estudio: lo elegido */
#define K_AZUL  0x0038BDF8u
#define K_OK    0x0034D399u
#define K_ERR   0x00F87171u
#define K_AVI   0x00FBBF24u
#define ALTO_BAR 50

/* ---------------------------------------------------------------- textos */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, uint32_t max) { uint32_t i = sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max) d[i] = 0; }
static void cpy(char *d, const char *s, uint32_t max) { if (!max) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, uint32_t max, int64_t v) { char t[24]; int n = 0; if (v < 0) { cat(d, "-", max); v = -v; } do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static void hex(char *d, uint32_t max, uint32_t v, int c) { char r[12]; for (int i = 0; i < c; i++) { int q = (int)(v >> (4 * (c - 1 - i)) & 15); r[i] = (char)(q < 10 ? '0' + q : 'A' + q - 10); } r[c] = 0; cat(d, r, max); }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int empieza(const char *s, const char *c) { while (*c && *s == *c) { s++; c++; } return !*c; }
static int acaba(const char *s, const char *e) { uint32_t a = sl(s), b = sl(e); return b <= a && igual(s + a - b, e); }
static const char *salta(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
static int cifra(char c) { return c >= '0' && c <= '9'; }
static int entero(const char **ps, int *v) { const char *p = salta(*ps); int s = 1, n = 0, k = 0; if (*p == '-') { s = -1; p++; } while (cifra(*p)) { if (n < 100000000) n = n * 10 + (*p - '0'); p++; k++; } if (!k) return 0; *v = s * n; *ps = p; return 1; }
static int centesimas(const char *t, int *v)                              /* "1.5" -> 150 */
{
    const char *p = salta(t); int s = 1, n = 0, k = 0, d = 10; if (*p == '-') { s = -1; p++; }
    while (cifra(*p)) { if (n < 1000000) n = n * 10 + (*p - '0'); p++; k++; }
    n *= 100;
    if (*p == '.' || *p == ',') { p++; while (cifra(*p)) { n += (*p - '0') * d; d /= 10; p++; k++; } }
    *v = s * n; return k > 0;
}
static void pon_cent(char *d, uint32_t max, int v) { if (v < 0) { cat(d, "-", max); v = -v; } num(d, max, v / 100); if (v % 100) { char t[4] = { '.', (char)('0' + v / 10 % 10), v % 10 ? (char)('0' + v % 10) : 0, 0 }; cat(d, t, max); } }
static uint32_t suma_h(uint32_t h, const uint8_t *p, uint32_t n) { while (n--) { h ^= *p++; h *= 16777619u; } return h; }

/* ---------------------------------------------------------------- el estado */
enum { P_INICIO, P_PROY };
enum { N_NADA, N_TIT, N_JUEGO, N_NIVEL, N_PERS, N_EFECTOS, N_INSTR, N_CANCION, N_DIB, N_COD, N_ESCENA, N_TEXTOS, N_CRED };   /* las tres ultimas, SOMA_1416_NEOGEO_HISTORIA */
struct nodo { uint8_t tipo; uint8_t mini; int16_t i; char n[48], ruta[96]; };
static int g_init, g_pant, g_vista = 1, g_foco_juego, g_grande;
static uint32_t g_ver = 1;
static char g_carpeta[200], g_nombre[96];                                /* la carpeta del proyecto y su nombre en el disco */
static struct nodo g_no[420]; static int g_nno, g_arbol_mal = 1;
static struct nodo g_sel; static int g_pest, g_izq_desp, g_izq_alto, g_izq_ver;
static struct nj_estado g_j; static uint32_t g_j_seq;
static char g_msg[260]; static uint64_t g_msg_t; static int g_msg_mal;
static int g_x, g_y, g_w, g_h, g_mx = -1, g_my = -1, g_pulsado;
struct rc { int x, y, w, h; };
static struct rc g_rizq, g_rcen, g_rder, g_rins, g_rjuego, g_red;       /* g_red: el editor de en medio */
static int en(const struct rc *r, int x, int y) { return r->w > 0 && x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }
static uint64_t ahora(void) { return timer_get_uptime_ms(); }
static void avisa_(const char *a, const char *b, int mal) { g_msg[0] = 0; cat(g_msg, a, sizeof g_msg); cat(g_msg, b, sizeof g_msg); g_msg_t = ahora(); g_msg_mal = mal; g_ver++; }
static void avisa(const char *a) { avisa_(a, "", 0); }

/* ---------------------------------------------------------------- pintar */
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) fb_fill_rect_alpha(x, y, w, h, 0xFF000000u | c); }
static void rr(int x, int y, int w, int h, int r, uint32_t c) { if (w > 0 && h > 0) fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
static void borde(int x, int y, int w, int h, int r, uint32_t c) { fb_stroke_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
static int tw(const char *s, int px, int fl) { return wf_width(s, sl(s), wf_ui_px(px), fl); }
static void txn(int x, int top, int h, const char *s, uint32_t n, int px, uint32_t c, int fl) { int p = wf_ui_px(px); wf_draw(x, top + (h + p * 72 / 100) / 2, s, n, p, c, fl, 255); }
static void tx(int x, int top, int h, const char *s, int px, uint32_t c, int fl) { txn(x, top, h, s, sl(s), px, c, fl); }
static void txc(int x, int top, int w, int h, const char *s, int px, uint32_t c, int fl)   /* que quepa en w, con puntos si no */
{
    if (w <= 0) return;
    if (tw(s, px, fl) <= w) { tx(x, top, h, s, px, c, fl); return; }
    char t[260]; cpy(t, s, sizeof t - 4); uint32_t n = sl(t);
    while (n) { do n--; while (n && ((uint8_t)t[n] & 0xC0) == 0x80); t[n] = 0; cat(t, "\342\200\246", sizeof t); if (tw(t, px, fl) <= w) break; t[n] = 0; }
    tx(x, top, h, t, px, c, fl);
}
static void txcen(int x, int top, int w, int h, const char *s, int px, uint32_t c, int fl) { int a = tw(s, px, fl); if (a > w) txc(x, top, w, h, s, px, c, fl); else tx(x + (w - a) / 2, top, h, s, px, c, fl); }
static int parrafo(int x, int y, int w, int lh, const char *s, int px, uint32_t c, int max)   /* con saltos de linea; devuelve las que ocupa */
{
    int l = 0;
    while (*s && l < max) {
        while (*s == ' ') s++;
        uint32_t k = 0, u = 0; while (s[k] && s[k] != '\n') { if (s[k] == ' ') { if (wf_width(s, k, wf_ui_px(px), 0) > w) break; u = k; } k++; }
        if (s[k] && s[k] != '\n') k = u ? u : k; else if (wf_width(s, k, wf_ui_px(px), 0) > w && u) k = u;
        txn(x, y + l * lh, lh, s, k, px, c, 0); l++; s += k; if (*s == '\n') s++;
    }
    return l;
}
static void lin(int x0, int y0, int x1, int y1, int w16, uint32_t c) { fb_line_aa(x0, y0, x1, y1, w16, 0xFF000000u | c); }
enum { I_NADA, I_PLAY, I_PAUSA, I_REPITE, I_ATRAS, I_PASO, I_REINI, I_SON, I_MUDO, I_MAS, I_DES, I_REH, I_BORRA, I_COPIA, I_CASA, I_GRANDE, I_NIVEL, I_PERS, I_NOTA, I_IMG, I_COD, I_OJO, I_AVISO, I_BIEN, I_CIERRA, I_ENGR, I_LAPIZ, I_GOMA, I_CUBO, I_CUENTA, I_SELEC, I_ABAJO, I_CART, I_IA, I_FLECHA, I_ARRIBA, I_MANO, I_LINEA, I_RECT, I_CAJA, I_REJ, I_ZMAS, I_ZMENOS, I_ESC, I_LETRA, I_LISTA, I_ESPH, I_ESPV, I_SIM, I_CAPAS };
static void ico(int x, int y, int t, int id, uint32_t c)                  /* en un cuadrado de t puntos; dibujados sobre 24 */
{
#define P(v) ((v) * t * 16 / 24)
#define L(a, b, d, e) lin(x * 16 + P(a), y * 16 + P(b), x * 16 + P(d), y * 16 + P(e), P(2) < 24 ? 24 : P(2), c)
#define RE(a, b, d, e) rect(x + (a) * t / 24, y + (b) * t / 24, ((d) * t + 23) / 24, ((e) * t + 23) / 24, c)
    switch (id) {
    case I_PLAY: { int h = t * 16 / 24, x0 = x + t * 7 / 24, y0 = y + (t - h) / 2; for (int i = 0; i < h; i++) { int d = i < h / 2 ? i : h - 1 - i; rect(x0, y0 + i, 2 + d * 2 * 13 / 16, 1, c); } break; }
    case I_PAUSA: RE(6, 5, 4, 14); RE(14, 5, 4, 14); break;
    case I_PASO: { int h = t * 14 / 24, x0 = x + t * 5 / 24, y0 = y + (t - h) / 2; for (int i = 0; i < h; i++) { int d = i < h / 2 ? i : h - 1 - i; rect(x0, y0 + i, 1 + d * 3 / 2, 1, c); } RE(16, 5, 3, 14); break; }
    case I_REINI: L(6, 5, 6, 11); L(6, 11, 12, 11); L(6, 11, 9, 7); L(9, 7, 14, 6); L(14, 6, 18, 9); L(18, 9, 19, 14); L(19, 14, 16, 18); L(16, 18, 11, 19); L(11, 19, 7, 16); break;
    case I_REPITE: L(5, 8, 19, 8); L(19, 8, 15, 4); L(19, 8, 15, 12); L(19, 16, 5, 16); L(5, 16, 9, 12); L(5, 16, 9, 20); break;
    case I_ATRAS: L(12, 5, 5, 12); L(5, 12, 12, 19); L(20, 5, 13, 12); L(13, 12, 20, 19); break;
    case I_SON: case I_MUDO: RE(3, 9, 5, 6); L(8, 9, 12, 5); L(12, 5, 12, 19); L(12, 19, 8, 15); if (id == I_SON) { L(15, 9, 16, 12); L(16, 12, 15, 15); L(18, 6, 20, 12); L(20, 12, 18, 18); } else { L(15, 9, 21, 15); L(21, 9, 15, 15); } break;
    case I_MAS: L(12, 5, 12, 19); L(5, 12, 19, 12); break;
    case I_DES: L(8, 4, 4, 8); L(4, 8, 8, 12); L(4, 8, 15, 8); L(15, 8, 19, 11); L(19, 11, 19, 15); L(19, 15, 15, 18); L(15, 18, 8, 18); break;
    case I_REH: L(16, 4, 20, 8); L(20, 8, 16, 12); L(20, 8, 9, 8); L(9, 8, 5, 11); L(5, 11, 5, 15); L(5, 15, 9, 18); L(9, 18, 16, 18); break;
    case I_BORRA: L(4, 7, 20, 7); L(9, 4, 15, 4); L(6, 7, 7, 20); L(7, 20, 17, 20); L(17, 20, 18, 7); L(10, 10, 10, 17); L(14, 10, 14, 17); break;
    case I_COPIA: L(8, 4, 19, 4); L(19, 4, 19, 16); L(5, 8, 15, 8); L(15, 8, 15, 20); L(15, 20, 5, 20); L(5, 20, 5, 8); break;
    case I_CASA: L(4, 12, 12, 4); L(12, 4, 20, 12); L(6, 11, 6, 20); L(6, 20, 18, 20); L(18, 20, 18, 11); break;
    case I_GRANDE: L(4, 9, 4, 4); L(4, 4, 9, 4); L(15, 4, 20, 4); L(20, 4, 20, 9); L(20, 15, 20, 20); L(20, 20, 15, 20); L(9, 20, 4, 20); L(4, 20, 4, 15); break;
    case I_NIVEL: L(3, 19, 21, 19); L(3, 15, 8, 15); L(8, 15, 8, 19); L(12, 11, 20, 11); L(5, 6, 9, 6); break;
    case I_PERS: L(12, 4, 9, 7); L(9, 7, 12, 10); L(12, 10, 15, 7); L(15, 7, 12, 4); L(12, 10, 12, 16); L(7, 12, 17, 12); L(12, 16, 8, 21); L(12, 16, 16, 21); break;
    case I_NOTA: L(9, 18, 9, 5); L(9, 5, 19, 4); L(19, 4, 19, 16); RE(5, 16, 5, 4); RE(15, 14, 5, 4); break;
    case I_IMG: L(4, 5, 20, 5); L(20, 5, 20, 19); L(20, 19, 4, 19); L(4, 19, 4, 5); L(5, 17, 10, 11); L(10, 11, 14, 15); L(14, 15, 16, 13); L(16, 13, 19, 16); break;
    case I_COD: L(8, 6, 3, 12); L(3, 12, 8, 18); L(16, 6, 21, 12); L(21, 12, 16, 18); L(13, 5, 11, 19); break;
    case I_OJO: L(3, 12, 8, 7); L(8, 7, 16, 7); L(16, 7, 21, 12); L(21, 12, 16, 17); L(16, 17, 8, 17); L(8, 17, 3, 12); RE(10, 10, 4, 4); break;
    case I_AVISO: L(12, 4, 3, 20); L(3, 20, 21, 20); L(21, 20, 12, 4); L(12, 10, 12, 14); RE(11, 16, 2, 2); break;
    case I_BIEN: L(5, 13, 10, 18); L(10, 18, 19, 6); break;
    case I_CIERRA: L(6, 6, 18, 18); L(18, 6, 6, 18); break;
    case I_ENGR: L(4, 7, 20, 7); L(4, 12, 20, 12); L(4, 17, 20, 17); RE(8, 5, 3, 5); RE(14, 10, 3, 5); RE(7, 15, 3, 5); break;
    case I_LAPIZ: L(5, 19, 7, 14); L(7, 14, 16, 5); L(16, 5, 19, 8); L(19, 8, 10, 17); L(10, 17, 5, 19); break;
    case I_GOMA: L(4, 15, 13, 6); L(13, 6, 19, 12); L(19, 12, 12, 19); L(12, 19, 8, 19); L(8, 19, 4, 15); L(9, 10, 15, 16); break;
    case I_CUBO: L(4, 12, 12, 4); L(12, 4, 19, 11); L(19, 11, 11, 19); L(11, 19, 4, 12); L(6, 12, 17, 12); RE(19, 15, 2, 4); break;
    case I_CUENTA: L(13, 7, 17, 11); L(14, 10, 6, 18); L(6, 18, 5, 19); L(11, 9, 5, 15); L(5, 15, 5, 19); L(15, 9, 19, 5); break;
    case I_SELEC: for (int i = 4; i < 20; i += 5) { L(i, 5, i + 2, 5); L(i, 19, i + 2, 19); L(4, i + 1, 4, i + 3); L(20, i + 1, 20, i + 3); } break;
    case I_ABAJO: L(6, 9, 12, 15); L(12, 15, 18, 9); break;
    case I_ARRIBA: L(6, 15, 12, 9); L(12, 9, 18, 15); break;
    case I_CART: L(4, 4, 20, 4); L(20, 4, 20, 20); L(20, 20, 4, 20); L(4, 20, 4, 4); L(8, 8, 16, 8); L(8, 8, 8, 13); L(16, 8, 16, 13); L(8, 13, 16, 13); L(9, 17, 9, 20); L(12, 17, 12, 20); L(15, 17, 15, 20); break;
    case I_IA: L(12, 3, 14, 10); L(14, 10, 21, 12); L(21, 12, 14, 14); L(14, 14, 12, 21); L(12, 21, 10, 14); L(10, 14, 3, 12); L(3, 12, 10, 10); L(10, 10, 12, 3); break;
    case I_FLECHA: L(6, 4, 6, 18); L(6, 4, 17, 14); L(6, 18, 10, 14); L(10, 14, 17, 14); break;
    case I_MANO: L(12, 3, 12, 21); L(3, 12, 21, 12); L(12, 3, 9, 6); L(12, 3, 15, 6); L(12, 21, 9, 18); L(12, 21, 15, 18); L(3, 12, 6, 9); L(3, 12, 6, 15); L(21, 12, 18, 9); L(21, 12, 18, 15); break;
    case I_LINEA: L(5, 19, 19, 5); RE(3, 17, 4, 4); RE(17, 3, 4, 4); break;
    case I_RECT: L(4, 6, 20, 6); L(20, 6, 20, 18); L(20, 18, 4, 18); L(4, 18, 4, 6); break;
    case I_CAJA: L(4, 6, 20, 6); L(20, 6, 20, 18); L(20, 18, 4, 18); L(4, 18, 4, 6); RE(2, 4, 4, 4); RE(18, 4, 4, 4); RE(2, 16, 4, 4); RE(18, 16, 4, 4); break;
    case I_REJ: L(4, 9, 20, 9); L(4, 15, 20, 15); L(9, 4, 9, 20); L(15, 4, 15, 20); break;
    case I_ESPH: L(12, 3, 12, 21); L(9, 6, 9, 18); L(9, 18, 3, 18); L(3, 18, 9, 6); L(15, 6, 15, 18); L(15, 18, 21, 18); L(21, 18, 15, 6); break;   /* SOMA_1413 */
    case I_ESPV: L(3, 12, 21, 12); L(6, 9, 18, 9); L(18, 9, 18, 3); L(18, 3, 6, 9); L(6, 15, 18, 15); L(18, 15, 18, 21); L(18, 21, 6, 15); break;
    case I_SIM: L(12, 3, 12, 6); L(12, 9, 12, 12); L(12, 15, 12, 18); L(9, 7, 4, 12); L(4, 12, 9, 17); L(15, 7, 20, 12); L(20, 12, 15, 17); break;
    case I_CAPAS: L(4, 9, 14, 9); L(14, 9, 14, 20); L(14, 20, 4, 20); L(4, 20, 4, 9); L(9, 5, 19, 5); L(19, 5, 19, 16); L(8, 13, 10, 13); L(8, 16, 10, 16); break;
    case I_ZMAS: case I_ZMENOS: L(10, 4, 5, 7); L(5, 7, 5, 13); L(5, 13, 10, 16); L(10, 16, 15, 13); L(15, 13, 15, 7); L(15, 7, 10, 4); L(14, 14, 20, 20); L(8, 10, 12, 10); if (id == I_ZMAS) L(10, 8, 10, 12); break;
    case I_ESC: L(3, 5, 21, 5); L(21, 5, 21, 19); L(21, 19, 3, 19); L(3, 19, 3, 5); L(6, 14, 18, 14); L(6, 16, 14, 16); break;   /* SOMA_1416 */
    case I_LETRA: L(5, 19, 11, 5); L(11, 5, 13, 5); L(13, 5, 19, 19); L(8, 14, 16, 14); break;
    case I_LISTA: L(9, 6, 20, 6); L(9, 12, 20, 12); L(9, 18, 20, 18); RE(4, 5, 2, 2); RE(4, 11, 2, 2); RE(4, 17, 2, 2); break;
    default: break;
    }
#undef L
#undef RE
#undef P
}

/* ---------------------------------------------------------------- lo que se puede pulsar */
struct zona { int x, y, w, h, a, v; };
static struct zona g_z[900]; static int g_nz, g_nz_pop;                   /* desde g_nz_pop: lo que esta encima (menus y cuadros) */
static struct rc g_corte;                                                 /* las zonas, solo dentro de aqui */
static int g_foco_z = -1;                                                 /* con el mando: la zona elegida */
static int g_bajo_a, g_bajo_v;                                            /* la que hay bajo el raton */
static const char *g_ayuda;                                               /* y lo que hace */
static void zona(int x, int y, int w, int h, int a, int v)
{
    if (g_corte.w) { int x1 = x + w, y1 = y + h; if (x < g_corte.x) x = g_corte.x; if (y < g_corte.y) y = g_corte.y; if (x1 > g_corte.x + g_corte.w) x1 = g_corte.x + g_corte.w; if (y1 > g_corte.y + g_corte.h) y1 = g_corte.y + g_corte.h; w = x1 - x; h = y1 - y; }
    if (w <= 0 || h <= 0 || g_nz >= (int)(sizeof g_z / sizeof g_z[0])) return;
    struct zona *z = &g_z[g_nz++]; z->x = x; z->y = y; z->w = w; z->h = h; z->a = a; z->v = v;
}
static int bajo(int a, int v) { return g_bajo_a == a && g_bajo_v == v; }
static void corta(int x, int y, int w, int h) { fb_set_clip(x, y, w, h); g_corte.x = x; g_corte.y = y; g_corte.w = w; g_corte.h = h; }
static void corta_no(void) { fb_reset_clip(); g_corte.w = 0; }
/* un boton: icono, texto o los dos. Devuelve lo que mide */
static int boton(int x, int y, int w, int h, int ic, const char *t, int on, int a, int v, const char *ayuda)
{
    int an = w ? w : (ic ? h : 10) + (t ? tw(t, 13, on == 2 ? WF_BOLD : 0) + (ic ? 8 : 12) : 0), b = bajo(a, v);
    uint32_t f = on == 2 ? K_ACC : on ? K_CAJA2 : K_CAJA, c = on == 2 ? 0x00141414u : on == -1 ? 0x00526075u : K_TXT;
    if (b && on != -1) f = on == 2 ? 0x00FFCB5Cu : 0x002D3B57u;
    rr(x, y, an, h, 7, f); if (on == 1) borde(x, y, an, h, 7, K_ACC);
    int ti = t ? tw(t, 13, on == 2 ? WF_BOLD : 0) : 0, tot = (ic ? h - 12 : 0) + (t && ic ? 6 : 0) + ti, xx = x + (an - tot) / 2; if (xx < x + 5) xx = x + 5;
    if (ic) { ico(xx, y + 6, h - 12, ic, c); xx += h - 12 + 6; }
    if (t) txc(xx, y, x + an - xx - 4, h, t, 13, c, on == 2 ? WF_BOLD : 0);
    if (on != -1) zona(x, y, an, h, a, v);
    if (b && ayuda) g_ayuda = ayuda;
    return an;
}
/* SOMA_1434_NEOGEO_DESMONTADO: g_desm: el proyecto es un juego desmontado; g_dcam: sus dibujos y muestras que han cambiado y no estan en ningun montaje (g_dcam_va, en el de ahora) */
static int g_desm, g_dcam_todo, g_dtod_va; static char g_dcam[3000], g_dcam_va[3000]; static void des_cambia(const char *ruta); static void des_antes(void); static void des_montado(void);
#include "neo_est_doc.inc"
struct img; static struct img *fig_im(void); static void fig_guarda(const uint32_t *px, int w, int h, uint32_t etq); static int fig_es(const char *ruta); static int fig_colores(uint32_t *o, int max);
#include "neo_est_img.inc"

/* ---------------------------------------------------------------- lo que se elige */
enum { A_NADA, A_NODO, A_ANADE, A_VISTA, A_PEST, A_JUGAR, A_JUGAR_NIVEL, A_PAUSA, A_PASO, A_REPITE, A_REINI, A_SONIDO, A_GRANDE, A_TIEMPO, A_JUEGO, A_DES, A_REH, A_CASA,
       A_BARRA, A_MENU, A_POP, A_POP_CIERRA, A_SINO, A_TEXTO, A_DLG_OK, A_DLG_NO, A_DLG_NADA, A_ERROR, A_PROY, A_PROY_MENU, A_PLANT, A_NUEVO_NOM, A_NUEVO, A_BORRA, A_COPIA, A_RENOM, A_EDITOR,
       A_CARTUCHO, A_EXPORTA, A_ERR_CIERRA, A_ANIM, A_ABRE_CARPETA, A_SUBE, A_BAJA_N,
       A_HMAPA, A_MVER, A_MZOOM, A_MCOSA, A_MTIPO, A_MTAM, A_MEDITA, A_ZONA, /* SOMA_1427_NEOGEO_ZONAS */   /* SOMA_1412_NEOGEO_NIVELES */
       A_HPIX, A_PIX, A_PCOLOR, A_PRGB, A_CUADRO, A_APARA, A_AUNA, A_APASO, A_ATIEMPO, A_AQUITA, A_AMAS, A_ADIBUJO, A_ADIB, A_ACAJA, A_ASON /* SOMA_1442_NEOGEO_PISADAS */, A_MR, A_MRO,   /* SOMA_1413_NEOGEO_DIBUJO */
       A_SONID, A_CTEMPO, A_COCT, A_CORD, A_CPAT, A_CMUDO, A_CVOL, A_CINS, A_CCANAL, A_TECLA, A_ESEL, A_ETOCA, A_ECLASE, A_EINS, A_ESOR, A_EVAL, A_EOP, A_ISEL, A_IOPER, A_IOP,
       A_HPAG, A_HOP, A_HIMG, A_HTXT, A_IDI, A_HCEL, A_HQUITA,
       A_PRU, A_PRC, A_PRVE, A_CMP, /* SOMA_1430_NEOGEO_COMPARA */ A_PRSEL, A_PR1, A_PRV, A_PRD, A_PRQ, A_IA, A_DEPF, A_DEPB, A_DEPV, A_DEPP, A_DEPS, A_DEPW, A_DEPQ, A_VIDQ, A_VIDS, A_VIDI, A_VIDP, A_VIDE, /* SOMA_1426_NEOGEO_PASOS */ A_LISTA, A_COPG, A_COPV, A_COPB, A_CURSO, A_GOL, A_GOLE, A_BUS, A_BUSR, A_BUSM, A_SUG };   /* SOMA_1417_NEOGEO_PRUEBAS */
         /* SOMA_1416_NEOGEO_HISTORIA */
         /* SOMA_1414_NEOGEO_MUSICA */
static int g_pr_ver, g_ref_hay = -1;                                      /* SOMA_1430_NEOGEO_COMPARA: neo_est_pru.inc */
enum { M_JUGAR = 1, M_VIVO, M_EXPORTA, M_NIVEL, M_SONIDO, M_PRUEBA };                         /* para que se monta */
static int g_monta, g_monta_luego, g_listo; static uint32_t g_monta_ms, g_monta_tam, g_monta_ins, g_monta_avi;
static int g_dep_foco; static void dep_otra(void);                       /* SOMA_1419_NEOGEO_DEPURADOR */
static int g_ia_ver, g_ia_foco; static void pinta_ia(int x, int y, int w, int h); static void ia_cierra(void);   /* SOMA_1418_NEOGEO_IA */
static int g_pct; static char g_prueba_g[32]; static uint32_t g_dir_graba, g_dir_grabn, g_dir_grabsi;      /* SOMA_1417: la partida guardada que se esta viendo; y donde apunta el motor lo que se juega */
static char g_prueba_l[32];                                             /* SOMA_1437_NEOGEO_GOLPES: con quien se entrena */
static char g_prueba_e[32]; static int g_hidi, g_hsel, g_hdesp, g_idi[MAX_IDI], g_nidi; static void idi_lee(void); static int z_de(int a, int v); static int limpio(const char *t, char *o, uint32_t cap);                             /* SOMA_1416: la escena que se esta probando; y el idioma que se ve */
static char g_prueba_n[32]; static int g_prueba_x = -1, g_prueba_y;        /* el nivel en el que empieza lo que esta en marcha */
static uint32_t g_sim; static char g_err_t[8][220]; static int g_nerr;     /* los simbolos del programa en marcha; los errores del ultimo montaje */
static uint8_t *g_ram; static uint32_t g_dir_nivel, g_dir_jug, g_dir_rehaz, g_dir_sala, g_dir_pide, g_dir_npide;
static int g_anim; static uint64_t g_t0;                                   /* la animacion que se ve */

static int hay_proy(void) { return g_pant == P_PROY; }
/* donde esta un nombre del programa ($100000...), o 0 */
static uint32_t simbolo(const char *t, const char *n)
{
    uint32_t L = sl(n);
    for (const char *p = t; p && *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if ((uint32_t)(e - p) > L && e[-(int)L - 1] == ' ') { uint32_t i = 0; while (i < L && e[(int)i - (int)L] == n[i]) i++; if (i == L) { uint32_t v = 0; for (int k = 0; k < 8 && p[k] != ' '; k++) { int c = p[k]; v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; } }
        p = *e ? e + 1 : e;
    }
    return 0;
}
static char *lee_salida(const char *rel, uint32_t *n) { char r[320]; completa(r, sizeof r, rel); uint32_t k = 0; char *t = vfs_size(r) > 0 ? vfs_read_alloc(r, &k) : 0; if (!t) return 0; char *o = (char *)kmalloc(k + 1); if (o) { memcpy(o, t, k); o[k] = 0; } kfree(t); if (n) *n = k; return o; }
/* SOMA_1422_NEOGEO_LINEAS: cielos hechos */
static const char *const CIELOS[][2] = { { "mediodia", "6 14 28 22 28 31" }, { "atardecer", "8 6 18 31 18 10" }, { "amanecer", "10 12 24 31 22 22" }, { "noche", "0 0 6 6 10 20" }, { "tormenta", "6 7 9 14 15 18" }, { "espacio", "0 0 2 8 2 14" }, { "bajo el mar", "4 16 24 0 3 12" }, { "infierno", "6 0 2 28 8 2" } };
#define N_CIELOS ((int)(sizeof CIELOS / sizeof CIELOS[0]))
static int g_sala, g_toca, g_can_de, g_tocar_al_montar; static uint32_t g_can_mudos; static char g_can_n[32];   /* SOMA_1414: neo_est_son.inc */
static void cur_hecho(int i); static int g_cur_leido, g_cop_leidas;       /* SOMA_1422: neo_est_cop.inc */
static void son_montado(void); static void son_antes_de_montar(void);
static void prueba_escribe(void)                                          /* salida/prueba.txt: lo lee neo_dat.c al montar */
{
    char t[120] = "vivo\n", r[320]; if (g_prueba_n[0]) { cat(t, "nivel ", sizeof t); cat(t, g_prueba_n, sizeof t); cat(t, "\n", sizeof t); if (g_prueba_x >= 0) { cat(t, "sitio ", sizeof t); num(t, sizeof t, g_prueba_x); cat(t, " ", sizeof t); num(t, sizeof t, g_prueba_y); cat(t, "\n", sizeof t); } }
    if (g_prueba_e[0]) { cat(t, "escena ", sizeof t); cat(t, g_prueba_e, sizeof t); cat(t, "\n", sizeof t); }
    if (g_prueba_l[0]) { cat(t, "entrena ", sizeof t); cat(t, g_prueba_l, sizeof t); cat(t, "\n", sizeof t); }
    if (g_prueba_g[0]) { cat(t, "guion ", sizeof t); cat(t, g_prueba_g, sizeof t); cat(t, "\n", sizeof t); }
    if (g_sala) { cat(t, "sonido\n", sizeof t); if (g_toca && g_can_n[0]) { cat(t, "cancion ", sizeof t); cat(t, g_can_n, sizeof t); cat(t, " ", sizeof t); num(t, sizeof t, g_can_de); cat(t, " ", sizeof t); num(t, sizeof t, (int64_t)g_can_mudos); cat(t, "\n", sizeof t); } }
    completa(r, sizeof r, "salida"); (void)vfs_unid_mkdir(r); completa(r, sizeof r, "salida/prueba.txt"); (void)vfs_write(r, t, sl(t));
}
static void texto_cierra(void); static uint32_t g_ce_ver;                  /* del archivo que tiene el editor de textos */
static void monta(int para)
{
    if (!hay_proy()) return;
    if (g_monta) { if (!g_monta_luego || para == M_JUGAR || para == M_NIVEL) g_monta_luego = para; return; }
    texto_cierra(); vuelca(1); if (g_desm) des_antes(); else if (para != M_EXPORTA) { son_antes_de_montar(); prueba_escribe(); }   /* SOMA_1434 */
    if (!nj_trabaja(para == M_EXPORTA ? 5 : 4, g_carpeta, g_nombre, 0)) { g_monta_luego = para; return; }
    g_monta = para; g_cambio = 0; g_ver++;
}
static uint32_t g_ult_n;
static void empieza_a_jugar(int para) { g_ult_n = 0; g_sala = 0; g_toca = 0; g_foco_juego = 1; g_listo = 0; monta(para); }
/* por donde va la partida: que nivel y donde esta el jugador */
static int donde_va(char *niv, uint32_t cap, int *x, int *y)
{
    if (!g_ram) g_ram = (uint8_t *)kmalloc(65536);
    if (!g_ram || !g_dir_nivel || !nj_ram(g_ram)) return 0;
    lee_lista("niveles", &g_lni); int i = g_ram[g_dir_nivel & 0xFFFF]; if (i >= g_lni.k) return 0;
    cpy(niv, g_lni.n[i], cap); *x = -1; *y = 0;
    uint32_t q = g_dir_jug & 0xFFFF, p = q < 65532 ? (uint32_t)g_ram[q + 1] << 16 | (uint32_t)g_ram[q + 2] << 8 | g_ram[q + 3] : 0;
    if (p >= 0x100000 && p < 0x10FF00) { const uint8_t *a = g_ram + (p & 0xFFFF); if (a[0]) { *x = (int16_t)(a[8] << 8 | a[9]); *y = (int16_t)(a[12] << 8 | a[13]); if (*x < 0) *x = -1; } }
    return 1;
}
static void lee_errores(void)
{
    uint32_t n = 0; char *t = lee_salida("salida/errores.txt", &n); g_nerr = 0; if (!t) return;
    for (char *p = t; *p && g_nerr < 8; ) { char *e = p; while (*e && *e != '\n') e++; char c = *e; *e = 0; if (*p) cpy(g_err_t[g_nerr++], p, sizeof g_err_t[0]); p = c ? e + 1 : e; }
    kfree(t);
}
/* si cambian de sitio las cosas del programa y de la memoria, la partida no vale. Los nombres del Z80 y de las voces no cuentan: con otro sonido, se reinicia */
static uint32_t suma_sim(const char *t)
{
    uint32_t h = 2166136261u;
    for (const char *p = t; *p; ) { const char *e = p; while (*e && *e != '\n') e++; const char *s = p; while (s < e && *s != ' ') s++; if (!(e - s > 2 && (s[1] == 'm' || s[1] == 'v'))) h = suma_h(h, (const uint8_t *)p, (uint32_t)(e - p)); p = *e ? e + 1 : e; }
    return h;
}
static uint32_t g_sim_son;
static void pru_acaba(const struct nj_res *r);
static void monta_acaba(const struct nj_res *r)
{
    int para = g_monta; g_monta = 0; g_ver++; if (para == M_PRUEBA) { if (!r->r) cur_hecho(7); pru_acaba(r); return; } fi_olvida("salida/informe.txt"); fi_olvida("salida/errores.txt"); fi_olvida("salida/indice.txt"); fi_olvida("salida/generado.asm");
    if (r->r) { lee_errores(); if (!g_nerr) { cpy(g_err_t[0], r->err[0] ? r->err : "No se pudo montar.", sizeof g_err_t[0]); g_nerr = 1; } if (para != M_VIVO) g_foco_juego = 0; g_monta_luego = 0; return; }
    des_montado(); g_nerr = 0; g_monta_ms = r->ms; g_monta_tam = r->tam; g_monta_ins = r->instrucciones; g_monta_avi = r->avisos;
    if (para == M_EXPORTA) { cur_hecho(9); avisa("Exportado: salida/juego.neo y, en salida/chips, un archivo por chip."); return; }
    char neo[320]; completa(neo, sizeof neo, NEO_PROY_NEO); uint32_t n = 0; char *t = lee_salida("salida/simbolos.txt", &n); uint32_t h = t ? suma_sim(t) : 0;
    char *sa = lee_salida("salida/sonido.asm", &n); uint32_t hs = sa ? suma_h(2166136261u, (const uint8_t *)sa, n) : 0; int son = hs != g_sim_son; if (sa) kfree(sa);
    uint32_t jn = 0; char *ju = 0; (void)jn; (void)ju;
    nj_estado(&g_j); int marcha = g_j.puesto && (g_j.jugando || g_j.cargando);
    if (para == M_VIVO && marcha && g_sala && h != g_sim) { if (t) kfree(t); g_sim = 0; g_tocar_al_montar |= g_toca; monta(M_SONIDO); return; }
    if (para == M_VIVO && marcha && h == g_sim) { nj_abre(neo, son ? 2 : 1); g_sim_son = hs; if (g_sala) son_montado(); else if (!g_desm) nj_ram_pon(g_dir_rehaz, son ? 3 : 1, 1); }
    else if (para == M_VIVO && marcha && (g_prueba_e[0] || g_prueba_g[0] || g_prueba_l[0])) { if (t) kfree(t); g_sim = 0; monta(M_NIVEL); return; }   /* la escena o la partida, desde el principio */
    else if (para == M_VIVO && marcha) {
        /* otro programa u otras medidas: no vale la partida que habia. Si solo han cambiado los datos, vuelve al mismo sitio */
        char niv[32]; int x, y; if (g_cambio_cod || !donde_va(niv, sizeof niv, &x, &y)) { g_listo = 1; g_cambio_cod = 0; }
        else { cpy(g_prueba_n, niv, sizeof g_prueba_n); g_prueba_x = x; g_prueba_y = y; g_sim = 0; kfree(t); g_monta_luego = 0; monta(M_NIVEL); return; }
    } else if (para != M_VIVO) { g_sim = h; g_sim_son = hs; g_cambio_cod = 0; g_listo = 0; nj_abre(neo, 0); nj_orden(NJ_MIDE, 1); nj_mira(1); if (g_sala) son_montado(); }
    if (t) { if (h == g_sim) { g_dir_nivel = simbolo(t, "nivel_actual"); g_dir_jug = simbolo(t, "jugador"); g_dir_rehaz = simbolo(t, "_rehaz"); g_dir_sala = simbolo(t, "_est_sala"); g_dir_pide = simbolo(t, "_est_pide"); g_dir_npide = simbolo(t, "_est_n"); g_dir_graba = simbolo(t, "_graba"); g_dir_grabn = simbolo(t, "_graba_n"); g_dir_grabsi = simbolo(t, "_graba_si"); fi_olvida("salida/lineas.txt"); fi_olvida("salida/listado.txt"); fi_olvida("salida/simbolos.txt"); fi_olvida("salida/variables.txt"); dep_otra(); if (para == M_JUGAR || para == M_NIVEL) cur_hecho(0); } kfree(t); }
}

/* ---------------------------------------------------------------- menus y cuadros */
struct pop { int si, x, y, w, n, desp, a; char it[90][48]; char ruta[96], clave[32]; int quiere; };
static struct pop g_pop;
static void pop_abre(int x, int y, int w, int a, const char *ruta, const char *clave) { g_pop.si = 1; g_pop.x = x; g_pop.y = y; g_pop.w = w; g_pop.n = 0; g_pop.desp = 0; g_pop.a = a; cpy(g_pop.ruta, ruta ? ruta : "", sizeof g_pop.ruta); cpy(g_pop.clave, clave ? clave : "", sizeof g_pop.clave); g_foco_z = -1; }
static void pop_mas(const char *t) { if (g_pop.n < 90) cpy(g_pop.it[g_pop.n++], t, 48); }
struct dlg { int si, a, campo; char tit[80], txt[300], ok[24], arg[96]; };
static struct dlg g_dlg; static struct tfield g_dtf; static char g_dbuf[420];
static void dlg_abre(int a, const char *tit, const char *txt, const char *ok, const char *campo, const char *arg)
{
    memset(&g_dlg, 0, sizeof g_dlg); g_dlg.si = 1; g_dlg.a = a; g_dlg.campo = campo != 0; cpy(g_dlg.tit, tit, sizeof g_dlg.tit); cpy(g_dlg.txt, txt, sizeof g_dlg.txt); cpy(g_dlg.ok, ok, sizeof g_dlg.ok); cpy(g_dlg.arg, arg ? arg : "", sizeof g_dlg.arg);
    tf_init(&g_dtf, g_dbuf, sizeof g_dbuf, 0); g_dtf.prop = 1; if (campo) { tf_set(&g_dtf, campo); tf_select_all(&g_dtf); }
}
enum { D_VALOR = 1, D_NUEVO, D_RENOMBRA, D_BORRA, D_BORRA_PROY, D_TAM, D_PTAM, D_FILAS, D_EFN, D_INN, D_HTXT, D_HCLAVE, D_PRUN, D_DEPV, D_COPIA, D_COPV, D_COPB, D_GOLN, D_BUSCA, D_BUSC2, D_BREN, D_QUEES };
enum { SQ_NADA, SQ_DIBUJO, SQ_WAV, SQ_MIDI, SQ_GRABA /* SOMA_1441_NEOGEO_GRABA */ };
static struct selector g_selc; static int g_selq;                          /* SOMA_1413: el cuadro de abrir, y para que */
static int g_dlg_tipo;                                                    /* de lo que se crea o se cambia de nombre: N_... */

/* ---------------------------------------------------------------- las barras del inspector */
struct barra { int x, w; char ruta[96], clave[32]; int min, max, paso; };
static struct barra g_bar[64]; static int g_nbar, g_arrastra = -1;        /* la que se arrastra */
static int g_ins_desp;                                                    /* lo que se ha bajado el inspector con la rueda */
static void barra_pon(const struct barra *b, int v) { if (v < b->min) v = b->min; if (v > b->max) v = b->max; char t[24]; t[0] = 0; pon_cent(t, sizeof t, v); g_junta = 1; dt_pon(b->ruta, b->clave, t); g_junta = 0; }
static void barra_mueve(const struct barra *b, int mx) { int v = b->min + (int)((int64_t)(mx - b->x) * (b->max - b->min) / (b->w > 0 ? b->w : 1)); v = (v + (v >= 0 ? b->paso / 2 : -b->paso / 2)) / b->paso * b->paso; barra_pon(b, v); }
#define CEL_H 50
/* un numero, en su barra */
static void c_num(int x, int y, int w, const char *nom, const char *ruta, const char *clave, int min, int max, int paso, int def, const char *ayuda)
{
    char t[40]; int v = def; if (dt(ruta, clave, t, sizeof t)) (void)centesimas(t, &v);
    if (g_nbar >= 64) return;
    struct barra *b = &g_bar[g_nbar]; b->x = x + 8; b->w = w - 16; b->min = min; b->max = max; b->paso = paso; cpy(b->ruta, ruta, sizeof b->ruta); cpy(b->clave, clave, sizeof b->clave);
    int s = bajo(A_BARRA, g_nbar) || g_arrastra == g_nbar || bajo(A_TEXTO, g_nbar); rr(x, y, w, CEL_H - 6, 8, s ? K_CAJA2 : K_CAJA);
    t[0] = 0; pon_cent(t, sizeof t, v); int a = tw(t, 13, WF_BOLD); txc(x + 10, y + 3, w - a - 28, 20, nom, 12, K_DIM, 0); tx(x + w - 10 - a, y + 3, 20, t, 13, K_TXT, WF_BOLD);
    int q = v < min ? min : v > max ? max : v, p = (int)((int64_t)(q - min) * b->w / (max - min)); rr(b->x, y + 31, b->w, 5, 2, 0x00101826u); rr(b->x, y + 31, p < 4 ? 4 : p, 5, 2, K_ACC); rr(b->x + p - 6, y + 27, 12, 12, 6, s ? 0x00FFD98Au : K_ACC);
    zona(x + w - a - 20, y, a + 20, 22, A_TEXTO, g_nbar); zona(x, y + 22, w, CEL_H - 28, A_BARRA, g_nbar); zona(x, y, w - a - 20, 22, A_BARRA, g_nbar);
    if (s) g_ayuda = ayuda;
    g_nbar++;
}
static struct { char ruta[96], clave[32]; int que; } g_cam[64]; static int g_ncam;
enum { Q_TEXTO, Q_MODO, Q_BALA, Q_EFECTO, Q_MUSICA, Q_DIBUJO, Q_CAMARA, Q_GENERO, Q_SINO, Q_NUMERO, Q_ESCENA, Q_ATAQUE, Q_SUELTA, Q_SEGUNDO, Q_MORIR, Q_FONDO, Q_CIELO, Q_GBOTON, Q_GDONDE, Q_GPARA, Q_GANTES, Q_GLANZA, Q_GSIGUE, Q_HZ };
static int campo_(const char *ruta, const char *clave, int que) { if (g_ncam >= 64) return 63; cpy(g_cam[g_ncam].ruta, ruta, 96); cpy(g_cam[g_ncam].clave, clave, 32); g_cam[g_ncam].que = que; return g_ncam++; }
/* un texto, o algo que se elige de una lista */
static void c_elige(int x, int y, int w, const char *nom, const char *ruta, const char *clave, int que, const char *def, const char *ayuda)
{
    char t[120]; if (!dt(ruta, clave, t, sizeof t) || !t[0]) cpy(t, def, sizeof t);
    int k = campo_(ruta, clave, que), a = que == Q_TEXTO || que == Q_NUMERO ? A_TEXTO : A_MENU, v = a == A_TEXTO ? 1000 + k : k, s = bajo(a, v); rr(x, y, w, CEL_H - 6, 8, s ? K_CAJA2 : K_CAJA);
    const char *m = t; if (que == Q_DIBUJO && empieza(t, "graficos/")) m = t + 9;
    txc(x + 10, y + 3, w - 20, 20, nom, 12, K_DIM, 0); txc(x + 10, y + 21, w - 36, 20, m, 13, K_TXT, WF_BOLD); ico(x + w - 24, y + 23, 16, que == Q_TEXTO || que == Q_NUMERO ? I_LAPIZ : I_ABAJO, K_DIM);
    zona(x, y, w, CEL_H - 6, a, v); if (s) g_ayuda = ayuda;
}
static void c_sino(int x, int y, int w, const char *nom, const char *ruta, const char *clave, int def, const char *ayuda)
{
    char t[20]; int v = def; if (dt(ruta, clave, t, sizeof t) && t[0]) v = t[0] == 's' || t[0] == 'S' || t[0] == '1';
    int k = campo_(ruta, clave, Q_SINO), s = bajo(A_SINO, k * 2 + v); rr(x, y, w, CEL_H - 6, 8, s ? K_CAJA2 : K_CAJA); txc(x + 10, y, w - 66, CEL_H - 6, nom, 13, K_TXT, 0);
    rr(x + w - 50, y + 12, 38, 20, 10, v ? K_ACC : 0x00364257u); rr(x + w - (v ? 30 : 48), y + 14, 16, 16, 8, 0x00FFFFFFu); zona(x, y, w, CEL_H - 6, A_SINO, k * 2 + v); if (s) g_ayuda = ayuda;
}
static int modo_def(int m, int que) { return que == 0 ? m == 0 : m == 1 || m == 4 || m == 6 || m == 7 || m == 19; }   /* pisa y vuela, si no se dice */
#include "neo_est_niv.inc"
static const char *gk(const char *campo); static int gol_num(const char *campo, int def), gol_lanza(void), g_ngo, g_gsel; static void gol_pop(int que); static void gol_elige(int que, const char *t); static void gol_nombre(const char *arg, const char *t); static int gol_accion(int a, int v);   /* SOMA_1437_NEOGEO_GOLPES: neo_est_gol.inc */

/* ---------------------------------------------------------------- lo que hay en el proyecto */
static void nodo_pon(int tipo, int i, const char *n, const char *ruta, int mini) { if (g_nno >= (int)(sizeof g_no / sizeof g_no[0])) return; struct nodo *q = &g_no[g_nno++]; q->tipo = (uint8_t)tipo; q->i = (int16_t)i; q->mini = (uint8_t)mini; cpy(q->n, n, sizeof q->n); cpy(q->ruta, ruta, sizeof q->ruta); }
static void arbol(void)
{
    g_nno = 0; g_arbol_mal = 0; char r[96]; lee_lista("personajes", &g_lpe); lee_lista("niveles", &g_lni); lee_lista("canciones", &g_lca); lee_lista("escenas", &g_les); lee_efectos();
    nodo_pon(N_JUEGO, 0, "El juego", "proyecto.txt", I_CART);
    if (g_desm) {                                                         /* SOMA_1434 */
        nodo_pon(N_TIT, N_COD, "PROGRAMA", "", 0); for (int i = 0; i < g_ncod; i++) { cpy(r, "codigo/", sizeof r); cat(r, g_cod[i], sizeof r); nodo_pon(N_COD, i, g_cod[i], r, I_COD); }
        if (fig_im()) nodo_pon(N_DIB, -1, "La figura elegida", "figura", I_IMG);
        nodo_pon(N_TIT, N_DIB, "CASILLAS", "", 0); for (int i = 0; i < g_ndib; i++) { cpy(r, "tiles/", sizeof r); cat(r, g_dib[i], sizeof r); nodo_pon(N_DIB, i, g_dib[i], r, I_IMG); }
        return;
    }
    nodo_pon(N_TIT, N_NIVEL, "NIVELES", "", 1); for (int i = 0; i < g_lni.k; i++) { ruta_de(r, sizeof r, "niveles", g_lni.n[i]); nodo_pon(N_NIVEL, i, g_lni.n[i], r, I_NIVEL); }
    nodo_pon(N_TIT, N_PERS, "PERSONAJES Y COSAS", "", 1); for (int i = 0; i < g_lpe.k; i++) { ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); nodo_pon(N_PERS, i, g_lpe.n[i], r, I_PERS); }
    nodo_pon(N_TIT, N_CANCION, "SONIDO", "", 1); nodo_pon(N_EFECTOS, 0, "Efectos", "sonido/efectos.txt", I_SON); nodo_pon(N_INSTR, 0, "Instrumentos", "sonido/instrumentos.txt", I_ENGR);
    for (int i = 0; i < g_lca.k; i++) { ruta_de(r, sizeof r, "sonido", g_lca.n[i]); nodo_pon(N_CANCION, i, g_lca.n[i], r, I_NOTA); }
    nodo_pon(N_TIT, N_ESCENA, "HISTORIA Y TEXTOS", "", 1); for (int i = 0; i < g_les.k; i++) { ruta_de(r, sizeof r, "escenas", g_les.n[i]); nodo_pon(N_ESCENA, i, g_les.n[i], r, I_ESC); }
    nodo_pon(N_TEXTOS, 0, "Textos e idiomas", "textos.txt", I_LETRA); nodo_pon(N_CRED, 0, "Cr\303\251ditos", "creditos.txt", I_LISTA);
    if (g_vista >= 1) {
        nodo_pon(N_TIT, N_DIB, "DIBUJOS", "", 1); for (int i = 0; i < g_ndib; i++) { cpy(r, "graficos/", sizeof r); cat(r, g_dib[i], sizeof r); nodo_pon(N_DIB, i, g_dib[i], r, I_IMG); }
        nodo_pon(N_TIT, N_COD, "C\303\223DIGO", "", 1); for (int i = 0; i < g_ncod; i++) { cpy(r, "codigo/", sizeof r); cat(r, g_cod[i], sizeof r); nodo_pon(N_COD, i, g_cod[i], r, I_COD); }
        if (g_vista == 2) { nodo_pon(N_TIT, N_NADA, "MOTOR", "", 0); for (int i = 0; i < g_nmot; i++) { cpy(r, "motor/", sizeof r); cat(r, g_mot[i], sizeof r); nodo_pon(N_COD, 100 + i, g_mot[i], r, I_COD); } }
    }
}
enum { PE_VER, PE_ANIM, PE_DIB, PE_TEXTO, PE_MAPA, PE_SON, PE_CART, PE_GEN, PE_HIS, PE_PRU, PE_DEP, PE_COP, PE_GOL, PE_MARCA /* SOMA_1443_NEOGEO_MARCADOR */ };
static int mr_hay(void);
static int pestanas(int tipo, int *p, const char **t)                     /* las del centro, segun lo elegido */
{
    int n = 0;
#define PES(a, b) p[n] = a, t[n++] = b
    switch (tipo) {
    case N_JUEGO: if (g_desm) { PES(PE_VER, "Resumen"); PES(PE_DEP, "Por dentro"); PES(PE_CART, "Cartucho"); return n; }   /* SOMA_1434 */
        PES(PE_VER, "Resumen"); if (mr_hay()) PES(PE_MARCA, "Marcador"); PES(PE_PRU, "Pruebas"); if (g_vista >= 1) PES(PE_DEP, "Por dentro"); PES(PE_CART, "Cartucho"); PES(PE_COP, "Copias"); break;
    case N_PERS: PES(PE_ANIM, "Animaciones"); { struct persj *z = pers_lee(g_sel.n); if (z && z->modo == 23) PES(PE_GOL, "Golpes"); } PES(PE_DIB, "Dibujo"); break;
    case N_NIVEL: PES(PE_MAPA, "Mapa"); break;
    case N_EFECTOS: case N_INSTR: case N_CANCION: PES(PE_SON, tipo == N_CANCION ? "M\303\272sica" : tipo == N_EFECTOS ? "Efectos" : "Instrumentos"); break;
    case N_DIB: PES(PE_DIB, "Dibujo"); break;
    case N_ESCENA: PES(PE_HIS, "Escena"); break;
    case N_TEXTOS: PES(PE_HIS, "Idiomas"); break;
    case N_CRED: PES(PE_HIS, "C\303\263mo salen"); if (!g_vista) PES(PE_TEXTO, "Texto"); break;
    default: break;
    }
    if (tipo == N_COD) { PES(PE_TEXTO, "C\303\263digo"); if (g_vista == 2 && !g_desm) PES(PE_GEN, "Ensamblador generado"); } else if (g_vista >= 1 && tipo != N_DIB) PES(PE_TEXTO, "Texto");
#undef PES
    return n;
}
static void texto_abre(const char *rel, int linea)                        /* en el editor de textos */
{
    char r[320]; completa(r, sizeof r, rel); vuelca(1);
    struct fich *f = fi(rel); if (!igual(ce_path(), r)) { texto_cierra(); (void)ce_load(r); } else if (f && f->ver != g_ce_ver) { int l, c, n, s; ce_status(&l, &c, &n, &s); (void)ce_load(r); if (!linea) linea = l; }
    g_ce_ver = f ? f->ver : 0;
    ce_set_error(0, 0); if (linea > 0) ce_goto_line(linea);
}
/* lo escrito, al archivo: como cualquier otro cambio, con su deshacer */
static void texto_cierra(void)
{
    if (!ce_dirty()) return;
    const char *p = ce_path(); uint32_t L = sl(g_carpeta), n; if (!empieza(p, g_carpeta) || p[L] != '/') return;
    char r[96]; cpy(r, p + L + 1, sizeof r); (void)fi(r); (void)ce_save(); const char *t = ce_text(&n); texto_pon(r, t, n, 0); { struct fich *f = fi(r); g_ce_ver = f ? f->ver : 0; } g_arbol_mal = 1;
}
static int g_csolo, g_cver = -1, g_paso = -1, g_apara, g_ldesp;           /* neo_est_ani.inc */
static void elige_pest(int p, int linea) { texto_cierra(); if ((p == PE_GOL) != (g_anim == 8)) { g_anim = p == PE_GOL ? 8 : 0; g_csolo = p == PE_GOL; g_cver = -1; g_paso = -1; g_apara = 0; g_ldesp = 0; g_ins_desp = 0; g_t0 = ahora(); } g_pest = p; if (p == PE_TEXTO) texto_abre(g_sel.ruta, linea); else if (p == PE_GEN) { texto_abre("salida/generado.asm", 1); ce_set_readonly(1, "Lo que escribe el compilador con tu c\303\263digo. Se vuelve a hacer cada vez."); } if (p != PE_GEN) ce_set_readonly(0, 0); g_ver++; }
static void ed_cambia(void);                                              /* los editores: se ha elegido otra cosa */
static void elige(const struct nodo *q, int pest, int linea)
{
    if (g_arbol_mal) arbol();
    struct nodo c = *q; texto_cierra(); g_sel = c; int p[8]; const char *t[8]; int n = pestanas(c.tipo, p, t), hay = 0; for (int i = 0; i < n; i++) hay |= p[i] == pest;
    ed_cambia(); if (n) elige_pest(hay ? pest : p[0], linea);
    if (c.tipo == N_PERS) { g_t0 = ahora(); struct persj *z = pers_lee(c.n); g_anim = 0; if (z) { if (z->np[1]) g_anim = 1; else for (int i = 0; i < 8; i++) if (z->np[i]) { g_anim = i; break; } } }
    g_izq_ver = 1; g_ver++;
}
static int elige_ruta(const char *ruta, int pest, int linea)
{
    if (g_arbol_mal) arbol();
    for (int v = g_vista; v < 3; v++) { if (v != g_vista) { g_vista = v; arbol(); } for (int i = 0; i < g_nno; i++) if (g_no[i].tipo != N_TIT && igual(g_no[i].ruta, ruta)) { elige(&g_no[i], pest, linea); return 1; } }
    return 0;
}

#include "neo_est_des.inc"                                              /* SOMA_1434_NEOGEO_DESMONTADO */
#include "neo_est_proy.inc"
#include "neo_est_vis.inc"
#include "neo_est_ent.inc"
