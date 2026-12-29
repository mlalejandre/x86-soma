/* SOMA_1227_FICHAS: ver maq_ficha.h */
#include <stddef.h>
#include "maq_ficha.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "maq_foto.h"
#include "pc_aspecto.h"
#include "mac_aspecto.h"
#include "fb.h"
#include "web_font.h"
#include "thread.h"
__asm__(".section .rodata\n.balign 4\n.globl mfi_txt_ini\n.globl mfi_txt_fin\nmfi_txt_ini:\n.incbin \"src/apps/maq_fichas.txt\"\nmfi_txt_fin:\n.byte 0\n.balign 4\n.previous\n");
extern const char mfi_txt_ini[], mfi_txt_fin[];
struct tr { const char *p; uint32_t n; };                                         /* un trozo del texto */
#define MAX_F 32
#define MAX_L 2400
static struct { char t; uint8_t f; struct tr s; } g_l[MAX_L]; static int g_nl;
static struct { struct tr clave; int a, z; uint16_t anno; uint8_t mes, mac, ya; } g_fi[MAX_F]; static int g_nf; static uint8_t g_orden[MAX_F];
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (n < cap && d[n]) n++; for (; *s && n + 1 < cap; s++) d[n++] = *s; if (n < cap) d[n] = 0; }
static void catt(char *d, struct tr s, uint32_t cap) { uint32_t n = 0; while (n < cap && d[n]) n++; for (uint32_t i = 0; i < s.n && n + 1 < cap; i++) d[n++] = s.p[i]; if (n < cap) d[n] = 0; }
static struct tr T(const char *s) { struct tr r = { s, 0 }; while (s[r.n]) r.n++; return r; }
static int es(struct tr s, const char *q) { uint32_t i = 0; while (i < s.n && q[i] && s.p[i] == q[i]) i++; return i == s.n && !q[i]; }
/* la parte k de una linea: van separadas con « | » */
static struct tr parte(struct tr s, int k)
{
    uint32_t i = 0, a = 0; for (;; i++) if (i >= s.n || s.p[i] == '|') {
        if (!k) { while (a < i && s.p[a] == ' ') a++; while (i > a && s.p[i - 1] == ' ') i--; return (struct tr){ s.p + a, i - a }; }
        if (i >= s.n) return (struct tr){ s.p, 0 };
        k--; a = i + 1;
    }
}
static int numero(struct tr s, uint32_t *i) { int v = 0; while (*i < s.n && s.p[*i] == ' ') (*i)++; while (*i < s.n && s.p[*i] >= '0' && s.p[*i] <= '9' && v < 100000) v = v * 10 + s.p[(*i)++] - '0'; return v; }
static void lee(void)                            /* una sola vez, aunque la pidan a la vez la ventana y la Terminal */
{
    static int va; int cero = 0; if (__atomic_load_n(&va, __ATOMIC_ACQUIRE) == 2) return;
    if (!__atomic_compare_exchange_n(&va, &cero, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { while (__atomic_load_n(&va, __ATOMIC_ACQUIRE) != 2) thread_sleep(1); return; }
    const char *p = mfi_txt_ini, *fin = mfi_txt_fin; int nf = 0;
    while (p < fin) {
        const char *q = p; while (q < fin && *q != '\n') q++;
        uint32_t n = (uint32_t)(q - p); if (n && p[n - 1] == '\r') n--;
        if (n > 2 && p[0] == '[' && nf < MAX_F) { g_fi[nf].clave = (struct tr){ p + 1, n - 2 }; g_fi[nf].a = g_fi[nf].z = g_nl; nf++; }
        else if (n > 3 && nf && p[0] != '#' && p[1] == ':' && g_nl < MAX_L) {
            struct tr s = { p + 3, n - 3 }; g_l[g_nl].t = p[0]; g_l[g_nl].f = (uint8_t)(nf - 1); g_l[g_nl].s = s; g_nl++; g_fi[nf - 1].z = g_nl; uint32_t i = 0;
            if (p[0] == 'a') { g_fi[nf - 1].anno = (uint16_t)numero(s, &i); g_fi[nf - 1].mes = (uint8_t)numero(s, &i); } else if (p[0] == 't') g_fi[nf - 1].mac = s.p[0] == 'm'; else if (p[0] == 'j') g_fi[nf - 1].ya = s.p[0] == '1';
        }
        p = q + 1;
    }
    for (int i = 0; i < nf; i++) { int k = i; while (k && g_fi[g_orden[k - 1]].anno * 16 + g_fi[g_orden[k - 1]].mes > g_fi[i].anno * 16 + g_fi[i].mes) { g_orden[k] = g_orden[k - 1]; k--; } g_orden[k] = (uint8_t)i; }
    g_nf = nf; __atomic_store_n(&va, 2, __ATOMIC_RELEASE);
}
static int cuantas(int f, char t) { int n = 0; for (int i = g_fi[f].a; i < g_fi[f].z; i++) n += g_l[i].t == t; return n; }
static struct tr linea(int f, char t, int k) { for (int i = g_fi[f].a; i < g_fi[f].z; i++) if (g_l[i].t == t && !k--) return g_l[i].s; return (struct tr){ "", 0 }; }
int mfi_n(void) { lee(); return g_nf; }
int mfi_busca(const char *c) { lee(); for (int i = 0; i < g_nf; i++) if (es(g_fi[i].clave, c)) return i; return -1; }
const char *mfi_clave(int i, char *o, uint32_t max) { lee(); if (max) o[0] = 0; if (i >= 0 && i < g_nf) catt(o, g_fi[i].clave, max); return o; }
const char *mfi_nombre(int i, char *o, uint32_t max) { lee(); if (max) o[0] = 0; if (i >= 0 && i < g_nf) catt(o, linea(i, 'n', 0), max); return o; }

/* ---------------------------------------------------------------- pintar: dos aspectos, los mismos dibujos */
struct pal { uint32_t fondo, caja, borde, txt, dim, acento, acento2, bien, mal, barra; int r; };
static const struct pal PAL[2] = {
    { 0x0B1018, 0x172033, 0x2B3A54, 0xE8EEF8, 0x9AA8C0, 0x38BDF8, 0xFBBF24, 0x34D399, 0xF87171, 0x2A3952, 10 },
    { 0xFFFFFF, 0xFFFFFF, 0x000000, 0x000000, 0x55534C, 0x1E4FA3, 0xA3261B, 0x1F6B3B, 0xA3261B, 0xC9C8C0, 0 } };
static const struct pal *P; static int g_mac, g_cx0, g_cy0, g_cx1, g_cy1, g_pinta, g_mx, g_my;      /* el recorte de la hoja; g_pinta a 0: solo se mide */
enum { Z_VUELVE = 1, Z_HOJA, Z_FICHA, Z_FOTO, Z_GRANDE, Z_CIERRA, Z_RESP, Z_USA, Z_TODAS, Z_OTRA, Z_NADA, Z_PIEZA, Z_PASO };
enum { H_HISTORIA, H_DENTRO, H_PROGRAMAS, H_SABIAS, H_ESQUEMA, H_JUEGOS, H_N };      /* SOMA_1293_FICHAS_PC: las dos ultimas, solo en las fichas que las tienen */
static struct mfi *M;                             /* la que se esta pintando o pulsando */
#define g_z M->z
#define g_nz M->nz
#define O(c) (0xFF000000u | (c))
static void zona(int x, int y, int w, int h, int a, int id)
{
    if (!g_pinta || g_nz >= 160) return;
    int x1 = x + w, y1 = y + h; if (x < g_cx0) x = g_cx0; if (y < g_cy0) y = g_cy0; if (x1 > g_cx1) x1 = g_cx1; if (y1 > g_cy1) y1 = g_cy1;
    if (x1 > x && y1 > y) { g_z[g_nz].x = x; g_z[g_nz].y = y; g_z[g_nz].w = x1 - x; g_z[g_nz].h = y1 - y; g_z[g_nz].a = a; g_z[g_nz].id = id; g_nz++; }
}
static int en(int x, int y, int w, int h) { return g_mx >= x && g_my >= y && g_mx < x + w && g_my < y + h && g_mx >= g_cx0 && g_my >= g_cy0 && g_mx < g_cx1 && g_my < g_cy1; }
static void recorte(int x, int y, int w, int h) { int x1 = x + w, y1 = y + h; if (x < g_cx0) x = g_cx0; if (y < g_cy0) y = g_cy0; if (x1 > g_cx1) x1 = g_cx1; if (y1 > g_cy1) y1 = g_cy1; fb_set_clip(x, y, x1 > x ? x1 - x : 0, y1 > y ? y1 - y : 0); }
static void la_hoja(int x, int y, int w, int h) { g_cx0 = x; g_cy0 = y; g_cx1 = x + w; g_cy1 = y + h; fb_set_clip(x, y, w, h); }
static int fuera(int y, int h) { return !g_pinta || y >= g_cy1 || y + h <= g_cy0; }
static int an(struct tr s, int px, int neg) { return wf_width(s.p, s.n, wf_ui_px(px), neg ? WF_BOLD : 0); }
static void tx(int x, int y, int h, struct tr s, int px, uint32_t col, int neg) { if (fuera(y, h) || !s.n) return; int p = wf_ui_px(px); wf_draw(x, y + (h + p * 72 / 100) / 2, s.p, s.n, p, col, neg ? WF_BOLD : 0, 255); }
/* recortado a w; centro: 1, centrado */
static void txw(int x, int y, int w, int h, struct tr s, int px, uint32_t col, int neg, int centro) { if (fuera(y, h) || w <= 0) return; int a = centro ? an(s, px, neg) : 0; recorte(x, y, w, h); tx(a && a < w ? x + (w - a) / 2 : x, y, h, s, px, col, neg); recorte(g_cx0, g_cy0, g_cx1 - g_cx0, g_cy1 - g_cy0); }
static void re(int x, int y, int w, int h, uint32_t c) { if (!fuera(y, h) && w > 0 && h > 0) fb_fill_rect_alpha(x, y, w, h, O(c)); }
static void rr(int x, int y, int w, int h, int r, uint32_t argb) { if (!fuera(y, h) && w > 0 && h > 0) fb_fill_rrect_aa(x, y, w, h, r, argb); }
/* un parrafo, partido por palabras; devuelve la y de debajo */
static int parrafo(int x, int y, int w, struct tr s, int px, uint32_t col, int neg)
{
    int p = wf_ui_px(px), al = p * 146 / 100; uint32_t i = 0; if (w < 20) return y;
    while (i < s.n) {
        uint32_t f = i, u = i;                    /* f: hasta donde cabe; u: donde se busca */
        while (u < s.n) { uint32_t k = u; while (k < s.n && s.p[k] == ' ') k++; while (k < s.n && s.p[k] != ' ') k++; if (wf_width(s.p + i, k - i, p, neg ? WF_BOLD : 0) > w && f > i) break; f = u = k; }
        tx(x, y, al, (struct tr){ s.p + i, f - i }, px, col, neg); y += al; i = f; while (i < s.n && s.p[i] == ' ') i++;
    }
    return y;
}
static int alto_de(int w, struct tr s, int px, int neg) { int g = g_pinta; g_pinta = 0; int y = parrafo(0, 0, w, s, px, 0, neg); g_pinta = g; return y; }
static void caja(int x, int y, int w, int h)
{
    if (fuera(y, h + 3)) return;
    if (g_mac) { re(x + 2, y + 2, w, h, 0x55534C); re(x, y, w, h, 0); re(x + 1, y + 1, w - 2, h - 2, 0xFFFFFF); }
    else { rr(x, y, w, h, P->r, O(P->caja)); fb_stroke_rrect_aa(x, y, w, h, P->r, O(P->borde)); }
}
static int titulo(int x, int y, int w, const char *s)
{
    tx(x, y, 26, T(s), 15, g_mac ? P->txt : P->acento, 1); int a = an(T(s), 15, 1) + 12; if (w > a) re(x + a, y + 13, w - a, 1, g_mac ? 0 : P->borde); return y + 34;
}
/* un boton; devuelve su ancho. e: 1, elegido */
static int boton(int x, int y, int h, const char *s, int e, int a, int id)
{
    int w = an(T(s), 12, 1) + 26, d = en(x, y, w, h); if (fuera(y, h)) return w;
    if (g_mac) maa_boton(x, y, w, h, s, (e ? MAA_PUESTO : 0) | (d ? MAA_ENCIMA : 0), 0);
    else { rr(x, y, w, h, 8, O(e ? 0x0284C7 : d ? 0x2C3E66 : 0x223050)); tx(x + 13, y, h, T(s), 12, e || d ? 0xFFFFFF : P->txt, 1); }
    recorte(g_cx0, g_cy0, g_cx1 - g_cx0, g_cy1 - g_cy0); zona(x, y, w, h, a, id); return w;
}

/* ---------------------------------------------------------------- las fotos */
static int fotos(int f) { return cuantas(f, 'f') + cuantas(f, 'z'); }            /* y detras de ellas, los esquemas de otros (w) */
static struct tr foto_l(int f, int k) { int n = cuantas(f, 'f'), z = n + cuantas(f, 'z'); return k < n ? linea(f, 'f', k) : k < z ? linea(f, 'z', k - n) : linea(f, 'w', k - z); }
static struct mft_foto *foto(struct tr l) { char r[120]; r[0] = 0; catt(r, parte(l, 0), sizeof r); uint32_t i = 0; int a = numero(parte(l, 1), &i); return mft_da(r, a); }
static void chip(int x, int y, int w, int h, struct tr s)                          /* el procesador, mientras no esta su foto */
{
    int l = w < h ? w : h; l = l * 7 / 10; int cx = x + (w - l) / 2, cy = y + (h - l) / 2; if (l < 24 || fuera(y, h)) return;
    for (int i = 0; i < 9; i++) { int o = l / 12 + i * (l - l / 6) / 9 + l / 60; re(cx + o, cy - l / 18, l / 26 + 1, l + l / 9, 0xB9A25A); re(cx - l / 18, cy + o, l + l / 9, l / 26 + 1, 0xB9A25A); }
    rr(cx, cy, l, l, l / 24, O(0x2D2B33)); rr(cx + 2, cy + 2, l - 4, l - 4, l / 28, O(0x4A4753)); rr(cx + l / 5, cy + l / 5, l * 3 / 5, l * 3 / 5, l / 40, O(0xC9A94B)); rr(cx + l / 5 + 2, cy + l / 5 + 2, l * 3 / 5 - 4, l * 3 / 5 - 4, l / 44, O(0xDCC274));
    txw(cx + l / 5, cy + l / 2 - 14, l * 3 / 5, 28, s, l > 150 ? 18 : 12, 0x3A3010, 1, 1);
}
static void dibujo(int f, int k, int x, int y, int w, int h)
{
    static const char *const C[6] = { "8086", "386", "486", "pentium", "286", "mmx" }; int z = k >= cuantas(f, 'f');
    if (!g_fi[f].mac) { for (int i = 0; i < 6; i++) if (es(g_fi[f].clave, C[i])) pca_chip(x + w / 8, y + h / 8, w * 3 / 4, h * 3 / 4, i); }
    else if (z) chip(x, y, w, h, linea(f, 'k', 0));
    else { static const struct { const char *k; int d; } U[13] = { { "lisa", 9 }, { "apple1", 5 }, { "apple2", 6 }, { "plus", 0 }, { "128k", 0 }, { "512k", 0 }, { "se", 1 }, { "se30", 1 }, { "classic", 2 }, { "colorclassic", 2 }, { "performa580", 2 }, { "ii", 4 }, { "iix", 4 } }; int m = 3; for (int i = 0; i < 13; i++) if (es(g_fi[f].clave, U[i].k)) m = U[i].d; maa_compacto(x + w / 10, y + h / 12, w * 8 / 10, h * 10 / 12, m, 1); }
    recorte(g_cx0, g_cy0, g_cx1 - g_cx0, g_cy1 - g_cy0);
}
/* una foto dentro de ese hueco, entera; mientras no esta, un dibujo y por que. pie: con su texto y su autor debajo. Devuelve la y de debajo */
static int pinta_foto(struct mfi *m, int k, int x, int y, int w, int h, int pie)
{
    struct tr l = foto_l(m->cual, k); struct mft_foto *t = g_pinta && !fuera(y, h) ? foto(l) : 0;
    if (t) {
        if (g_mac) { re(x + 3, y + 3, w, h, 0x55534C); re(x, y, w, h, 0); re(x + 1, y + 1, w - 2, h - 2, 0xE9E8E2); } else { rr(x, y, w, h, P->r, O(0x060A11)); fb_stroke_rrect_aa(x, y, w, h, P->r, O(P->borde)); }
        int ok = t->est == MFT_LISTA;
        if (ok) {
            int m1 = g_mac ? 1 : 6, dw = w - 2 * m1, dh = (int)((int64_t)t->h * dw / t->w); if (dh > h - 2 * m1) { dh = h - 2 * m1; dw = (int)((int64_t)t->w * dh / t->h); }
            const uint32_t *v = mft_a_medida(t, dw, dh); if (v) fb_blit(x + (w - dw) / 2, y + (h - dh) / 2, v, dw, dh, dw); else ok = 0;
            if (pie) zona(x, y, w, h, Z_GRANDE, k);
        }
        if (!ok) {
            dibujo(m->cual, k, x + 4, y + 4, w - 8, h - (w > 150 ? 34 : 8)); int otra = t->est == MFT_SIN_RED || t->est == MFT_MAL;
            if (w > 150) txw(x + 8, y + h - 28, w - 16, 22, T(t->est == MFT_VIENE ? "Bajando la foto de Wikimedia Commons..." : t->est == MFT_SIN_RED ? "La foto necesita Internet. Pulsa para probar otra vez." : "No se pudo ver la foto. Pulsa para probar otra vez."), 11, P->dim, 0, 1);
            if (otra && pie) zona(x, y, w, h, Z_OTRA, k);
        }
    }
    y += h; if (!pie) return y;
    char c[260]; c[0] = 0; y += 8; y = parrafo(x, y, w, parte(l, 4), 13, P->txt, 1); cat(c, "Foto: ", sizeof c); catt(c, parte(l, 2), sizeof c); cat(c, ". Licencia: ", sizeof c); catt(c, parte(l, 3), sizeof c); cat(c, ". Wikimedia Commons, reducida.", sizeof c);
    return parrafo(x, y, w, T(c), 11, P->dim, 0);
}

/* ---------------------------------------------------------------- las hojas */
static int datos(int f, char t, int x, int y, int w)
{
    int lw = w * 34 / 100; if (lw > 170) lw = 170;
    for (int i = 0; i < cuantas(f, t); i++) {
        struct tr l = linea(f, t, i); int a = alto_de(lw - 10, parte(l, 0), 12, 0), b = alto_de(w - lw, parte(l, 1), 13, 1), h = (a > b ? a : b) + 10;
        if (i) re(x, y, w, 1, g_mac ? 0xC9C8C0 : P->borde);
        (void)parrafo(x, y + 6, lw - 10, parte(l, 0), 12, P->dim, 0); (void)parrafo(x + lw, y + 5, w - lw, parte(l, 1), 13, P->txt, 1); y += h;
    }
    return y;
}
static int parrafos(int f, char t, int x, int y, int w) { for (int i = 0; i < cuantas(f, t); i++) y = parrafo(x, y, w, linea(f, t, i), 14, P->txt, 0) + 12; return y; }
static int galeria_fotos(struct mfi *m, int x, int y, int w, int desde, int hasta)     /* la elegida, y debajo las demas en pequeno */
{
    int n = hasta - desde, k = m->foto; if (n < 1) return y;
    if (k < desde || k >= hasta) k = desde;
    int h = w * 72 / 100; if (h > 400) h = 400; y = pinta_foto(m, k, x, y, w, h, 1) + 10; if (n < 2) return y;
    int s = 10, tw = (w - s * 3) / 4, th = tw * 72 / 100; for (int i = 0; i < n; i++) { int cx = x + i * (tw + s); (void)pinta_foto(m, desde + i, cx, y, tw, th, 0); if (g_pinta) { if (desde + i == k && !fuera(y, th)) for (int b = 1; b < 4; b++) fb_stroke_rrect_aa(cx - b, y - b, tw + 2 * b, th + 2 * b, P->r, O(P->acento)); zona(cx, y, tw, th, Z_FOTO, desde + i); } }
    return y + th + 12;
}
/* SOMA_1237_QUE_INSTALAR: el sistema que mejor le va, los otros que valen y el que no */
static int instala(int f, int x, int y, int w, int pinta)
{
    int n = cuantas(f, 'o'), y0 = y; if (!n) return y;
    if (pinta) { int h = instala(f, 0, 0, w, 0) - 14; caja(x, y, w, h); if (!g_mac && !fuera(y, h)) rr(x, y + 12, 4, h - 24, 2, O(P->bien)); }
    int g = g_pinta; g_pinta = g && pinta; tx(x + 14, y + 8, 24, T("Qu\303\251 instalarle"), 15, g_mac ? P->txt : P->bien, 1); y += 38;
    for (int i = 0; i < n; i++) {
        struct tr l = linea(f, 'o', i), a = parte(l, 0), e; int no = a.n && a.p[0] == '-'; if (no) { a.p++; a.n--; }
        e = T(no ? "Mejor no" : i ? "Tambi\303\251n" : "Recomendado"); int ew = an(T("Recomendado"), 11, 1) + 16, k = w > 330 ? ew + 24 : 14, py = y; uint32_t c = no ? P->mal : i ? P->dim : P->bien;
        if (i) re(x + 14, y - 5, w - 28, 1, g_mac ? 0xC9C8C0 : P->borde);
        if (w > 330) { if (!fuera(y, 20)) { if (g_mac) { re(x + 14, y + 1, ew, 19, c); re(x + 15, y + 2, ew - 2, 17, i ? 0xFFFFFF : c); } else { rr(x + 14, y + 1, ew, 19, 9, (i ? 0x30000000u : 0xFF000000u) | c); } } txw(x + 14, y + 1, ew, 19, e, 11, i ? c : g_mac ? 0xFFFFFF : 0x06140E, 1, 1); }
        else { tx(x + k, y, 18, e, 11, c, 1); py += 18; }
        py = parrafo(x + k, py, w - k - 14, a, 14, no ? P->dim : P->txt, 1); y = parrafo(x + k, py + 1, w - k - 14, parte(l, 1), 12, P->dim, 0) + 11;
    }
    g_pinta = g; return y > y0 ? y + 14 : y;
}
const char *mfi_sistema(const char *clave, char *o, uint32_t max) { int f = mfi_busca(clave); if (max) o[0] = 0; if (f >= 0) catt(o, parte(linea(f, 'o', 0), 0), max); return o; }
static int hoja_historia(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, dos = w >= 700, n = cuantas(f, 'f'), iw = dos ? w * 44 / 100 : w, dx = dos ? x + iw + 26 : x, dw = dos ? w - iw - 26 : w, t = n ? n : fotos(f), yi = y; char a[8]; int v = g_fi[f].anno; for (int i = 3; i >= 0; i--) { a[i] = (char)('0' + v % 10); v /= 10; } a[4] = 0;
    yi = galeria_fotos(m, x, y, iw, 0, t); int yd = dos ? y : yi + 8;
    tx(dx, yd, 46, T(a), 38, g_mac ? P->txt : P->acento2, 1); int aw = an(T(a), 38, 1) + 16; int yl = yd + 5, hl = alto_de(dw - aw, linea(f, 'l', 0), 15, 1); (void)parrafo(dx + aw, hl < 34 ? yl + 7 : yl - 1, dw - aw, linea(f, 'l', 0), 15, P->txt, 1); yd += (hl > 46 ? hl : 46) + 10;
    if (g_fi[f].mac == g_mac && g_fi[f].ya) (void)boton(dx, yd, 28, "Usar este ordenador", 0, Z_USA, f); else tx(dx, yd, 28, T(!g_fi[f].ya ? "SOMA MAC todav\303\255a no lo enciende: est\303\241 en camino." : g_fi[f].mac ? "Este se enciende en SOMA MAC." : "Este se enciende en SOMA PC."), 12, P->dim, 0);
    yd += 40; int hd; { int g = g_pinta; g_pinta = 0; hd = datos(f, 'd', 0, 0, dw - 28); g_pinta = g; } caja(dx, yd, dw, hd + 14); (void)datos(f, 'd', dx + 14, yd + 6, dw - 28); yd += hd + 28; yd = instala(f, dx, yd, dw, 1);
    yd = parrafos(f, 'h', dx, yd, dw); return yi > yd ? yi : yd;
}
/* cuantos transistores, todos a la misma escala: los primeros no se ven, y esa es la gracia */
static const struct { const char *k, *n; uint32_t t; } TR[] = { { "6502", "6502", 3510 }, { "8086", "8086", 29000 }, { "68000", "68000", 68000 }, { "80286", "286", 134000 }, { "68020", "68020", 190000 }, { "68030", "68030", 273000 }, { "80386", "386", 275000 }, { "80486", "486", 1200000 }, { "68040", "68040", 1200000 }, { "Pentium", "Pentium", 3100000 }, { "MMX", "Pentium MMX", 4500000 } };
static void miles(char *o, uint32_t v, uint32_t cap) { char b[16]; int i = 15, c = 0; b[i] = 0; do { if (c && c % 3 == 0) b[--i] = '.'; b[--i] = (char)('0' + v % 10); c++; } while (v /= 10); cat(o, b + i, cap); }
static int barras(int f, int x, int y, int w)
{
    struct tr k = linea(f, 'k', 0); y = titulo(x, y, w, "Transistores, a la misma escala"); int lw = 98, vw = 76, bw = w - lw - vw; if (bw < 40) return y;
    for (uint32_t i = 0; i < sizeof TR / sizeof *TR; i++) {
        int si = es(k, TR[i].k), a = (int)((uint64_t)(uint32_t)bw * TR[i].t / 4500000u); if (a < 1) a = 1; char v[20]; v[0] = 0; miles(v, TR[i].t, sizeof v);
        tx(x, y, 22, T(TR[i].n), 12, si ? P->txt : P->dim, si); if (g_mac) { re(x + lw, y + 4, a, 14, 0); if (!si && a > 2) re(x + lw + 1, y + 5, a - 2, 12, 0xC9C8C0); } else rr(x + lw, y + 4, a, 14, a > 6 ? 3 : 0, O(si ? P->acento2 : P->barra));
        tx(x + lw + a + 7, y, 22, T(v), 11, si ? P->txt : P->dim, si); y += 23;
    }
    return y + 8;
}
static int hoja_dentro(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, dos = w >= 700, n = cuantas(f, 'f'), t = fotos(f), iw = dos ? w * 44 / 100 : w, dx = dos ? x + iw + 26 : x, dw = dos ? w - iw - 26 : w, yi = y, yd;
    if (t > n) yi = galeria_fotos(m, x, y, iw, n, t); else { int h = iw * 60 / 100; if (h > 320) h = 320; caja(x, y, iw, h); if (!fuera(y, h)) { chip(x, y, iw, h, linea(f, 'k', 0)); recorte(g_cx0, g_cy0, g_cx1 - g_cx0, g_cy1 - g_cy0); } yi = y + h + 14; }
    yi = barras(f, x, yi + 4, iw); yd = dos ? y : yi + 6; int hd; { int g = g_pinta; g_pinta = 0; hd = datos(f, 'p', 0, 0, dw - 28); g_pinta = g; } caja(dx, yd, dw, hd + 14); (void)datos(f, 'p', dx + 14, yd + 6, dw - 28); yd += hd + 28;
    yd = parrafos(f, 'i', dx, yd, dw); return yi > yd ? yi : yd;
}
static void dibujito(char t, int x, int y, uint32_t c)                             /* 30 x 30: una pantalla de texto, una ventana o un disquete */
{
    if (fuera(y, 30)) return;
    uint32_t f = g_mac ? 0xFFFFFF : 0x0B1018, b = g_mac ? 0 : c; rr(x, y, 30, 28, g_mac ? 0 : 5, O(b)); rr(x + 1, y + 1, 28, 26, g_mac ? 0 : 4, O(f));
    if (t == 's') { re(x + 6, y + 7, 2, 2, b); re(x + 8, y + 9, 2, 2, b); re(x + 10, y + 11, 2, 2, b); re(x + 8, y + 13, 2, 2, b); re(x + 6, y + 15, 2, 2, b); re(x + 14, y + 17, 9, 2, b); }
    else if (t == 'e') { re(x + 1, y + 7, 28, 1, b); re(x + 4, y + 3, 3, 3, b); re(x + 6, y + 11, 11, 1, b); re(x + 6, y + 11, 1, 10, b); re(x + 16, y + 11, 1, 10, b); re(x + 6, y + 20, 11, 1, b); re(x + 13, y + 15, 11, 9, b); re(x + 14, y + 18, 9, 5, f); }
    else { re(x + 8, y + 2, 14, 9, b); re(x + 17, y + 4, 3, 5, f); re(x + 6, y + 15, 18, 12, b); re(x + 8, y + 18, 14, 1, f); re(x + 8, y + 21, 14, 1, f); }
}
static int tarjetas(int f, char t, int x, int y, int w, const char *tit)
{
    int n = cuantas(f, t), col = w >= 860 ? 3 : w >= 540 ? 2 : 1, s = 12, cw = (w - (col - 1) * s) / col; if (!n) return y;
    y = titulo(x, y, w, tit);
    for (int i = 0; i < n; i += col) {
        int h = 0; for (int j = i; j < n && j < i + col; j++) { struct tr l = linea(f, t, j); int a = alto_de(cw - 66, parte(l, 0), 14, 1) + alto_de(cw - 66, parte(l, 1), 12, 0) + 20; if (a > h) h = a; } if (h < 52) h = 52;
        for (int j = i; j < n && j < i + col; j++) { struct tr l = linea(f, t, j); int cx = x + (j - i) * (cw + s); caja(cx, y, cw, h); dibujito(t, cx + 12, y + 12, t == 's' ? P->acento : t == 'e' ? 0xA78BFA : P->acento2); int b = parrafo(cx + 54, y + 9, cw - 66, parte(l, 0), 14, P->txt, 1); (void)parrafo(cx + 54, b, cw - 66, parte(l, 1), 12, P->dim, 0); }
        y += h + s;
    }
    return y + 8;
}
static int hoja_programas(struct mfi *m, int x, int y, int w) { int f = m->cual; y = instala(f, x, y, w, 1); y = tarjetas(f, 's', x, y, w, "Sistemas operativos"); y = tarjetas(f, 'e', x, y, w, "Ventanas y escritorios"); return tarjetas(f, 'g', x, y, w, "Lo que todo el mundo usaba"); }
static int hoja_sabias(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, n = cuantas(f, 'c'), col = w >= 700 ? 2 : 1, s = 14, cw = (w - (col - 1) * s) / col;
    for (int i = 0; i < n; i += col) {
        int h = 0; for (int j = i; j < n && j < i + col; j++) { struct tr l = linea(f, 'c', j); int q = (j == n - 1 && col == 2 && n % 2 ? w : cw) - 78, a = alto_de(q, parte(l, 0), 16, 1) + alto_de(q, parte(l, 1), 14, 0) + 30; if (a > h) h = a; }
        for (int j = i; j < n && j < i + col; j++) {
            struct tr l = linea(f, 'c', j); int cx = x + (j - i) * (cw + s), ww = j == n - 1 && col == 2 && n % 2 ? w : cw; char k[4] = { (char)('1' + j), 0 }; caja(cx, y, ww, h); tx(cx + 20, y + 10, 44, T(k), 34, g_mac ? 0 : P->acento2, 1);
            int b = parrafo(cx + 60, y + 14, ww - 78, parte(l, 0), 16, g_mac ? P->txt : P->acento, 1); (void)parrafo(cx + 60, b + 2, ww - 78, parte(l, 1), 14, P->txt, 0); }
        y += h + s;
    }
    /* las preguntas: SOMA_1293_FICHAS_PC, varias, y cuantas se llevan acertadas */
    int nq = cuantas(f, 'q'), dadas = 0, bien = 0; if (nq > MFI_PREG) nq = MFI_PREG;
    y = titulo(x, y + 6, w, "\302\277Y t\303\272, qu\303\251 dices?");
    for (int q = 0; q < nq; q++) {
        int resp = m->resp[q]; if (nq > 1) { char t[40]; t[0] = 0; cat(t, "Pregunta ", sizeof t); miles(t, (uint32_t)q + 1, sizeof t); cat(t, " de ", sizeof t); miles(t, (uint32_t)nq, sizeof t); tx(x, y, 18, T(t), 11, g_mac ? P->dim : P->acento, 1); y += 19; }
        y = parrafo(x, y, w, linea(f, 'q', q), 16, P->txt, 1) + 8;
        for (int i = 0; i < 3; i++) {
            struct tr l = linea(f, 'r', q * 3 + i); int ok = l.n && l.p[0] == '*', dada = resp >= 0, e = en(x, y, w, 36); if (ok) { l.p++; l.n--; }
            if (dada && resp == i) { dadas++; bien += ok; }
            uint32_t c = dada && ok ? P->bien : dada && resp == i ? P->mal : P->txt; caja(x, y, w, 36); if (!dada && e && !fuera(y, 36)) { if (g_mac) re(x + 1, y + 1, w - 2, 34, 0xE9E8E2); else rr(x + 1, y + 1, w - 2, 34, 9, O(0x223050)); }
            tx(x + 16, y, 36, l, 14, c, (dada && ok) || (!dada && e)); if (dada && (ok || resp == i)) { struct tr r = T(ok ? "S\303\255" : "No"); tx(x + w - 16 - an(r, 13, 1), y, 36, r, 13, c, 1); }
            if (!dada) zona(x, y, w, 36, Z_RESP, q * 4 + i);
            y += 44;
        }
        if (resp >= 0) y = parrafo(x, y + 2, w, linea(f, 'x', q), 14, P->txt, 0) + 8;
        y += nq > 1 ? 16 : 0;
    }
    if (nq > 1 && dadas == nq) { char t[90]; t[0] = 0; cat(t, "Has acertado ", sizeof t); miles(t, (uint32_t)bien, sizeof t); cat(t, " de ", sizeof t); miles(t, (uint32_t)nq, sizeof t); cat(t, bien == nq ? ". \302\241Pleno!" : bien * 2 >= nq ? ". Nada mal." : ". Otra vuelta a la ficha y lo clavas.", sizeof t); y = parrafo(x, y, w, T(t), 17, bien * 2 >= nq ? P->bien : P->acento2, 1) + 8; }
    return y;
}

/* ---------------------------------------------------------------- SOMA_1293_FICHAS_PC: el esquema: las piezas del chip en una rejilla de 24 x 15, los cables que las unen, y el viaje de una
 * instruccion paso a paso. Lo dibuja SOMA con las lineas B, U y W de la ficha: no hace falta Internet */
#define ES_W 24
#define ES_H 15
struct pza { int x, y, w, h, c; };
static struct pza pieza(int f, int k, int x, int y, int u)
{
    struct tr g = parte(linea(f, 'B', k), 0); uint32_t i = 0; int v[5]; for (int j = 0; j < 5; j++) v[j] = numero(g, &i);
    return (struct pza){ x + v[0] * u, y + v[1] * u, v[2] * u, v[3] * u, v[4] > 6 ? 0 : v[4] };
}
static uint32_t tinte(int c) { static const uint32_t N[7] = { 0x64748B, 0x38BDF8, 0xFBBF24, 0x34D399, 0xA78BFA, 0xF472B6, 0xFB923C }, B[7] = { 0x55534C, 0x1E4FA3, 0x8A5A00, 0x1F6B3B, 0x5B3A9E, 0xA3266B, 0xA34A00 }; return (g_mac ? B : N)[c]; }
static void punta(int x, int y, int dx, int dy, int l, uint32_t c) { for (int i = 0; i < l; i++) { int a = i * 2 / 3; if (dx) re(x - dx * i - (dx > 0), y - a, 1, 2 * a + 1, c); else re(x - a, y - dy * i - (dy > 0), 2 * a + 1, 1, c); } }
static void cable(struct pza a, struct pza b, int dos, int u, uint32_t c)
{
    int g = u > 24 ? 4 : u > 15 ? 3 : 2, l = u > 24 ? 9 : 6, y0 = a.y > b.y ? a.y : b.y, y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h, x0 = a.x > b.x ? a.x : b.x, x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w;
    if (y1 > y0) { int y = (y0 + y1) / 2, d = b.x > a.x ? 1 : -1, p = d > 0 ? a.x + a.w : a.x, q = d > 0 ? b.x : b.x + b.w, t = dos ? l - 1 : 0; if (d > 0) re(p + t, y - g / 2, q - p - t - l + 1, g, c); else re(q + l - 1, y - g / 2, p - q - t - l + 1, g, c); punta(q, y, d, 0, l, c); if (dos) punta(p, y, -d, 0, l, c); }
    else if (x1 > x0) { int x = (x0 + x1) / 2, d = b.y > a.y ? 1 : -1, p = d > 0 ? a.y + a.h : a.y, q = d > 0 ? b.y : b.y + b.h, t = dos ? l - 1 : 0; if (d > 0) re(x - g / 2, p + t, g, q - p - t - l + 1, c); else re(x - g / 2, q + l - 1, g, p - q - t - l + 1, c); punta(x, q, 0, d, l, c); if (dos) punta(x, p, 0, -d, l, c); }
}
static int en_paso(int f, int paso, int k) { struct tr g = parte(linea(f, 'W', paso - 1), 0); uint32_t i = 0; while (i < g.n) { if (g.p[i] < '0' || g.p[i] > '9') { i++; continue; } if (numero(g, &i) == k) return 1; } return 0; }
static void silicio(struct mfi *m, int x, int y, int u)
{
    int f = m->cual, n = cuantas(f, 'B'), w = ES_W * u, h = ES_H * u; if (fuera(y, h)) return;
    if (g_mac) { re(x, y, w, h, 0); re(x + 1, y + 1, w - 2, h - 2, 0xF1F0EA); } else { rr(x, y, w, h, 8, O(0x0E1626)); fb_stroke_rrect_aa(x, y, w, h, 8, O(0x8A7A3C)); }
    int q = u / 4 < 3 ? 3 : u / 4; for (int i = 1; i < ES_W; i++) { re(x + i * u - q / 2, y + 3, q, q, 0xB9A25A); re(x + i * u - q / 2, y + h - 3 - q, q, q, 0xB9A25A); }      /* los bornes de oro del borde */
    for (int i = 1; i < ES_H; i++) { re(x + 3, y + i * u - q / 2, q, q, 0xB9A25A); re(x + w - 3 - q, y + i * u - q / 2, q, q, 0xB9A25A); }
    for (int i = 0; i < cuantas(f, 'U'); i++) { struct tr l = linea(f, 'U', i); uint32_t p = 0; int a = numero(l, &p), b = numero(l, &p), d = numero(l, &p); if (a < n && b < n) { int si = m->paso ? en_paso(f, m->paso, a) && en_paso(f, m->paso, b) : m->pieza == a + 1 || m->pieza == b + 1; cable(pieza(f, a, x, y, u), pieza(f, b, x, y, u), d == 2, u, si ? P->acento2 : g_mac ? 0x55534C : 0x64748B); } }
    for (int i = 0; i < n; i++) {
        struct pza p = pieza(f, i, x, y, u); struct tr nom = parte(linea(f, 'B', i), 1); uint32_t c = tinte(p.c); int si = m->paso ? en_paso(f, m->paso, i) : m->pieza == i + 1, e = en(p.x, p.y, p.w, p.h), px = u > 26 ? 14 : u > 19 ? 12 : 10;
        if (g_mac) { re(p.x, p.y, p.w, p.h, c); re(p.x + 2, p.y + 2, p.w - 4, p.h - 4, si ? c : e ? 0xE9E8E2 : 0xFFFFFF); }
        else { rr(p.x, p.y, p.w, p.h, 6, O(0x172033)); rr(p.x, p.y, p.w, p.h, 6, (si ? 0xF0000000u : e ? 0x70000000u : 0x38000000u) | c); fb_stroke_rrect_aa(p.x, p.y, p.w, p.h, 6, O(c)); }
        if (si && !g_mac) fb_stroke_rrect_aa(p.x - 2, p.y - 2, p.w + 4, p.h + 4, 8, O(0xFFFFFF));
        int a = alto_de(p.w - 10, nom, px, 1); while (a > p.h - 4 && px > 9) a = alto_de(p.w - 10, nom, --px, 1);
        recorte(p.x + 2, p.y + 1, p.w - 4, p.h - 2); { int q0 = wf_ui_px(px), al = q0 * 146 / 100, ty = p.y + (p.h - a) / 2; uint32_t k = 0; if (ty < p.y + 1) ty = p.y + 1;
            while (k < nom.n) { uint32_t fin = k, v = k; while (v < nom.n) { uint32_t r = v; while (r < nom.n && nom.p[r] == ' ') r++; while (r < nom.n && nom.p[r] != ' ') r++; if (wf_width(nom.p + k, r - k, q0, WF_BOLD) > p.w - 10 && fin > k) break; fin = v = r; }
                struct tr t = { nom.p + k, fin - k }; tx(p.x + (p.w - an(t, px, 1)) / 2, ty, al, t, px, si ? (g_mac ? 0xFFFFFF : 0x0B1018) : P->txt, 1); ty += al; k = fin; while (k < nom.n && nom.p[k] == ' ') k++; } }
        recorte(g_cx0, g_cy0, g_cx1 - g_cx0, g_cy1 - g_cy0); zona(p.x, p.y, p.w, p.h, Z_PIEZA, i + 1);
    }
}
/* lo que se cuenta al lado: el paso, la pieza elegida o, si no hay nada elegido, que hacer y que es cada color */
static int cuenta(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, n = cuantas(f, 'W'); static const char *const L[6] = { "Habla con el exterior", "Entiende y manda", "Hace las cuentas", "Guarda n\303\272meros", "Memoria r\303\241pida", "Lo nuevo de este" };
    if (n) { char b[40]; b[0] = 0; int bw; if (!m->paso) bw = boton(x, y, 28, "El viaje de una instrucci\303\263n", 1, Z_PASO, 1); else { bw = boton(x, y, 28, m->paso < n ? "Siguiente paso" : "Otra vez", 1, Z_PASO, m->paso < n ? m->paso + 1 : 1) + 8; if (m->paso > 1) bw += boton(x + bw, y, 28, "Anterior", 0, Z_PASO, m->paso - 1) + 8; (void)boton(x + bw, y, 28, "Parar", 0, Z_PASO, 0); } (void)b; y += 42; }
    if (m->paso) { char t[40]; t[0] = 0; cat(t, "Paso ", sizeof t); miles(t, (uint32_t)m->paso, sizeof t); cat(t, " de ", sizeof t); miles(t, (uint32_t)n, sizeof t); tx(x, y, 20, T(t), 12, P->acento2, 1); return parrafo(x, y + 24, w, parte(linea(f, 'W', m->paso - 1), 1), 15, P->txt, 0) + 10; }
    if (m->pieza) { struct tr l = linea(f, 'B', m->pieza - 1); uint32_t i = 0; struct tr g = parte(l, 0); int c = 0; for (int k = 0; k < 5; k++) c = numero(g, &i); if (c > 6) c = 0; y = parrafo(x, y, w, parte(l, 1), 17, tinte(c), 1) + 6; return parrafo(x, y, w, parte(l, 2), 14, P->txt, 0) + 10; }
    y = parrafo(x, y, w, T("Pulsa una pieza para saber qu\303\251 hace."), 14, P->txt, 0) + 8;
    for (int c = 1; c < 7; c++) { int hay = 0; for (int k = 0; k < cuantas(f, 'B'); k++) hay |= pieza(f, k, 0, 0, 1).c == c; if (!hay) continue; rr(x, y + 4, 14, 14, g_mac ? 0 : 4, O(tinte(c))); tx(x + 22, y, 22, T(L[c - 1]), 12, P->dim, 0); y += 23; }
    return y + 8;
}
/* las patillas, vistas desde arriba: la 1, junto a la muesca, y se cuentan dando la vuelta */
static int patillas(int f, int x, int y, int w)
{
    struct tr l = linea(f, 'P', 0), s = parte(l, 0); if (!s.n) return y;
    struct tr p[64]; int n = 0; for (uint32_t i = 0; i < s.n && n < 64;) { while (i < s.n && s.p[i] == ' ') i++; uint32_t a = i; while (i < s.n && s.p[i] != ' ') i++; if (i > a) p[n++] = (struct tr){ s.p + a, i - a }; }
    y = titulo(x, y, w, "Sus patillas"); y = parrafo(x, y, w, parte(l, 1), 14, P->txt, 0) + 12;
    int fi = n / 2, al = 19, cw = w > 460 ? 170 : w * 36 / 100, cx = x + (w - cw) / 2, h = fi * al + 16; if (!fuera(y, h)) { rr(cx, y, cw, h, 6, O(0x2D2B33)); rr(cx + cw / 2 - 11, y - 1, 22, 12, 6, O(P->fondo)); }
    for (int i = 0; i < n; i++) {
        int iz = i < fi, fl = iz ? i : n - 1 - i, py = y + 8 + fl * al; struct tr t = p[i]; char q[6]; q[0] = 0; miles(q, (uint32_t)i + 1, sizeof q);
        int dir = t.p[0] == 'A' && t.n > 1 && (t.p[1] == 'D' || (t.p[1] >= '0' && t.p[1] <= '9')), luz = es(t, "GND") || es(t, "VCC"); uint32_t c = tinte(luz ? 5 : dir ? 1 : 2); int tw = an(t, 12, 1);
        re(iz ? cx - 16 : cx + cw, py + 6, 16, 7, 0xB9A25A); tx(iz ? cx - 24 - tw : cx + cw + 24, py, al, t, 12, c, 1); struct tr z = T(q); tx(iz ? cx + 8 : cx + cw - 8 - an(z, 11, 0), py, al, z, 11, 0xC8C8D0, 0);
    }
    return y + h + 18;
}
static int hoja_esquema(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, dos = w >= 820, dw = dos ? w * 62 / 100 : w, u = dw / ES_W; if (u < 6) u = 6;
    silicio(m, x, y, u); int y1 = y + ES_H * u + 14, y2 = cuenta(m, dos ? x + ES_W * u + 24 : x, dos ? y : y1, dos ? w - ES_W * u - 24 : w); y = (y1 > y2 ? y1 : y2) + 6;
    y = patillas(f, x, y, w); int n = fotos(f), t = n + cuantas(f, 'w'); if (t > n) { y = titulo(x, y, w, "El esquema completo"); int iw = w > 760 ? 760 : w; y = galeria_fotos(m, x + (w - iw) / 2, y, iw, n, t); }
    return y;
}
static int hoja_juegos(struct mfi *m, int x, int y, int w)
{
    int f = m->cual, n = cuantas(f, 'G'), col = w >= 860 ? 3 : w >= 540 ? 2 : 1, s = 12, cw = (w - (col - 1) * s) / col; y = parrafos(f, 'J', x, y, w); y = titulo(x, y, w, "A lo que m\303\241s se jugaba");
    for (int i = 0; i < n; i += col) {
        int h = 0; for (int j = i; j < n && j < i + col; j++) { struct tr l = linea(f, 'G', j); int a = alto_de(cw - 78, parte(l, 0), 14, 1) + alto_de(cw - 78, parte(l, 2), 11, 1) + alto_de(cw - 78, parte(l, 3), 12, 0) + 22; if (a > h) h = a; }
        for (int j = i; j < n && j < i + col; j++) { struct tr l = linea(f, 'G', j); int cx = x + (j - i) * (cw + s); caja(cx, y, cw, h); tx(cx + 13, y + 10, 24, parte(l, 1), 17, P->acento2, 1); if (!fuera(y + 38, 20)) { re(cx + 15, y + 40, 34, 14, g_mac ? 0 : P->barra); re(cx + 20, y + 46, 8, 2, g_mac ? 0xFFFFFF : P->txt); re(cx + 23, y + 43, 2, 8, g_mac ? 0xFFFFFF : P->txt); re(cx + 36, y + 47, 4, 4, P->mal); re(cx + 42, y + 43, 4, 4, P->acento); }
            int b = parrafo(cx + 66, y + 9, cw - 78, parte(l, 0), 14, P->txt, 1); b = parrafo(cx + 66, b, cw - 78, parte(l, 2), 11, g_mac ? P->acento : 0xA78BFA, 1); (void)parrafo(cx + 66, b + 1, cw - 78, parte(l, 3), 12, P->dim, 0); }
        y += h + s;
    }
    return parrafo(x, y + 4, w, T("Son los que marcaron aquellos a\303\261os, no una clasificaci\303\263n: nadie llev\303\263 la cuenta por procesador. El a\303\261o es el del estreno, a veces en otro ordenador. Los juegos los pones t\303\272."), 12, P->dim, 0) + 8;
}
static int hoja(struct mfi *m, int x, int y, int w) { return m->hoja == 0 ? hoja_historia(m, x, y, w) : m->hoja == 1 ? hoja_dentro(m, x, y, w) : m->hoja == 2 ? hoja_programas(m, x, y, w) : m->hoja == H_ESQUEMA ? hoja_esquema(m, x, y, w) : m->hoja == H_JUEGOS ? hoja_juegos(m, x, y, w) : hoja_sabias(m, x, y, w); }
static int tiene(int f, int h) { return h == H_ESQUEMA ? cuantas(f, 'B') > 0 : h == H_JUEGOS ? cuantas(f, 'G') > 0 : 1; }
static const uint8_t ORDEN_H[H_N] = { H_HISTORIA, H_DENTRO, H_ESQUEMA, H_PROGRAMAS, H_JUEGOS, H_SABIAS };

/* la linea del tiempo: todos, del mas viejo al mas nuevo; los PC, por arriba, y los Mac, por debajo */
#define TIEMPO_H 74
/* SOMA_1252: ya son treinta y los nombres se pisaban o no salian. Los de los Mac van en dos filas, y ninguno se pinta encima de otro: primero, el del raton y el elegido */
static struct { int f, a, b; } g_rot[96]; static int g_nrot;
static int cabe(int fila, int a, int b) { for (int i = 0; i < g_nrot; i++) if (g_rot[i].f == fila && a < g_rot[i].b + 5 && b > g_rot[i].a - 5) return 0; if (g_nrot >= 96) return 0; g_rot[g_nrot].f = fila; g_rot[g_nrot].a = a; g_rot[g_nrot++].b = b; return 1; }
static void tiempo(struct mfi *m, int x, int y, int w)
{
    int n = g_nf, cw = w / n, my = y + 32, sobre = -1; g_nrot = 0; if (g_mac) { re(x, y, w, TIEMPO_H, 0xF1F0EA); re(x, y, w, 1, 0); } else { re(x, y, w, TIEMPO_H, 0x111827); re(x, y, w, 1, P->borde); }
    int x0 = x + (w - cw * n) / 2; re(x0 + cw / 2, my, cw * (n - 1), 2, g_mac ? 0 : P->borde); int ant = 0;
    for (int i = 0; i < n; i++) {
        int f = g_orden[i], cx = x0 + i * cw, si = f == m->cual, e = en(cx, y + 1, cw, TIEMPO_H - 1), mac = g_fi[f].mac; uint32_t c = mac ? (g_mac ? 0xA3261B : 0xF472B6) : (g_mac ? 0x1E4FA3 : 0x38BDF8); if (e) sobre = f;
        int r = si ? 8 : e ? 7 : 5; rr(cx + cw / 2 - r, my + 1 - r, 2 * r, 2 * r, r, O(c)); if (!g_fi[f].ya && !si) rr(cx + cw / 2 - r + 2, my + 1 - r + 2, 2 * r - 4, 2 * r - 4, r - 2, O(g_mac ? 0xF1F0EA : 0x111827));
        zona(cx, y + 1, cw, TIEMPO_H - 1, Z_FICHA, f);
    }
    for (int q = 0; q < 3; q++) for (int i = 0; i < n; i++) {
        int f = g_orden[i], si = f == m->cual, e = f == sobre, mac = g_fi[f].mac; if (q != (e ? 0 : si ? 1 : 2)) continue;
        struct tr b = linea(f, 'b', 0); int neg = si || e, a = an(b, 10, neg), tx0 = x0 + i * cw + (cw - a) / 2; if (tx0 < x + 4) tx0 = x + 4; if (tx0 + a > x + w - 4) tx0 = x + w - 4 - a;
        for (int k = 0; k < (mac ? 2 : 1); k++) if (cabe(mac ? 1 + k : 0, tx0, tx0 + a)) { tx(tx0, mac ? my + 9 + 14 * k : my - 26, 16, b, 10, neg ? P->txt : P->dim, neg); break; }
    }
    for (int i = 0; i < n; i++) if (g_fi[g_orden[i]].anno != ant) {
        int v = ant = g_fi[g_orden[i]].anno, mac = g_fi[g_orden[i]].mac; char t[6]; for (int k = 3; k >= 0; k--) { t[k] = (char)('0' + v % 10); v /= 10; } t[4] = 0;
        int a = an(T(t), 10, 0), tx0 = x0 + i * cw + (cw - a) / 2; if (cabe(!mac, tx0, tx0 + a)) tx(tx0, mac ? my - 25 : my + 10, 14, T(t), 10, g_mac ? 0x55534C : 0x6B7A94, 0);
    }
    (void)sobre;
}
void mfi_abre(struct mfi *m, int estilo, int cual) { lee(); if (cual < 0 || cual >= g_nf) return; m->estilo = estilo; m->cual = cual; m->hoja = m->des = m->foto = m->grande = m->pieza = m->paso = m->b.agarre = 0; for (int i = 0; i < MFI_PREG; i++) m->resp[i] = -1; }
static void cambia(struct mfi *m, int cual) { int h = m->hoja; mfi_abre(m, m->estilo, cual); m->hoja = tiene(m->cual, h) ? h : 0; }
#define CAB_H 84
void mfi_pinta(struct mfi *m, int x, int y, int w, int h, int mx, int my)
{
    static const char *const H[H_N] = { "Historia", "Por dentro", "Programas", "\302\277Sab\303\255as que...?", "Esquema", "Juegos" };
    lee(); if (m->cual < 0 || w < 120 || h < 120) return;
    M = m; g_nz = 0; g_pinta = 1; g_mac = m->estilo; P = &PAL[g_mac]; g_mx = mx; g_my = my; m->x = x; m->y = y; m->w = w; m->h = h; int f = m->cual;
    la_hoja(x, y, w, h); re(x, y, w, h, P->fondo); zona(x, y, w, h, Z_NADA, 0);
    /* arriba: volver, el nombre y las hojas */
    int bx = x + 16; bx += boton(bx, y + 10, 28, "\342\200\271 Volver", 0, Z_VUELVE, 0) + 16; txw(bx, y + 8, x + w - bx - 16, 32, linea(f, 'n', 0), 20, P->txt, 1, 0);
    int hy = y + 46; bx = x + 16; for (int k = 0; k < H_N; k++) { int i = ORDEN_H[k]; if (!tiene(f, i)) continue; int bw = an(T(H[i]), 12, 1) + 26; if (bx + bw > x + w - 10 && hy == y + 46 && h >= 300) { hy += 34; bx = x + 16; } bx += boton(bx, hy, 28, H[i], m->hoja == i, Z_HOJA, i) + 8; }
    int cab = CAB_H + hy - (y + 46);
    { int a, b, c, va = mft_todas_va(&a, &b, &c); char t[80]; t[0] = 0; if (va) { cat(t, "Fotos: ", sizeof t); miles(t, (uint32_t)(a + c), sizeof t); cat(t, " de ", sizeof t); miles(t, (uint32_t)b, sizeof t); tx(x + w - 16 - an(T(t), 12, 0), hy, 28, T(t), 12, P->dim, 0); }
      else { const char *s = "Bajar todas las fotos"; int bw = an(T(s), 12, 1) + 26; if (x + w - 16 - bw > bx + 10) (void)boton(x + w - 16 - bw, hy, 28, s, 0, Z_TODAS, 0); } }
    re(x, y + cab - 1, w, 1, g_mac ? 0 : P->borde);
    int th = h >= 380 && w >= 420 ? TIEMPO_H : 0, cy = y + cab, ch = h - cab - th, m0 = w > 1000 ? 28 : 18, ww = w - 2 * m0 - 10; if (ww > 1120) { m0 += (ww - 1120) / 2; ww = 1120; }
    if (th) tiempo(m, x, y + h - th, w);
    g_pinta = 0; la_hoja(x, cy, w, ch); m->alto = hoja(m, 0, 0, ww) + 34; g_pinta = 1; m->visto = ch; int max = m->alto - ch; if (max < 0) max = 0; if (m->des > max) m->des = max; if (m->des < 0) m->des = 0;
    la_hoja(x, cy, w, ch); (void)hoja(m, x + m0, cy + 18 - m->des, ww);
    la_hoja(x, cy, w, ch); mba_pon(&m->b, g_mac, x + w - MBA_W, cy, MBA_W, ch, m->des, ch, m->alto, ch - 60); mba_pinta(&m->b, mx, my);      /* SOMA_1252_BARRAS */
    if (m->grande) {                             /* una foto a lo grande */
        la_hoja(x, y, w, h); g_nz = 0; fb_fill_rect_alpha(x, y, w, h, 0xD8000000u); zona(x, y, w, h, Z_CIERRA, 0); const struct pal *q = P; int k = m->grande - 1; struct tr l = foto_l(f, k); struct mft_foto *t = foto(l);
        if (t->est == MFT_LISTA) { int dw = w - 60, dh = (int)((int64_t)t->h * dw / t->w), hm = h - 110; if (dh > hm) { dh = hm; dw = (int)((int64_t)t->w * dh / t->h); } if (dw > t->w) { dw = t->w; dh = t->h; } int px = x + (w - dw) / 2, py = y + 22 + (hm - dh) / 2; re(px - 1, py - 1, dw + 2, dh + 2, 0xFFFFFF); const uint32_t *v = mft_a_medida(t, dw, dh); if (v) fb_blit(px, py, v, dw, dh, dw); }
        char c[260]; c[0] = 0; cat(c, "Foto: ", sizeof c); catt(c, parte(l, 2), sizeof c); cat(c, ". Licencia: ", sizeof c); catt(c, parte(l, 3), sizeof c); cat(c, ". commons.wikimedia.org", sizeof c);
        txw(x + 20, y + h - 74, w - 40, 26, parte(l, 4), 16, 0xFFFFFF, 1, 1); txw(x + 20, y + h - 46, w - 40, 22, T(c), 12, 0xC8C8C8, 0, 1); P = q;
    }
    fb_reset_clip();
}
static int haz(struct mfi *m, int a, int id)
{
    switch (a) {
    case Z_VUELVE: m->cual = -1; return MFI_CIERRA;
    case Z_HOJA: m->hoja = id; m->des = 0; m->foto = 0; m->paso = 0; break;
    case Z_PIEZA: m->pieza = m->pieza == id && !m->paso ? 0 : id; m->paso = 0; break;
    case Z_PASO: m->paso = id; m->pieza = 0; break;
    case Z_FICHA: if (id != m->cual) cambia(m, id); break;
    case Z_FOTO: m->foto = id; break;
    case Z_GRANDE: m->grande = id + 1; break;
    case Z_OTRA: mft_otra_vez(foto(foto_l(m->cual, id))); break;
    case Z_CIERRA: m->grande = 0; break;
    case Z_RESP: if (id / 4 < MFI_PREG) m->resp[id / 4] = id % 4; break;
    case Z_USA: return MFI_USA;
    case Z_TODAS: return mfi_todas() ? -1 : MFI_SI;
    default: break;
    }
    return MFI_SI;
}
int mfi_clic(struct mfi *m, int mx, int my) { M = m; if (m->cual < 0) return MFI_NADA; if (!m->grande && mba_clic(&m->b, mx, my, &m->des)) return MFI_SI; for (int i = g_nz - 1; i >= 0; i--) if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) return haz(m, g_z[i].a, g_z[i].id); return MFI_NADA; }
int mfi_mueve(struct mfi *m, int mx, int my, int apretado)
{
    int s = mba_mueve(&m->b, my, apretado, &m->des) | (mba_en(&m->b, m->mx, m->my) != mba_en(&m->b, mx, my)); M = m; int a = -1, b = -1; for (int i = 0; i < g_nz; i++) { int x1 = g_z[i].x + g_z[i].w, y1 = g_z[i].y + g_z[i].h; if (m->mx >= g_z[i].x && m->my >= g_z[i].y && m->mx < x1 && m->my < y1) a = i; if (mx >= g_z[i].x && my >= g_z[i].y && mx < x1 && my < y1) b = i; }
    m->mx = mx; m->my = my; return a != b || s;
}
int mfi_rueda(struct mfi *m, int p) { return mfi_desliza(m, p * 64); }
int mfi_desliza(struct mfi *m, int p) {      /* SOMA_1304_RUEDA: en puntos */ if (m->grande) return 0; int d = m->des, max = m->alto > m->visto ? m->alto - m->visto : 0; d += p; if (d > max) d = max; if (d < 0) d = 0; if (d == m->des) return 0; m->des = d; return 1; }
int mfi_tecla(struct mfi *m, char c)
{
    if (c == 27) { if (m->grande) { m->grande = 0; return MFI_SI; } m->cual = -1; return MFI_CIERRA; }
    if (c >= '1' && c <= '6') { int k = c - '1'; for (int i = 0; i < H_N; i++) if (tiene(m->cual, ORDEN_H[i]) && !k--) return haz(m, Z_HOJA, ORDEN_H[i]); return MFI_NADA; }
    if ((c == '\n' || c == '\r') && m->hoja == H_ESQUEMA) return haz(m, Z_PASO, m->paso < cuantas(m->cual, 'W') ? m->paso + 1 : 0);      /* Intro: el paso siguiente */
    if (!m->grande && mba_tecla(&m->b, c, 64, &m->des)) return MFI_SI;      /* SOMA_1252: arriba y abajo, RePag, AvPag, Inicio, Fin y espacio */
    if (c == '+' || c == '-' || c == 6 || c == 2) { int k = 0; while (k < g_nf && g_orden[k] != m->cual) k++; k = (k + (c == '+' || c == 6 ? 1 : g_nf - 1)) % g_nf; cambia(m, g_orden[k]); return MFI_SI; }
    return MFI_NADA;
}
int mfi_todas(void)
{
    static char r[96][120]; static const char *p[96]; static uint16_t a[96]; static int n; lee();
    if (!n) for (int i = 0; i < g_nl && n < 96; i++) if (g_l[i].t == 'f' || g_l[i].t == 'z' || g_l[i].t == 'w') { r[n][0] = 0; catt(r[n], parte(g_l[i].s, 0), 120); int ya = 0; for (int k = 0; k < n; k++) ya |= es(parte(g_l[i].s, 0), r[k]); if (ya) continue; uint32_t q = 0; a[n] = (uint16_t)numero(parte(g_l[i].s, 1), &q); p[n] = r[n]; n++; }
    return mft_todas(p, a, n);
}
static void linea2(char *o, uint32_t max, struct tr l) { cat(o, "  ", max); catt(o, parte(l, 0), max); cat(o, ": ", max); catt(o, parte(l, 1), max); cat(o, "\n", max); }
int mfi_orden(const char *c, char *o, uint32_t max)
{
    int f = mfi_busca(c); if (f < 0) return 0;
    catt(o, linea(f, 'n', 0), max); cat(o, "\n", max); catt(o, linea(f, 'l', 0), max); cat(o, "\n", max); for (int i = 0; i < cuantas(f, 'd'); i++) linea2(o, max, linea(f, 'd', i));
    cat(o, "  Qu\303\251 instalarle: ", max); catt(o, parte(linea(f, 'o', 0), 0), max); cat(o, "\n", max);
    for (int i = 0; i < cuantas(f, 'c') && i < 3; i++) linea2(o, max, linea(f, 'c', i));
    if (cuantas(f, 'G')) { cat(o, "  Juegos: ", max); for (int i = 0; i < cuantas(f, 'G'); i++) { if (i) cat(o, ", ", max); catt(o, parte(linea(f, 'G', i), 0), max); } cat(o, "\n", max); }
    return 1;
}
int mfi_mal(char *o, uint32_t max)
{
    static const struct { char t; int min, max, partes; } R[] = { { 'n', 1, 1, 1 }, { 'b', 1, 1, 1 }, { 'l', 1, 1, 1 }, { 'a', 1, 1, 1 }, { 't', 1, 1, 1 }, { 'j', 1, 1, 1 }, { 'k', 1, 1, 1 }, { 'd', 4, 6, 2 }, { 'h', 2, 4, 1 }, { 'p', 5, 14, 2 }, { 'i', 1, 4, 1 }, { 'o', 2, 4, 2 }, { 's', 1, 6, 2 }, { 'e', 1, 4, 2 }, { 'g', 5, 10, 2 }, { 'c', 3, 14, 2 }, { 'q', 1, MFI_PREG, 1 }, { 'r', 3, 3 * MFI_PREG, 1 }, { 'x', 1, MFI_PREG, 1 }, { 'f', 0, 3, 5 }, { 'z', 0, 4, 5 },
        { 'w', 0, 2, 5 }, { 'B', 0, 16, 3 }, { 'U', 0, 20, 1 }, { 'W', 0, 10, 2 }, { 'P', 0, 1, 2 }, { 'G', 0, 24, 4 }, { 'J', 0, 2, 1 } };
    lee(); int mal = 0; if (max) o[0] = 0;
    for (int f = 0; f < g_nf; f++) {
        int suma = 0, bien = 0, nq = cuantas(f, 'q'), cpu = 0, total = g_fi[f].z - g_fi[f].a;
        for (uint32_t i = 0; i < sizeof R / sizeof *R; i++) { int n = cuantas(f, R[i].t), m = n < R[i].min || n > R[i].max; suma += n; for (int k = 0; k < n; k++) if (!parte(linea(f, R[i].t, k), R[i].partes - 1).n || parte(linea(f, R[i].t, k), R[i].partes).n) m = 1; if (m) { char q[4] = { ' ', R[i].t, 0, 0 }; catt(o, g_fi[f].clave, max); cat(o, q, max); cat(o, "\n", max); mal++; } }
        for (int k = 0; k < nq; k++) { int si = 0; for (int j = 0; j < 3; j++) { struct tr l = linea(f, 'r', 3 * k + j); si += l.n && l.p[0] == '*'; } bien += si == 1; } for (uint32_t i = 0; i < sizeof TR / sizeof *TR; i++) cpu += es(linea(f, 'k', 0), TR[i].k);
        /* SOMA_1293_FICHAS_PC: el esquema: las piezas, dentro y sin pisarse; los cables y los pasos, a piezas que hay; y los PC tienen las dos hojas nuevas */
        int np = cuantas(f, 'B'), es_mal = !g_fi[f].mac && (np < 7 || cuantas(f, 'W') < 5 || cuantas(f, 'G') < 12 || nq < 5);
        for (int i = 0; i < np; i++) { struct pza a = pieza(f, i, 0, 0, 1); if (a.x < 1 || a.y < 1 || a.w < 2 || a.h < 2 || a.x + a.w > ES_W - 1 || a.y + a.h > ES_H - 1 || a.c < 1) es_mal = 1; for (int j = 0; j < i; j++) { struct pza b = pieza(f, j, 0, 0, 1); if (a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h) es_mal = 1; } }
        for (int i = 0; i < cuantas(f, 'U'); i++) { struct tr l = linea(f, 'U', i); uint32_t p = 0; int a = numero(l, &p), b = numero(l, &p); if (a >= np || b >= np || a == b) { es_mal = 1; continue; } struct pza A = pieza(f, a, 0, 0, 1), B = pieza(f, b, 0, 0, 1); int hz = A.y < B.y + B.h && B.y < A.y + A.h, vt = A.x < B.x + B.w && B.x < A.x + A.w; if (!hz && !vt) es_mal = 1; }
        for (int i = 0; i < cuantas(f, 'W'); i++) { int hay = 0; for (int k = 0; k < np; k++) hay |= en_paso(f, i + 1, k); if (!hay) es_mal = 1; }
        if (es_mal) { catt(o, g_fi[f].clave, max); cat(o, " esquema\n", max); mal++; }
        if (suma != total || cuantas(f, 'r') != 3 * nq || cuantas(f, 'x') != nq || bien != nq || cpu != 1 || !fotos(f) || g_fi[f].anno < 1970) { catt(o, g_fi[f].clave, max); cat(o, " ?\n", max); mal++; }
    }
    return mal;
}
#ifdef WEB_HOST_TEST
int mfi_donde(int a, int id, int *x, int *y) { if (!M) return 0; for (int i = g_nz - 1; i >= 0; i--) if (g_z[i].a == a && g_z[i].id == id) { *x = g_z[i].x + g_z[i].w / 2; *y = g_z[i].y + g_z[i].h / 2; return 1; } return 0; }
#endif
