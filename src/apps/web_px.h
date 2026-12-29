/* SOMA_1300_PIXELES: las cuentas por punto que se llevan casi todo el tiempo al dibujar en una web, sin divisiones y con dos colores en cada multiplicacion. Dan lo mismo, bit a bit,
 * que las formulas de siempre (las lentas, que siguen para lo raro): lo comprueba tests/test_pixeles_1300.c. Sin nada del sistema ni coma flotante: vale tambien en el nucleo */
#ifndef SOMA_WEB_PX_H
#define SOMA_WEB_PX_H
#include <stddef.h>
#include <stdint.h>
#define PX_RB 0x00FF00FFu
#define PX_INL static inline __attribute__((always_inline))
/* T / 255 en dos mitades de 16 bits a la vez (T hasta 65025) */
PX_INL uint32_t px_255(uint32_t t) { return ((t + 0x00010001u + ((t >> 8) & PX_RB)) >> 8) & PX_RB; }
/* s (sin premultiplicar) con alfa a (1..254) sobre un punto opaco d */
PX_INL uint32_t px_sobre_opaco(uint32_t d, uint32_t s, uint32_t a)
{
    const uint32_t b = 255u - a;
    return 0xFF000000u | px_255((s & PX_RB) * a + (d & PX_RB) * b) | (px_255(((s >> 8) & 0xFFu) * a + ((d >> 8) & 0xFFu) * b) << 8);
}
/* entre cuatro puntos opacos; w: los cuatro pesos, que suman 65536 */
PX_INL uint32_t px_entre_opacos(uint32_t p, uint32_t q, uint32_t r, uint32_t s, const uint32_t w[4])
{
#define PX_2(v) ((uint64_t)((v) & 0xFFu) | (uint64_t)((v) & 0xFF0000u) << 16)
    const uint64_t rb = PX_2(p) * w[0] + PX_2(q) * w[1] + PX_2(r) * w[2] + PX_2(s) * w[3] + 0x0000800000008000ull;
#undef PX_2
    const uint32_t g = ((p >> 8) & 0xFFu) * w[0] + ((q >> 8) & 0xFFu) * w[1] + ((r >> 8) & 0xFFu) * w[2] + ((s >> 8) & 0xFFu) * w[3] + 0x8000u;
    return 0xFF000000u | (uint32_t)(rb >> 16 & 0xFFu) | (g >> 8 & 0xFF00u) | (uint32_t)(rb >> 32 & 0xFF0000u);
}
/* v / n para n de 1 a 9 y v hasta 2295 */
PX_INL uint32_t px_div9(uint32_t v, uint32_t n) { static const uint32_t R[10] = { 0, 65536, 32768, 21846, 16384, 13108, 10923, 9363, 8192, 7282 }; return (v * R[n]) >> 16; }
/* el promedio de n muestras cuya suma es rb (rojo y azul) y ag (alfa y verde), si todas son opacas */
PX_INL int px_todas_opacas(uint32_t ag, uint32_t n) { return (ag >> 16) == 255u * n; }
PX_INL uint32_t px_promedio(uint32_t rb, uint32_t ag, uint32_t n)
{
    if (n == 1) return 0xFF000000u | rb | (ag & 0xFFu) << 8;
    if (n == 4) return 0xFF000000u | ((rb >> 2) & PX_RB) | ((ag & 0xFFFFu) >> 2) << 8;
    return 0xFF000000u | px_div9(rb >> 16, n) << 16 | px_div9(ag & 0xFFFFu, n) << 8 | px_div9(rb & 0xFFFFu, n);
}
/* SOMA_1302_PARONES: w x h puntos (paso: los que hay de una fila a la siguiente), sumados de dos en dos: S = azul, rojo, verde, alfa */
PX_INL void px_suma(const uint32_t *s, size_t paso, int w, int h, uint32_t S[4])
{
    const uint64_t M = 0x00FF00FF00FF00FFull; uint64_t x = 0, y = 0; int q = 0; S[0] = S[1] = S[2] = S[3] = 0;
    for (int j = 0; j < h; j++) {
        const uint32_t *p = s + (size_t)j * paso; int i = 0;
        for (; i + 1 < w; i += 2) { uint64_t v; __builtin_memcpy(&v, p + i, 8); x += v & M; y += (v >> 8) & M; }
        if (i < w) { x += p[i] & PX_RB; y += (p[i] >> 8) & PX_RB; }
        q += (w + 1) / 2;
        if (q + (w + 1) / 2 > 257 || j == h - 1) {                        /* cada mitad de 16 bits aguanta 257 sumas */
            const uint32_t a = (uint32_t)x, b = (uint32_t)(x >> 32), c = (uint32_t)y, d = (uint32_t)(y >> 32);
            S[0] += (a & 0xFFFFu) + (b & 0xFFFFu); S[1] += (a >> 16) + (b >> 16); S[2] += (c & 0xFFFFu) + (d & 0xFFFFu); S[3] += (c >> 16) + (d >> 16); x = y = 0; q = 0;
        }
    }
}
/* una foto reducida por grupos de f x f (los del borde, con los que haya). alfa: cada color cuenta segun lo opaco que sea (animaciones); si no, todos igual */
static __attribute__((unused)) void px_encoge(const uint32_t *s, int w, int h, int f, int alfa, uint32_t *d, void (*respira)(void))
{
    const int nw = (w + f - 1) / f, nh = (h + f - 1) / f;
    for (int y = 0; y < nh; y++) {
        const int hh = (y + 1) * f <= h ? f : h - y * f; uint32_t ant = 0; uint64_t R = 0; if (respira) respira();
        for (int x = 0; x < nw; x++) {
            const int ww = (x + 1) * f <= w ? f : w - x * f; const uint32_t n = (uint32_t)ww * (uint32_t)hh; const uint32_t *p = s + (size_t)y * (size_t)f * (size_t)w + (size_t)x * (size_t)f; uint32_t S[4];
            if (f <= 256) px_suma(p, (size_t)w, ww, hh, S);
            else { S[0] = S[1] = S[2] = S[3] = 0; for (int j = 0; j < hh; j++) for (int i = 0; i < ww; i++) { const uint32_t v = p[(size_t)j * (size_t)w + (size_t)i]; S[0] += v & 255; S[1] += v >> 16 & 255; S[2] += v >> 8 & 255; S[3] += v >> 24; } }
            if (!alfa || S[3] == 255u * n) {
                if (n > 65535u) { *d++ = (S[3] / n) << 24 | (S[1] / n) << 16 | (S[2] / n) << 8 | S[0] / n; continue; }
                if (n != ant) { ant = n; R = (1ull << 40) / n + 1; }      /* exacto: la suma no pasa de 2^24 y n no llega a 2^16 */
#define PX_E(v) ((uint32_t)(((uint64_t)(v) * R) >> 40))
                *d++ = PX_E(S[3]) << 24 | PX_E(S[1]) << 16 | PX_E(S[2]) << 8 | PX_E(S[0]);
#undef PX_E
                continue;
            }
            uint32_t a = 0, r = 0, g = 0, b = 0;
            for (int j = 0; j < hh; j++) for (int i = 0; i < ww; i++) { const uint32_t v = p[(size_t)j * (size_t)w + (size_t)i], al = v >> 24; a += al; r += ((v >> 16) & 255) * al; g += ((v >> 8) & 255) * al; b += (v & 255) * al; }
            *d++ = a ? (a / n) << 24 | (r / a) << 16 | (g / a) << 8 | b / a : 0;
        }
    }
}
/* c (sin premultiplicar) con alfa a, sobre d premultiplicado: cada producto entre 255, hacia abajo */
PX_INL uint32_t px_sobre_pre(uint32_t d, uint32_t c, uint32_t a)
{
    if (a == 255u) return c | 0xFF000000u;
    const uint32_t b = 255u - a;
    return px_255((c & PX_RB) * a) + px_255((d & PX_RB) * b) + ((px_255(((c >> 8) & 0xFFu) * a) + px_255(((d >> 8) & PX_RB) * b) + (a << 16)) << 8);
}
/* raiz entera, hacia abajo. T: 192 valores de px_raiz_tabla */
static __attribute__((unused)) void px_raiz_tabla(uint32_t T[192])           /* 2^30 / raiz((i + 64,5) / 256) */
{
    for (uint32_t i = 0; i < 192; i++) {
        uint64_t v = (((uint64_t)1 << 62) / (2 * i + 129)) << 1, r = 0, b = 1ull << 62;      /* 2^60 * 256 / (i + 64,5) = 2^69 / (2i + 129), entre 64 para que quepa */
        while (b > v) b >>= 2;
        while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
        T[i] = (uint32_t)(r << 3);
    }
}
PX_INL uint64_t px_raiz(uint64_t v, const uint32_t T[192])
{
    if (!v) return 0;
    const int s = __builtin_clzll(v) & ~1; const uint64_t x = v << s, X = x >> 32; uint64_t Y = T[(x >> 56) - 64];
    for (int k = 0; k < 2; k++) Y = Y * ((3ull << 30) - (X * ((Y * Y) >> 30) >> 32)) >> 31;
    uint64_t r = ((X * Y) >> 30) >> (s / 2); if (r > 0xFFFFFFFFull) r = 0xFFFFFFFFull;
    while (r * r > v) r--;
    while (r < 0xFFFFFFFFull && (r + 1) * (r + 1) <= v) r++;
    return r;
}
/* media movil de una fila (color premultiplicado): ventana de 2r+1 mas los dos extremos con peso e/256; inv = 2^24 / ancho. Cada canal va en su mitad de 64 bits, y lo que sale de
 * multiplicar no pasa de 32 (255 * ancho * inv <= 255 * 2^24) */
#define PX_A(v) ((uint64_t)((v) & 0xFFu) | (uint64_t)((v) & 0xFF0000u) << 16)
#define PX_B(v) ((uint64_t)((v) >> 8 & 0xFFu) | (uint64_t)((v) >> 24) << 32)
static __attribute__((unused)) void px_media_fila(const uint32_t *s, uint32_t *d, int n, int r, uint32_t e, uint32_t inv)
{
    if (n <= 0) return;
#define PX_S(i) s[(i) < 0 ? 0 : (i) >= n ? n - 1 : (i)]
    uint64_t A = 0, B = 0; for (int i = -r; i <= r; i++) { const uint32_t p = PX_S(i); A += PX_A(p); B += PX_B(p); }
    const uint64_t red = 0x0080000000800000ull, M = 0x000000FF000000FFull;
    int m0 = r + 1 < n ? r + 1 : n, m1 = n - r - 1; if (m1 < m0) m1 = m0;      /* [m0, m1): la ventana cae entera dentro */
    uint32_t ult = 0, ulv = 0; int ya = 0;                                 /* los trozos lisos (casi todo lo de fuera de una sombra) no se vuelven a multiplicar */
#define PX_PASO(a_, b_, f_) do { const uint32_t a = (a_), b = (b_), f = (f_); \
        if (ya && a == ult && b == ult && f == ult) { d[i] = ulv; break; }      /* todo lo que entra y sale es igual que en el anterior: la suma no cambia */ \
        const uint64_t x = (((A << 8) + (PX_A(a) + PX_A(b)) * e) * inv + red) >> 24 & M, y = (((B << 8) + (PX_B(a) + PX_B(b)) * e) * inv + red) >> 24 & M; \
        ulv = d[i] = (uint32_t)x | (uint32_t)(x >> 16) | (uint32_t)y << 8 | (uint32_t)(y >> 32) << 24; \
        ya = a == b && a == f; ult = a; A += PX_A(b) - PX_A(f); B += PX_B(b) - PX_B(f); } while (0)
    int i = 0;
    for (; i < m0; i++) PX_PASO(PX_S(i - r - 1), PX_S(i + r + 1), PX_S(i - r));
    for (; i < m1; i++) PX_PASO(s[i - r - 1], s[i + r + 1], s[i - r]);
    for (; i < n; i++) PX_PASO(PX_S(i - r - 1), PX_S(i + r + 1), PX_S(i - r));
#undef PX_PASO
#undef PX_S
}
/* las filas de b, tres medias seguidas, y se dejan de columnas en o (h por fila). Ocho filas a la vez, para no ir por la memoria a saltos. F: sitio para diez filas de w */
static __attribute__((unused)) void px_media_dir(const uint32_t *b, uint32_t *o, int w, int h, int r, uint32_t e, uint32_t inv, uint32_t *F)
{
    uint32_t *t1 = F + (size_t)w * 8, *t2 = t1 + w;
    for (int y = 0; y < h; y += 8) {
        const int k = h - y < 8 ? h - y : 8;
        for (int j = 0; j < k; j++) { px_media_fila(b + (size_t)(y + j) * w, t1, w, r, e, inv); px_media_fila(t1, t2, w, r, e, inv); px_media_fila(t2, F + (size_t)j * w, w, r, e, inv); }
        for (int x = 0; x < w; x++) { uint32_t *q = o + (size_t)x * h + y; const uint32_t *f = F + x; for (int j = 0; j < k; j++) q[j] = f[(size_t)j * w]; }
    }
}
/* b (w x h) reducido por grupos de f x f puntos (f: 2, 4, 8 o 16); los del borde, con los que haya */
static __attribute__((unused)) void px_reduce(const uint32_t *b, uint32_t *o, int w, int h, int W, int H, int f)
{
    int sh = 0; while (1 << sh < f) sh++;
    const uint64_t med = (uint64_t)(1u << (2 * sh) >> 1) * 0x0000000100000001ull, M = 0x000000FF000000FFull;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const int j1 = (y + 1) * f < h ? (y + 1) * f : h, i1 = (x + 1) * f < w ? (x + 1) * f : w; uint64_t A = 0, B = 0;
        for (int j = y * f; j < j1; j++) { const uint32_t *q = b + (size_t)j * w; for (int i = x * f; i < i1; i++) { A += PX_A(q[i]); B += PX_B(q[i]); } }
        const uint32_t k = (uint32_t)(j1 - y * f) * (uint32_t)(i1 - x * f);
        if (k == 1u << (2 * sh)) { A = (A + med) >> (2 * sh) & M; B = (B + med) >> (2 * sh) & M; }
        else { const uint32_t m = k / 2; A = ((uint32_t)A + m) / k | (uint64_t)(((uint32_t)(A >> 32) + m) / k) << 32; B = ((uint32_t)B + m) / k | (uint64_t)(((uint32_t)(B >> 32) + m) / k) << 32; }
        o[(size_t)y * W + x] = (uint32_t)A | (uint32_t)(A >> 16) | (uint32_t)B << 8 | (uint32_t)(B >> 32) << 24;
    }
}
#endif
