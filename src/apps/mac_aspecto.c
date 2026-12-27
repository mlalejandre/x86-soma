/* SOMA_1224_MAC_VENTANA: ver mac_aspecto.h */
#include "mac_aspecto.h"
#include "fb.h"
#include "web_font.h"
#define N 0x00000000u
#define B 0x00FFFFFFu
#define O(c) (0xFF000000u | (c))
static int largo(const char *s) { int n = 0; while (s[n]) n++; return n; }
int maa_ancho(const char *s, int px, int neg) { return wf_width(s, (uint32_t)largo(s), wf_ui_px(px), neg ? WF_BOLD : 0); }
void maa_texto(int x, int y, int h, const char *s, int px, uint32_t col, int neg) { int p = wf_ui_px(px); wf_draw(x, y + (h + p * 72 / 100) / 2, s, (uint32_t)largo(s), p, col, neg ? WF_BOLD : 0, 255); }
void maa_texto_en(int x, int y, int w, int h, const char *s, int px, uint32_t col, int neg, int centro)
{
    if (w <= 0) return;
    int a = centro ? maa_ancho(s, px, neg) : 0; fb_set_clip(x, y, w, h); maa_texto(centro && a < w ? x + (w - a) / 2 : x, y, h, s, px, col, neg); fb_reset_clip();
}
static void re(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) fb_fill_rect_alpha(x, y, w, h, O(c)); }
static void rr(int x, int y, int w, int h, int r, uint32_t c) { if (w > 0 && h > 0) fb_fill_rrect_aa(x, y, w, h, r, O(c)); }
static void marco(int x, int y, int w, int h, int r, uint32_t borde, uint32_t dentro) { rr(x, y, w, h, r, borde); rr(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, dentro); }
void maa_fondo(int x, int y, int w, int h)
{
    static uint32_t t[16 * 256]; if (!t[0]) for (int j = 0; j < 16; j++) for (int i = 0; i < 256; i++) t[j * 256 + i] = (i + j) & 1 ? 0x00A3A39Eu : 0x008B8B87u;
    for (int j = 0; j < h; j += 16) for (int i = 0; i < w; i += 256) fb_blit(x + i, y + j, t, w - i < 256 ? w - i : 256, h - j < 16 ? h - j : 16, 256);
}
void maa_caja(int x, int y, int w, int h, int abajo) { fb_gradient_v(x, y, w, h, abajo ? 0x00D3D1C6u : 0x00E4E2D8u, abajo ? 0x00C6C4B8u : 0x00D3D1C6u); re(x, abajo ? y + 1 : y, w, 1, 0xF6F5EF); re(x, abajo ? y : y + h - 1, w, 1, N); }
void maa_ventana(int x, int y, int w, int h, const char *s, int activa)
{
    re(x + 2, y + 2, w, h, 0x3A3A38); re(x, y, w, h, N); re(x + 1, y + 1, w - 2, h - 2, B); re(x, y + 21, w, 1, N);
    if (activa) for (int i = 0; i < 6; i++) re(x + 3, y + 5 + i * 2, w - 6, 1, N);
    int a = maa_ancho(s, 12, 1); if (a > w - 16) a = w - 16;
    re(x + (w - a) / 2 - 6, y + 1, a + 12, 20, B); maa_texto_en(x + (w - a) / 2, y + 1, a + 1, 20, s, 12, activa ? N : 0x00777770u, 1, 0);
}
void maa_boton(int x, int y, int w, int h, const char *s, int e, int principal)
{
    int r = 6, neg = (e & MAA_PUESTO) || ((e & MAA_ENCIMA) && !(e & MAA_NO)); if (principal) { rr(x - 4, y - 4, w + 8, h + 8, r + 4, N); rr(x - 1, y - 1, w + 2, h + 2, r + 1, B); }
    marco(x, y, w, h, r, N, neg ? N : B); maa_texto_en(x + 4, y, w - 8, h, s, 12, e & MAA_NO ? 0x009A9A94u : neg ? B : N, 1, 1);
}
void maa_marca(int x, int y, int l, int bien) { marco(x, y, l, l, 0, N, B); if (bien) { fb_line_aa((x + 3) * 16, (y + l / 2) * 16, (x + l / 2 - 1) * 16, (y + l - 4) * 16, 32, O(N)); fb_line_aa((x + l / 2 - 1) * 16, (y + l - 4) * 16, (x + l - 3) * 16, (y + 3) * 16, 32, O(N)); } }
/* un ordenador en dos piezas: el monitor, en color, encima de su caja */
static void dos_piezas(int x, int y, int w, int h, int on, int g)      /* g: la caja grande del Macintosh II, con sitio para dos disqueteras */
{
    int W = w < h ? w : h, H = W, X = x + (w - W) / 2, Y = y + (h - H) / 2, mh = H * (g ? 66 : 68) / 100, mw = W * (g ? 70 : 80) / 100, mx = X + (W - mw) / 2, b = mw / 14, sh = mh - 2 * b - mh / 9; if (W < 30) return;
    rr(mx, Y, mw, mh, 8, 0x4A4840); rr(mx + 1, Y + 1, mw - 2, mh - 2, 7, 0xF3F2EC); rr(mx + 2, Y + 3, mw - 3, mh - 4, 7, 0xDEDCD2); rr(mx + b - 2, Y + b - 2, mw - 2 * b + 4, sh + 4, 5, 0xACA99C); rr(mx + b, Y + b, mw - 2 * b, sh, 4, on ? 0x7F93B8 : 0x3B423E);
    if (on) { static const uint32_t K[6] = { 0xD9574A, 0xE99B3C, 0xF0D24A, 0x5FAE5B, 0x4A84C9, 0x8A5FB3 }; int a = mx + b, c = Y + b, sw = mw - 2 * b; re(a + 2, c + 1, sw - 4, sh / 11, B); int vx = a + sw / 7, vy = c + sh / 4, vw = sw * 2 / 3, vh = sh * 6 / 10; re(vx, vy, vw, vh, N); re(vx + 1, vy + 1, vw - 2, vh - 2, B); for (int i = 0; i < 3 && vh > 20; i++) re(vx + 2, vy + 2 + i * 2, vw - 4, 1, N);
        for (int i = 0; i < 6; i++) re(vx + 4 + i * (vw - 8) / 6, vy + 12, (vw - 8) / 6 - 1, vh - 16, K[i]); }
    else fb_fill_rect_alpha(mx + b + mw / 9, Y + b + sh / 8, mw / 5, 2, 0x40FFFFFFu);
    rr(mx + mw / 3, Y + mh - 1, mw / 3, H / 25 + 2, 1, 0x8D8877); int cy = Y + mh + H / 25, ch = H - (cy - Y); rr(X, cy, W, ch, 5, 0x4A4840); rr(X + 1, cy + 1, W - 2, ch - 2, 4, 0xF3F2EC); rr(X + 2, cy + 3, W - 3, ch - 4, 4, 0xDAD8CE);
    for (int i = 0; i <= g; i++) re(X + W * (g ? 40 : 58) / 100 + i * W * 28 / 100, cy + ch * 38 / 100, W * (g ? 24 : 32) / 100, H / 60 + 2, 0x35332D);
    for (int i = 0; i < 5; i++) re(X + W / 12, cy + ch / 3 + i * (ch / 10 + 1), W / 4, 1, 0xACA99C);
    re(X + 3, cy + ch - ch / 6, W - 6, 1, 0xACA99C);
}
/* un ordenador compacto, dibujado de memoria y a lo grande: la caja, la pantalla hundida, la ranura y el pie */
void maa_compacto(int x, int y, int w, int h, int m, int on)
{
    static const struct { uint32_t c, l, s; } P[3] = { { 0xE3D9BE, 0xF3ECD8, 0xB9AD8E }, { 0xDAD8CE, 0xEEEDE6, 0xACA99C }, { 0xE6E5E0, 0xF8F8F5, 0xB6B5AE } }; if (m > 2) { dos_piezas(x, y, w, h, on, m > 3); return; }
    if (m < 0) m = 0;
    int H = h, W = H * 76 / 100; if (W > w) { W = w; H = W * 100 / 76; }
    if (W < 24) return;
    int X = x + (w - W) / 2, Y = y + (h - H) / 2, r = m == 2 ? W / 9 : W / 16, pie = H / 14; if (r < 3) r = 3;
    rr(X + W / 12, Y + H - pie - 2, W - W / 6, pie + 2, 2, P[m].s); rr(X + W / 12 + 1, Y + H - pie, W - W / 6 - 2, pie, 2, 0x8D8877);
    rr(X, Y, W, H - pie, r, 0x4A4840); rr(X + 1, Y + 1, W - 2, H - pie - 2, r - 1, P[m].l); rr(X + 2, Y + 3, W - 3, H - pie - 4, r - 1, P[m].c);
    int mx = W / 9, sw = W - 2 * mx, sh = sw * 3 / 4, sy = Y + W / 10; rr(X + mx - 3, sy - 3, sw + 6, sh + 6, 5, P[m].s); rr(X + mx - 1, sy - 1, sw + 2, sh + 2, 5, 0x2C2B28);
    rr(X + mx, sy, sw, sh, 5, on ? 0xE9EDEA : 0x3B423E);
    if (on) {      /* una pantalla de entonces: barra de menus, fondo y una ventana */
        int a = X + mx + sw / 14, b = sy + sh / 12, c = sw - sw / 7, d = sh - sh / 6; re(a, b, c, d, 0xA8ACA9); re(a, b, c, d / 8 < 3 ? 3 : d / 8, B); re(a, b + (d / 8 < 3 ? 3 : d / 8), c, 1, N);
        int vx = a + c / 6, vy = b + d / 4, vw = c * 3 / 5, vh = d * 11 / 20; re(vx, vy, vw, vh, N); re(vx + 1, vy + 1, vw - 2, vh - 2, B); if (vh > 14) { for (int i = 0; i < 3; i++) re(vx + 2, vy + 2 + i * 2, vw - 4, 1, N); for (int i = 0; vy + 12 + i * 4 < vy + vh - 3; i++) re(vx + 4, vy + 12 + i * 4, i & 1 ? vw / 2 : vw * 3 / 4, 1, 0x777770); }
    } else fb_fill_rect_alpha(X + mx + sw / 8, sy + sh / 8, sw / 5, 2, 0x40FFFFFFu);
    int ry = sy + sh + (Y + H - pie - sy - sh) * 45 / 100, rw = W * 36 / 100, rx = X + W - mx - rw, alto = H / 60 + 2; if (m == 1) { rx = X + W - mx - rw; re(rx, ry + alto * 3, rw, alto, 0x35332D); }
    re(rx, ry, rw, alto, 0x35332D); re(rx, ry + alto, rw, 1, P[m].l); re(rx + rw / 3, ry - 1, rw / 3, 1, P[m].s);
    if (m) for (int i = 0; i < 4; i++) re(X + mx, Y + H - pie - 8 - i * (H / 40 + 1), W / 5, 1, P[m].s);
    re(X + 3, Y + H - pie - (H / 26 + 2), W - 6, 1, P[m].s);
}
void maa_unidad(int x, int y, int l, int clase, int hay, int luz)
{
    uint32_t t = hay ? N : 0x0098968Cu; int g = l > 34 ? 2 : 1;
    if (clase == MAA_CARPETA) { int h = l * 72 / 100, q = y + (l - h) / 2; marco(x, q, l * 45 / 100, h / 3 + 2, 3, t, B); marco(x, q + h / 5, l, h - h / 5, 2, t, luz ? 0xFFE08A : B); re(x + 1, q + h / 5 + 1 + h / 9, l - 2, 1, t); return; }
    if (clase == MAA_DURO) { int h = l * 52 / 100, q = y + (l - h) / 2; marco(x, q, l, h, 3, t, B); marco(x + l / 8, q + h / 4, l * 3 / 4, h / 4 + 1, 1, t, hay ? 0xE8E6DC : B); re(x + l / 8, q + h - h / 4, l / 5, g, t); rr(x + l * 3 / 4, q + h - h / 4 - 2, 5, 5, 2, luz ? 0xF08A24 : t); return; }
    marco(x, y, l, l, 2, t, B); re(x + l - l / 8, y, l / 8, l / 10, hay ? 0xD8D6CC : 0xD8D6CC);      /* el disquete: su chapa y su etiqueta */
    marco(x + l / 4, y, l / 2, l * 36 / 100, 0, t, hay ? 0xD0CEC4 : B); re(x + l * 58 / 100, y + l / 12, l / 10, l / 5, t); marco(x + l / 6, y + l / 2, l * 2 / 3 + 1, l / 2, 0, t, luz ? 0xFFE08A : B);
    if (hay) for (int i = 1; i < 4; i++) re(x + l / 4, y + l / 2 + i * l / 9, l / 2, 1, 0x8A8A84);
}
void maa_expulsar(int cx, int cy, uint32_t c) { for (int i = 0; i < 6; i++) re(cx - i, cy - 6 + i, 2 * i + 1, 1, c); re(cx - 5, cy + 3, 11, 2, c); }
