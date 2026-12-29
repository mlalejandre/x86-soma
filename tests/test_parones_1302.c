/* SOMA_1302_PARONES: reducir fotos, poner color en un SVG y la raiz entera (web_px.h) dan lo mismo, bit a bit, que las formulas de siempre (copiadas aqui tal como estaban) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_px.h"
static int mal, bien; static uint64_t sem = 88172645463325252ull;
static uint64_t al(void) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return sem; }
static void di(int v, const char *q) { if (v) bien++; else { mal++; printf("MAL %s\n", q); } }
static void encoge(const uint32_t *s, int w, int h, int f, int alfa, uint32_t *d)
{
    int nw = (w + f - 1) / f, nh = (h + f - 1) / f;
    for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {
        uint32_t a = 0, r = 0, g = 0, b = 0, c = 0;
        for (int j = y * f; j < y * f + f && j < h; j++) for (int i = x * f; i < x * f + f && i < w; i++) { uint32_t v = s[j * w + i], al_ = v >> 24, k = alfa ? al_ : 1; a += al_; r += ((v >> 16) & 255) * k; g += ((v >> 8) & 255) * k; b += (v & 255) * k; c++; }
        uint32_t q = alfa ? a : c; d[y * nw + x] = q ? ((a / c) << 24) | ((r / q) << 16) | ((g / q) << 8) | (b / q) : 0;
    }
}
static uint64_t raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static int veces; static void respira(void) { veces++; }
int main(void)
{
    int v = 0;
    for (int k = 0; k < 6000; k++) {
        int w = 1 + (int)(al() % (k % 50 ? 90 : 700)), h = 1 + (int)(al() % (k % 50 ? 70 : 600)), f = k % 50 ? 1 + (int)(al() % 40) : 200 + (int)(al() % 400), alfa = k >> 1 & 1, nw = (w + f - 1) / f, nh = (h + f - 1) / f;
        uint32_t *s = malloc((size_t)w * (size_t)h * 4), *a = malloc((size_t)nw * (size_t)nh * 4), *b = malloc((size_t)nw * (size_t)nh * 4);
        for (int i = 0; i < w * h; i++) s[i] = k & 1 ? (uint32_t)al() | 0xFF000000u : k & 4 ? 0xFFFFFFFFu * (uint32_t)(al() & 1) : (uint32_t)al();
        encoge(s, w, h, f, alfa, a); px_encoge(s, w, h, f, alfa, b, k & 8 ? respira : 0); v += memcmp(a, b, (size_t)nw * (size_t)nh * 4) != 0; free(s); free(a); free(b);
    }
    di(!v && veces > 0, "reducir: 6.000 imagenes");
    v = 0; for (uint32_t a = 0; a < 256; a++) for (uint32_t x = 0; x < 256; x++) for (uint32_t y = 0; y < 256; y++) {
        uint32_t c = x | (255 - x) << 8 | (x ^ 85) << 16, da = y, d = da << 24 | y | (y / 2) << 8 | (y ? al() % y : 0) << 16, ia = 255 - a;
        v += px_sobre_pre(d, c, a) != (((a + da * ia / 255) << 24) | (((c >> 16 & 255) * a / 255 + ((d >> 16) & 255) * ia / 255) << 16) | (((c >> 8 & 255) * a / 255 + ((d >> 8) & 255) * ia / 255) << 8) | ((c & 255) * a / 255 + (d & 255) * ia / 255));
    }
    di(!v, "color sobre un lienzo premultiplicado: los 16.777.216 casos de un canal");
    static uint32_t T[192]; px_raiz_tabla(T); v = 0;
    for (uint64_t i = 0; i < 3000000; i++) v += px_raiz(i, T) != raiz(i);
    for (int k = 0; k < 6000000; k++) { uint64_t x = al() >> (al() & 63); v += px_raiz(x, T) != raiz(x); }
    for (int k = 0; k < 1000000; k++) { uint64_t r = al() >> (32 + al() % 31), q = r * r; v += px_raiz(q, T) != r; if (q) v += px_raiz(q - 1, T) != r - 1; }
    v += px_raiz(~0ull, T) != 0xFFFFFFFFull; v += px_raiz(1ull << 63, T) != raiz(1ull << 63); v += px_raiz(1ull << 62, T) != 1ull << 31;
    di(!v, "raiz entera: once millones");
    printf("test_parones_1302: %d bien, %d mal\n", bien, mal); return mal != 0;
}
