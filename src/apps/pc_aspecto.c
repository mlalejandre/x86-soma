/* SOMA_1218_PC_ASPECTO: ver pc_aspecto.h */
#include "pc_aspecto.h"
#include "fb.h"
#include "web_font.h"

#define C(c) (0xFF000000u | (c))
static int largo(const char *s) { int n = 0; while (s[n]) n++; return n; }
int pca_ancho(const char *s, int px, int neg) { return wf_width(s, (uint32_t)largo(s), wf_ui_px(px), neg ? WF_BOLD : 0); }
void pca_texto(int x, int y, int h, const char *s, int px, uint32_t col, int neg) { int p = wf_ui_px(px); wf_draw(x, y + (h + p * 72 / 100) / 2, s, (uint32_t)largo(s), p, col, neg ? WF_BOLD : 0, 255); }
static void centro(int x, int y, int w, int h, const char *s, int px, uint32_t col, int neg) { pca_texto(x + (w - pca_ancho(s, px, neg)) / 2, y, h, s, px, col, neg); }
static void rr(int x, int y, int w, int h, int r, uint32_t c) { if (w > 0 && h > 0) fb_fill_rrect_aa(x, y, w, h, r, c); }
static uint32_t mezcla(uint32_t a, uint32_t b, int k, int n) { uint32_t r = 0; if (n < 1) n = 1; for (int s = 0; s < 24; s += 8) { int x = (int)(a >> s & 255), y = (int)(b >> s & 255); r |= (uint32_t)(x + (y - x) * k / n) << s; } return r; }
static int raiz(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
/* un rectangulo redondeado con el color de arriba y el de abajo; el borde, suavizado con el de un contorno */
static void grad(int x, int y, int w, int h, int r, uint32_t a, uint32_t b)
{
    if (w <= 0 || h <= 0) return;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    for (int i = 0; i < h; i++) {
        int d = i < r ? r - i : i >= h - r ? r - (h - 1 - i) : 0, s = d ? r - raiz(r * r - (d - 1) * (d - 1)) : 0;
        if (w - 2 * s > 0) fb_fill_rect_alpha(x + s, y + i, w - 2 * s, 1, C(mezcla(a, b, i, h - 1)));
    }
    if (r > 1) fb_stroke_rrect_aa(x, y, w, h, r, C(mezcla(a, b, 1, 2)));
}
static void bola(int cx, int cy, int r, uint32_t c) { rr(cx - r, cy - r, 2 * r, 2 * r, r, c); }
static void led(int cx, int cy, int r, uint32_t c, int on)
{
    if (on) { bola(cx, cy, r + 4, (c & 0xFFFFFF) | 0x22000000u); bola(cx, cy, r + 2, (c & 0xFFFFFF) | 0x44000000u); }
    bola(cx, cy, r, C(on ? c : mezcla(c, 0x0B0F17, 4, 5))); if (on && r > 1) bola(cx - r / 3, cy - r / 3, r / 2, 0xB0FFFFFFu);
}
void pca_caja(int x, int y, int w, int h)
{
    fb_gradient_v(x, y, w, h, 0x001C2536u, 0x00111827u);
    fb_fill_rect_alpha(x, y, w, 1, 0x30FFFFFFu); fb_fill_rect_alpha(x, y + h - 1, w, 1, 0x80000000u);
}

/* ---------------------------------------------------------------- los procesadores */
struct aire { const char *t, *s; uint32_t c0, c1, tapa0, tapa1, tinta, tinta2; };
static const struct aire A[6] = {
    { "8086", "4,77 MHz", 0x343A46, 0x15181F, 0, 0, 0xD9DEE8, 0x8C95A6 },                 /* DIP de plastico negro */
    { "386", "DX", 0xA7A3B8, 0x77728C, 0xF3D98B, 0xB88B34, 0x3A2A08, 0x5C4614 },          /* ceramica gris y tapa de oro */
    { "486", "DX2", 0x6D578F, 0x40325C, 0x57446F, 0x3A2D52, 0xF4DFA0, 0xD9B95C },         /* ceramica morada con filete de oro */
    { "Pentium", "133 MHz", 0xD8CFBB, 0xA4997F, 0xF6E09A, 0xC19A44, 0x3B2C0C, 0x6B5520 }, /* ceramica clara y placa de oro grande */
    { "286", "AT", 0x2F3540, 0x14171D, 0, 0, 0xE3E7EF, 0x939CAD },                        /* PLCC: patas por los cuatro lados */
    { "Pentium", "MMX", 0x2B8A62, 0x14523A, 0xF1F4F8, 0x9AA3B1, 0x1F2937, 0x374151 } };   /* placa verde con el disipador de niquel */
static void patas(int x, int y, int w, int h, int horiz, int n, uint32_t c)                /* una fila de patas entre x,y y x+w,y+h */
{
    for (int i = 0; i < n; i++) if (horiz) { int a = w / (n * 2) < 1 ? 1 : w / (n * 2); rr(x + (2 * i + 1) * w / (2 * n) - a / 2, y, a, h, a > 3 ? 1 : 0, c); } else { int a = h / (n * 2) < 1 ? 1 : h / (n * 2); rr(x, y + (2 * i + 1) * h / (2 * n) - a / 2, w, a, a > 3 ? 1 : 0, c); }
}
/* el texto grabado, tan grande como quepa en w */
static void grabado(int x, int y, int w, int h, const char *s, int px, uint32_t col, int claro)
{
    while (px > 6 && pca_ancho(s, px, 1) > w) px--;
    if (px >= 11) centro(x, y + 1, w, h, s, px, claro ? 0x00FFFFFFu : 0x00000000u, 1);
    centro(x, y, w, h, s, px, col, 1);
}
void pca_chip(int x, int y, int w, int h, int p)
{
    const struct aire *q = &A[p < 0 || p > 5 ? 0 : p]; int g = h >= 70;                     /* g: grande, con todos los detalles */
    uint32_t plata = 0xFFC3CAD6u, oro = 0xFFD9B34Au;
    if (p == 0) {
        int cw = w * 92 / 100, ch = h * 46 / 100, cx = x + (w - cw) / 2, cy = y + (h - ch) / 2, pt = h / 9 < 3 ? 3 : h / 9;
        rr(cx + 2, cy + ch / 2, cw, ch / 2 + pt + 3, 4, 0x50000000u); patas(cx + 4, cy - pt, cw - 8, pt + 2, 1, g ? 20 : 12, plata); patas(cx + 4, cy + ch - 2, cw - 8, pt + 2, 1, g ? 20 : 12, 0xFF8D95A3u);
        grad(cx, cy, cw, ch, 3, q->c0, q->c1); fb_fill_rect_alpha(cx + 3, cy + 1, cw - 6, 1, 0x50FFFFFFu);
        bola(cx, cy + ch / 2, ch / 7 + 1, 0xFF0A0C11u); if (g) bola(cx + ch / 3, cy + ch - ch / 4, 2, 0xFF596171u);
        grabado(cx + 10, cy, cw - 20, g ? ch * 66 / 100 : ch, q->t, ch * 48 / 100 < 9 ? 9 : ch * 48 / 100, q->tinta, 0); if (g) centro(cx, cy + ch * 58 / 100, cw, ch * 34 / 100, q->s, 10, q->tinta2, 0);
        return;
    }
    int l = h < w ? h : w, m = l / 14 < 2 ? 2 : l / 14; l -= 2 * m; int cx = x + (w - l) / 2, cy = y + (h - l) / 2, r = l / 22 < 2 ? 2 : l / 22;
    rr(cx + 2, cy + 4, l, l, r + 1, 0x60000000u); if (g) rr(cx, cy + 7, l, l, r + 3, 0x30000000u);
    if (p == 4) {
        patas(cx + 3, cy - m, l - 6, m + 2, 1, g ? 17 : 9, plata); patas(cx + 3, cy + l - 2, l - 6, m + 2, 1, g ? 17 : 9, 0xFF8D95A3u); patas(cx - m, cy + 3, m + 2, l - 6, 0, g ? 17 : 9, plata); patas(cx + l - 2, cy + 3, m + 2, l - 6, 0, g ? 17 : 9, 0xFF9DA5B3u);
        grad(cx, cy, l, l, r, q->c0, q->c1); int b = l / 9; if (g) { fb_stroke_rrect_aa(cx + b, cy + b, l - 2 * b, l - 2 * b, 3, 0x30FFFFFFu); bola(cx + b + 8, cy + b + 8, 3, 0xFF596171u); }
        grabado(cx + 6, cy + (g ? l / 5 : 0), l - 12, g ? l / 3 : l, q->t, l * 30 / 100, q->tinta, 0);
        if (g) { centro(cx, cy + l / 2, l, l / 5, "12 MHz", 11, q->tinta2, 0); centro(cx, cy + l * 66 / 100, l, l / 6, "AT", 10, q->tinta2, 1); }
        return;
    }
    grad(cx, cy, l, l, r, q->c0, q->c1); fb_stroke_rrect_aa(cx, cy, l, l, r, 0x50FFFFFFu);
    {   /* la esquina que marca como se pone */
        int e = l / 9; for (int i = 0; i < e; i++) fb_fill_rect_alpha(cx + 2, cy + l - 2 - e + i, i + 1, 1, oro);
    }
    if (p == 5) {                                                                           /* pistas y condensadores de la placa */
        for (int i = 0; i < (g ? 9 : 0); i++) { int o = l * (i + 1) / 10; fb_line_aa((cx + o) * 16, (cy + 4) * 16, (cx + o) * 16, (cy + l / 6) * 16, 12, 0x406EE7B7u); fb_line_aa((cx + o) * 16, (cy + l - 4) * 16, (cx + o) * 16, (cy + l - l / 6) * 16, 12, 0x406EE7B7u); }
        if (g) for (int i = 0; i < 4; i++) { rr(cx + 6, cy + l * (i + 2) / 7, 7, 4, 1, 0xFFC8A06Au); rr(cx + l - 13, cy + l * (i + 2) / 7, 7, 4, 1, 0xFFC8A06Au); }
    } else {                                                                                /* los pines de oro que asoman por el borde de la ceramica */
        int n = g ? 13 : 7, d = l / (n * 3) < 1 ? 1 : l / (n * 3);
        for (int i = 0; i < n; i++) { int o = l * (2 * i + 1) / (2 * n); if (i > 0) rr(cx + o - d / 2, cy + 3, d, d, d / 2, oro); rr(cx + o - d / 2, cy + l - 3 - d, i ? d : 0, d, d / 2, oro); rr(cx + 3, cy + o - d / 2, d, i < n - 1 ? d : 0, d / 2, oro); rr(cx + l - 3 - d, cy + o - d / 2, d, d, d / 2, oro); }
    }
    int b = p == 3 ? l * 15 / 100 : p == 5 ? l * 18 / 100 : p == 1 ? l * 22 / 100 : l * 16 / 100, t = l - 2 * b, tx = cx + b, ty = cy + b;
    if (p == 2) { rr(tx - 2, ty - 2, t + 4, t + 4, 3, oro); rr(tx - 1, ty - 1, t + 2, t + 2, 3, C(0x2E2342)); }
    else rr(tx - 1, ty, t + 2, t + 2, 3, 0x60000000u);
    grad(tx, ty, t, t, 3, q->tapa0, q->tapa1);
    if (p != 2) for (int i = 0; i < t / 3; i++) fb_fill_rect_alpha(tx + 2 + i / 2, ty + 2 + i, t / 2 - i > 0 ? t / 2 - i : 0, 1, 0x22FFFFFFu);      /* el brillo del metal */
    fb_stroke_rrect_aa(tx, ty, t, t, 3, 0x50FFFFFFu);
    grabado(tx + 3, ty + (g ? t / 7 : 0), t - 6, g ? t * 42 / 100 : t, g || p != 5 ? q->t : q->s, p == 1 || p == 2 ? t * 40 / 100 : t * 34 / 100, q->tinta, p != 2);
    if (g) grabado(tx + 3, ty + t * 54 / 100, t - 6, t * 26 / 100, q->s, t * 17 / 100, q->tinta2, p != 2);
}

/* ---------------------------------------------------------------- los botones de la caja */
/* seno por mil, de 0 a 360 grados */
static int seno(int g) { static const int16_t S[10] = { 0, 174, 342, 500, 643, 766, 866, 940, 985, 1000 }; g = (g % 360 + 360) % 360; if (g > 180) return -seno(g - 180); if (g > 90) g = 180 - g; return S[g / 10] + (g % 10 ? (S[g / 10 + 1] - S[g / 10]) * (g % 10) / 10 : 0); }
static void arco(int cx, int cy, int r16, int g0, int g1, int grueso, uint32_t c)
{
    int ax = cx * 16 + r16 * seno(g0 + 90) / 1000, ay = cy * 16 + r16 * seno(g0) / 1000;
    for (int g = g0 + 12; ; g += 12) { if (g > g1) g = g1; int bx = cx * 16 + r16 * seno(g + 90) / 1000, by = cy * 16 + r16 * seno(g) / 1000; fb_line_aa(ax, ay, bx, by, grueso, c); ax = bx; ay = by; if (g == g1) break; }
}
static void boton_redondo(int cx, int cy, int r, int estado)
{
    bola(cx, cy + 2, r + 1, 0x70000000u); grad(cx - r, cy - r, 2 * r, 2 * r, r, 0x5B667C, 0x262E3D);               /* el aro de metal */
    int i = r - (r > 16 ? 4 : 3); grad(cx - i, cy - i, 2 * i, 2 * i, i, estado & PCA_ENCIMA ? 0x3A465C : 0x2A3345, estado & PCA_ENCIMA ? 0x232B3B : 0x161C28);
}
void pca_encender(int cx, int cy, int r, int estado)
{
    int on = estado & PCA_PUESTO; uint32_t c = on ? 0x34F5A0 : estado & PCA_ENCIMA ? 0xFFFFFF : 0xB6C2D6; int g = r / 9 < 2 ? 2 : r / 9;
    if (on) { bola(cx, cy, r + 5, 0x1834F5A0u); bola(cx, cy, r + 3, 0x3034F5A0u); }
    boton_redondo(cx, cy, r, estado);
    if (on) arco(cx, cy, r * 16 * 46 / 100, -50, 230, (g + 4) * 16, 0x3034F5A0u);
    arco(cx, cy, r * 16 * 46 / 100, -50, 230, g * 16, C(c)); fb_line_aa(cx * 16, (cy - r * 62 / 100) * 16, cx * 16, (cy - r / 12) * 16, g * 16, C(c));
}
void pca_reset(int cx, int cy, int r, int estado)
{
    uint32_t c = estado & PCA_ENCIMA ? 0xFFFFFFFFu : 0xFFFBBF24u; boton_redondo(cx, cy, r, estado); int q = r * 16 * 44 / 100, g = r > 14 ? 30 : 24;
    arco(cx, cy, q, -20, 250, g, c); { int px = cx * 16 + q * seno(70) / 1000, py = cy * 16 + q * seno(-20) / 1000, a = r * 16 / 4; fb_line_aa(px, py, px + a / 4, py - a, g, c); fb_line_aa(px, py, px - a, py - a / 5, g, c); }
}
void pca_turbo(int x, int y, int w, int h, int estado)
{
    int on = estado & PCA_PUESTO; rr(x, y + 2, w, h, 6, 0x70000000u); grad(x, y, w, h, 6, estado & PCA_ENCIMA ? 0x4A566E : on ? 0x313C51 : 0x3A4459, on ? 0x1D2433 : 0x232B3A); if (on) fb_fill_rect_alpha(x + 3, y + 1, w - 6, 2, 0x50000000u); else fb_fill_rect_alpha(x + 5, y + 1, w - 10, 1, 0x50FFFFFFu);
    led(x + 11, y + h / 2, 3, 0xFFB020, on); pca_texto(x + 20, y, h, "TURBO", 10, on ? 0x00FFE0A3u : 0x00AEB9CCu, 1);
}

/* ---------------------------------------------------------------- los megahercios */
static void cifra(int x, int y, int w, int h, int bits, uint32_t c)                         /* segmentos: a b c d e f g, del bit 0 al 6 */
{
    int t = h / 9 < 2 ? 2 : h / 9, m = h / 2;
    int S[7][4] = { { t, 0, w - 2 * t, t }, { w - t, t, t, m - t - 1 }, { w - t, m + 1, t, m - t - 1 }, { t, h - t, w - 2 * t, t }, { 0, m + 1, t, m - t - 1 }, { 0, t, t, m - t - 1 }, { t, m - t / 2, w - 2 * t, t } };
    for (int i = 0; i < 7; i++) if (bits >> i & 1) rr(x + S[i][0], y + S[i][1], S[i][2], S[i][3], t / 2, c);
}
int pca_lcd_ancho(int h) { return 4 * (h * 40 / 100 + h / 8) + h / 2 + 36; }
void pca_lcd(int x, int y, int h, const char *s, int on)
{
    static const uint8_t D[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    int W = pca_lcd_ancho(h), ch = h * 60 / 100, cw = h * 38 / 100, paso = cw + h / 8, cy = y + (h - ch) / 2; uint32_t c = 0xFF4DF3A3u;
    rr(x - 2, y - 2, W + 4, h + 4, 7, 0xFF39445Au); rr(x, y, W, h, 6, 0xFF030A08u); fb_fill_rect_alpha(x + 4, y + 2, W - 8, h / 3, 0x0CFFFFFFu);
    int n = 0; for (const char *p = s; *p; p++) n += *p >= '0' && *p <= '9';
    int cx = x + h / 5 + (4 - n) * paso; for (int i = 0; i < 4; i++) cifra(x + h / 5 + i * paso, cy, cw, ch, 0x7F, 0xFF0B1F18u);      /* los segmentos apagados, que siempre se adivinaban */
    if (on) for (const char *p = s; *p; p++) {
        if (*p == '.') { rr(cx - h / 8 + 0, cy + ch - 3, 4, 4, 2, c); continue; }
        if (*p < '0' || *p > '9') continue;
        cifra(cx - 1, cy - 1, cw + 2, ch + 2, D[*p - '0'], 0x384DF3A3u); cifra(cx, cy, cw, ch, D[*p - '0'], c); cx += paso;
    }
    pca_texto(x + W - 34, y + h - h * 45 / 100 - 2, h * 45 / 100, "MHz", 10, on ? 0x004DF3A3u : 0x00274A3Du, 1);
}

/* ---------------------------------------------------------------- las unidades */
void pca_unidad(int x, int y, int l, int k, int hay, int luz)
{
    int u = l / 20 < 1 ? 1 : l / 20;
    if (k == PCA_DISQ3) {                                                                   /* un disquete de tres y medio */
        uint32_t a = hay ? 0x3B82F6 : 0x4B5568, b = hay ? 0x1D4ED8 : 0x2D3646; grad(x + u, y + u, l - 2 * u, l - 2 * u, 3 * u, a, b);
        int mw = l * 48 / 100, mx = x + l * 26 / 100; rr(mx, y + u, mw, l * 32 / 100, 2, hay ? 0xFFD5DBE6u : 0xFF77829Au); rr(mx + mw * 58 / 100, y + u * 3, mw / 5, l * 20 / 100, 1, C(b));
        rr(x + l * 18 / 100, y + l * 46 / 100, l * 64 / 100, l * 46 / 100, 2, hay ? 0xFFF8FAFCu : 0xFF5C6880u); if (hay) for (int i = 0; i < 3; i++) fb_fill_rect_alpha(x + l * 24 / 100, y + l * (56 + 11 * i) / 100, l * (i == 2 ? 30 : 52) / 100, u, i ? 0xFFB8C2D3u : 0xFFEF4444u);
    } else if (k == PCA_DISQ5) {                                                            /* de cinco y cuarto, el del 8086 y el 286 */
        grad(x + u, y + u, l - 2 * u, l - 2 * u, 2 * u, hay ? 0x3A3F4B : 0x4B5568, hay ? 0x16181E : 0x2D3646); int c = x + l / 2, d = y + l * 48 / 100;
        bola(c, d, l * 17 / 100, hay ? 0xFF7C5A3Au : 0xFF333C4Du); bola(c, d, l * 11 / 100, hay ? 0xFF0C0E13u : 0xFF232A38u); rr(c - l * 4 / 100, y + l * 68 / 100, l * 8 / 100 + 1, l * 24 / 100, 2, hay ? 0xFF7C5A3Au : 0xFF333C4Du);
        if (hay) rr(x + l * 12 / 100, y + l * 9 / 100, l * 46 / 100, l * 17 / 100, 1, 0xFFF3E9C9u);
        fb_fill_rect_alpha(x + l - 2 * u, y + l * 22 / 100, u + 1, l * 12 / 100, 0xFF101623u);
    } else if (k == PCA_DURO) {                                                             /* un disco duro abierto: el plato y el brazo */
        grad(x + l * 8 / 100, y + u, l * 84 / 100, l - 2 * u, 3 * u, hay ? 0xB9C2D2 : 0x4B5568, hay ? 0x6D778A : 0x2D3646); int c = x + l * 48 / 100, d = y + l * 42 / 100, r = l * 32 / 100;
        bola(c, d, r + 1, 0xFF1B2230u); bola(c, d, r, hay ? 0xFFE8ECF3u : 0xFF5C6880u); if (hay) { bola(c, d, r * 7 / 10, 0xFFCBD3E0u); bola(c, d, r * 45 / 100, 0xFFE8ECF3u); } bola(c, d, r * 28 / 100, 0xFF4A5468u);
        int bx = x + l * 80 / 100, by = y + l * 80 / 100; fb_line_aa(bx * 16, by * 16, (c + r / 3 + (luz ? u : 0)) * 16, (d + r / 4) * 16, 3 * u * 16, 0xFF2B3446u); bola(bx, by, l * 7 / 100 + 1, 0xFF2B3446u); bola(bx, by, l * 3 / 100 + 1, 0xFF9AA5B8u);
    } else if (k == PCA_CD) {                                                               /* un CD con su arcoiris */
        int c = x + l / 2, d = y + l / 2, r = l / 2 - u; static const uint32_t K[6] = { 0xF472B6, 0xFBBF24, 0x4ADE80, 0x22D3EE, 0x818CF8, 0xE879F9 }; bola(c, d, r, hay ? 0xFFD9DFE9u : 0xFF4B5568u);
        if (hay) for (int i = 0; i < 6; i++) { arco(c, d, r * 16 * 70 / 100, 200 + i * 14, 214 + i * 14, r * 16 / 2, 0x50000000u | K[i]); arco(c, d, r * 16 * 70 / 100, 20 + i * 14, 34 + i * 14, r * 16 / 2, 0x50000000u | K[i]); }
        bola(c, d, r * 36 / 100, hay ? 0xFFF3F6FAu : 0xFF5C6880u); bola(c, d, r * 16 / 100 + 1, 0xFF0F1624u);
    } else {                                                                                /* la carpeta que SOMA y DOS comparten */
        rr(x + u, y + l * 18 / 100, l * 44 / 100, l * 22 / 100, 2 * u, hay ? 0xFFD99A2Bu : 0xFF4B5568u); grad(x + u, y + l * 28 / 100, l - 2 * u, l * 58 / 100, 2 * u, hay ? 0xFFD27A : 0x5C6880, hay ? 0xE8A63A : 0x3A4459);
        if (hay) { int c = x + l / 2, d = y + l * 57 / 100, a = l * 15 / 100, g = 2 * u * 16 * 3 / 4; uint32_t t = 0xFF7A4B06u;      /* dos flechas: va y viene */
            fb_line_aa((c - a) * 16, (d - 2 * u) * 16, (c + a) * 16, (d - 2 * u) * 16, g, t); fb_line_aa((c + a) * 16, (d - 2 * u) * 16, (c + a - 3 * u) * 16, (d - 5 * u) * 16, g, t); fb_line_aa((c - a) * 16, (d + 2 * u) * 16, (c + a) * 16, (d + 2 * u) * 16, g, t); fb_line_aa((c - a) * 16, (d + 2 * u) * 16, (c - a + 3 * u) * 16, (d + 5 * u) * 16, g, t); }
    }
    if (k != PCA_CARPETA && (hay || luz)) led(x + l - 2 * u, y + l - 2 * u, 3, k == PCA_DURO ? 0xFF5A36 : 0x4DF36A, luz);
}
void pca_expulsar(int cx, int cy, uint32_t c)
{
    for (int i = 0; i < 6; i++) fb_fill_rect_alpha(cx - i, cy - 5 + i, 2 * i + 1, 1, c);
    fb_fill_rect_alpha(cx - 5, cy + 3, 11, 2, c);
}
