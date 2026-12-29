/* SOMA_1300_PIXELES: las cuentas rapidas de web_px.h dan lo mismo, bit a bit, que las formulas de siempre (copiadas aqui tal como estaban) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_px.h"
static int mal, bien; static uint32_t sem = 12345;
static uint32_t al(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return sem; }
static void di(int v, const char *q) { if (v) bien++; else { mal++; printf("MAL %s\n", q); } }
static uint32_t blend(uint32_t d, uint32_t s, int a)
{
    int da = (int)(d >> 24); if (a >= 255) return (s & 0xFFFFFFu) | 0xFF000000u;
    if (a <= 0) return d;
    int oa = a + da * (255 - a) / 255; if (oa <= 0) return 0;
    uint32_t r = 0; for (int sh = 0; sh < 24; sh += 8) { int sc = (int)((s >> sh) & 255), dc = (int)((d >> sh) & 255), v = (sc * a + dc * da * (255 - a) / 255) / oa; r |= (uint32_t)(v > 255 ? 255 : v) << sh; }
    return r | ((uint32_t)oa << 24);
}
static uint32_t entre(uint32_t a, uint32_t b, uint32_t c, uint32_t d, int fx8, int fy8)
{
    if (a == b && a == c && a == d) return a;
    uint32_t w[4] = { (uint32_t)((256 - fx8) * (256 - fy8)), (uint32_t)(fx8 * (256 - fy8)), (uint32_t)((256 - fx8) * fy8), (uint32_t)(fx8 * fy8) }, p[4] = { a, b, c, d }; uint64_t A = 0, q[3] = { 0, 0, 0 };
    for (int i = 0; i < 4; i++) { uint64_t k = (uint64_t)w[i] * (p[i] >> 24); A += k; for (int j = 0; j < 3; j++) q[j] += k * ((p[i] >> (8 * j)) & 255); }
    if (!A) return 0;
    uint32_t o = (uint32_t)((A + 32768) >> 16) << 24; for (int j = 0; j < 3; j++) o |= (uint32_t)((q[j] + A / 2) / A) << (8 * j);
    return o;
}
static void media_fila(const uint32_t *s, uint32_t *d, int n, int r, uint32_t e, uint32_t inv)
{
    uint32_t sm[4] = { 0, 0, 0, 0 };
#define PX(i) s[(i) < 0 ? 0 : (i) >= n ? n - 1 : (i)]
    for (int i = -r; i <= r; i++) { uint32_t p = PX(i); sm[0] += p & 255; sm[1] += (p >> 8) & 255; sm[2] += (p >> 16) & 255; sm[3] += p >> 24; }
    for (int i = 0; i < n; i++) {
        uint32_t a = PX(i - r - 1), b = PX(i + r + 1), o = 0;
        for (int k = 0; k < 4; k++) { uint32_t v = (sm[k] << 8) + e * (((a >> (8 * k)) & 255) + ((b >> (8 * k)) & 255)); o |= (uint32_t)(((uint64_t)v * inv + (1u << 23)) >> 24) << (8 * k); }
        d[i] = o; uint32_t f = PX(i - r);
        for (int k = 0; k < 4; k++) sm[k] += ((b >> (8 * k)) & 255) - ((f >> (8 * k)) & 255);
    }
#undef PX
}
int main(void)
{
    int v = 0;                                                            /* todas las mezclas posibles de un canal sobre algo opaco */
    for (uint32_t a = 1; a < 255; a++) for (uint32_t s = 0; s < 256; s++) for (uint32_t d = 0; d < 256; d++) { uint32_t S = s | (255 - s) << 8 | (s ^ 85) << 16, D = 0xFF000000u | d | d << 8 | (255 - d) << 16; v += px_sobre_opaco(D, S, a) != blend(D, S, (int)a); }
    di(!v, "mezclar sobre opaco: las 16.646.144");
    v = 0; for (uint32_t n = 1; n < 10; n++) for (uint32_t x = 0; x <= 255 * n; x++) { v += px_div9(x, n) != x / n; v += px_promedio(x << 16 | (255 * n - x), 255u * n << 16 | x, n) != (0xFF000000u | x / n << 16 | x / n << 8 | (255 * n - x) / n); }
    di(!v, "promedios de 1 a 9 muestras");
    v = 0; for (int k = 0; k < 4000000; k++) {
        uint32_t p[4]; for (int i = 0; i < 4; i++) p[i] = al() | 0xFF000000u;
        if (!(k & 7)) p[k >> 3 & 3] = 0xFFFFFFFFu;
        if (!(k & 31)) p[0] = p[1] = 0xFF000000u;
        int fx = (int)(al() & 255), fy = (int)(al() & 255); const uint32_t w[4] = { (uint32_t)((256 - fx) * (256 - fy)), (uint32_t)(fx * (256 - fy)), (uint32_t)((256 - fx) * fy), (uint32_t)(fx * fy) };
        v += px_entre_opacos(p[0], p[1], p[2], p[3], w) != entre(p[0], p[1], p[2], p[3], fx, fy);
    }
    di(!v, "entre cuatro puntos opacos: cuatro millones al azar");
    static uint32_t s[700], a[700], b[700]; v = 0;
    for (int k = 0; k < 30000; k++) {
        int n = 1 + (int)(al() % (k & 1 ? 60 : 600)), r = (int)(al() % (k & 2 ? 90 : 8)); uint32_t e = al() % 257, D = (uint32_t)(2 * r + 1) * 256 + 2 * e, inv = (1u << 24) / D, c = 0;
        for (int i = 0; i < n; i++) { if (!(k & 4) || !(al() % 20)) c = k & 8 ? 0xFFFFFFFFu * (al() & 1) : al(); s[i] = c; }
        media_fila(s, a, n, r, e, inv); px_media_fila(s, b, n, r, e, inv); v += memcmp(a, b, (size_t)n * 4) != 0;
    }
    di(!v, "media movil: 30.000 filas");
    v = 0; for (int k = 0; k < 200; k++) {
        int w = 1 + (int)(al() % 70), h = 1 + (int)(al() % 40), r = (int)(al() % 9); uint32_t e = al() % 257, inv = (1u << 24) / ((uint32_t)(2 * r + 1) * 256 + 2 * e);
        uint32_t *B = malloc((size_t)w * h * 4), *O = malloc((size_t)w * h * 4), *F = malloc((size_t)w * 40), *Q = malloc((size_t)w * h * 4), *t = malloc((size_t)w * 8); for (int i = 0; i < w * h; i++) B[i] = al();
        px_media_dir(B, O, w, h, r, e, inv, F);
        for (int y = 0; y < h; y++) { media_fila(B + y * w, t, w, r, e, inv); media_fila(t, t + w, w, r, e, inv); media_fila(t + w, t, w, r, e, inv); for (int x = 0; x < w; x++) Q[x * h + y] = t[x]; }
        v += memcmp(O, Q, (size_t)w * h * 4) != 0; free(B); free(O); free(F); free(Q); free(t);
    }
    di(!v, "desenfoque de un trozo entero");
    v = 0; for (int k = 0; k < 600; k++) {
        int w = 1 + (int)(al() % 90), h = 1 + (int)(al() % 70), f = 2 << (al() % 4), W = (w + f - 1) / f, H = (h + f - 1) / f;
        uint32_t *B = malloc((size_t)w * h * 4), *O = malloc((size_t)W * H * 4); for (int i = 0; i < w * h; i++) B[i] = k & 1 ? al() : 0xFFFFFFFFu;
        px_reduce(B, O, w, h, W, H, f);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            uint32_t c[4] = { 0, 0, 0, 0 }, q = 0; for (int j = y * f; j < (y + 1) * f && j < h; j++) for (int i = x * f; i < (x + 1) * f && i < w; i++) { uint32_t p = B[j * w + i]; c[0] += p & 255; c[1] += (p >> 8) & 255; c[2] += (p >> 16) & 255; c[3] += p >> 24; q++; }
            v += O[y * W + x] != ((c[0] + q / 2) / q | ((c[1] + q / 2) / q) << 8 | ((c[2] + q / 2) / q) << 16 | ((c[3] + q / 2) / q) << 24);
        }
        free(B); free(O);
    }
    di(!v, "reducir por grupos");
    printf("test_pixeles_1300: %d bien, %d mal\n", bien, mal); return mal != 0;
}
