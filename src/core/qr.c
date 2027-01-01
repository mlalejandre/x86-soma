/* SOMA_1634_QR_PANICO: ver qr.h. Escrito para SOMA a partir de la norma; comprobado con un lector de verdad (tests/test_qr_1634.py). */
#include "qr.h"

#define VMAX 20
#define CODMAX 1085                                   /* octetos de la version 20, datos y correccion */
static const uint8_t ECC[VMAX + 1] = { 0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28 };   /* correccion por bloque, nivel L */
static const uint8_t BLQ[VMAX + 1] = { 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8 };                       /* bloques */
static uint8_t m[QR_LADO_MAX][QR_LADO_MAX];           /* bit 0: negro; bit 1: de la norma (no lleva datos ni mascara) */
static uint8_t cod[CODMAX], sal[CODMAX];
static int lado, ver;

static int octetos_total(int v)
{
    int r = (16 * v + 128) * v + 64;
    if (v >= 2) { int a = v / 7 + 2; r -= (25 * a - 10) * a - 55; if (v >= 7) r -= 36; }
    return r / 8;
}
static uint8_t gmul(uint8_t a, uint8_t b)
{
    uint32_t r = 0; for (int i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >> 7) * 0x11D); r ^= (uint32_t)((b >> i) & 1) * a; }
    return (uint8_t)r;
}
static void pon(int x, int y, int negro) { m[y][x] = (uint8_t)(2 | (negro ? 1 : 0)); }
static void busca(int cx, int cy)                     /* los tres cuadrados grandes, con su borde blanco */
{
    for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) {
        int x = cx + dx, y = cy + dy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, d = ax > ay ? ax : ay;
        if (x >= 0 && x < lado && y >= 0 && y < lado) pon(x, y, d != 2 && d != 4);
    }
}
static void formato(int mascara)                      /* nivel L (01) y mascara, dos veces */
{
    uint32_t d = (1u << 3) | (uint32_t)mascara, r = d;
    for (int i = 0; i < 10; i++) r = (r << 1) ^ ((r >> 9) * 0x537);
    uint32_t b = ((d << 10) | r) ^ 0x5412;
#define BIT(i) ((int)((b >> (i)) & 1))
    for (int i = 0; i <= 5; i++) pon(8, i, BIT(i));
    pon(8, 7, BIT(6)); pon(8, 8, BIT(7)); pon(7, 8, BIT(8));
    for (int i = 9; i < 15; i++) pon(14 - i, 8, BIT(i));
    for (int i = 0; i < 8; i++) pon(lado - 1 - i, 8, BIT(i));
    for (int i = 8; i < 15; i++) pon(8, lado - 15 + i, BIT(i));
    pon(8, lado - 8, 1);
#undef BIT
}
static int tapa(int mk, int x, int y)
{
    switch (mk) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}
static void mascara(int mk) { for (int y = 0; y < lado; y++) for (int x = 0; x < lado; x++) if (!(m[y][x] & 2) && tapa(mk, x, y)) m[y][x] ^= 1; }
static uint32_t castigo(void)                         /* rachas de 5 o mas, cuadros de 2x2 y reparto de negros: lo que mas estorba al lector */
{
    uint32_t p = 0; int negros = 0;
    for (int y = 0; y < lado; y++) {
        int rf = 0, rc = 0;
        for (int x = 0; x < lado; x++) {
            negros += m[y][x] & 1;
            rf = x && ((m[y][x] ^ m[y][x - 1]) & 1) == 0 ? rf + 1 : 1; if (rf == 5) p += 3; else if (rf > 5) p++;
            rc = x && ((m[x][y] ^ m[x - 1][y]) & 1) == 0 ? rc + 1 : 1; if (rc == 5) p += 3; else if (rc > 5) p++;
            if (x && y && ((m[y][x] ^ m[y - 1][x]) & 1) == 0 && ((m[y][x] ^ m[y][x - 1]) & 1) == 0 && ((m[y][x] ^ m[y - 1][x - 1]) & 1) == 0) p += 3;
        }
    }
    int t = lado * lado, k = negros * 20 - t * 10; if (k < 0) k = -k;
    return p + (uint32_t)(k / t) * 10;
}
int qr_codifica(const uint8_t *d, uint32_t n)
{
    int cap = 0;
    for (ver = 1; ver <= VMAX; ver++) { cap = octetos_total(ver) - ECC[ver] * BLQ[ver]; if ((uint32_t)cap * 8u >= 4u + (ver < 10 ? 8u : 16u) + n * 8u) break; }
    if (ver > VMAX) { lado = 0; return 0; }
    lado = 17 + 4 * ver;
    /* datos: modo 0100, cuantos, los octetos, fin y relleno EC 11 */
    uint32_t bits = 0; for (int i = 0; i < CODMAX; i++) cod[i] = 0;
#define MET(v, k) do { for (int q_ = (k) - 1; q_ >= 0; q_--, bits++) cod[bits >> 3] |= (uint8_t)((((uint32_t)(v) >> q_) & 1u) << (7 - (bits & 7))); } while (0)
    MET(4, 4); MET(n, ver < 10 ? 8 : 16); for (uint32_t i = 0; i < n; i++) MET(d[i], 8);
#undef MET
    bits += 4; if (bits > (uint32_t)cap * 8u) bits = (uint32_t)cap * 8u;
    for (uint32_t i = (bits + 7) / 8, k = 0; i < (uint32_t)cap; i++, k++) cod[i] = k & 1 ? 0x11 : 0xEC;
    /* correccion de errores por bloques, y todo entrelazado */
    int tot = octetos_total(ver), nb = BLQ[ver], ne = ECC[ver], cortos = nb - tot % nb, lc = tot / nb - ne; uint8_t gen[32], res[32];
    for (int i = 0; i < ne; i++) gen[i] = i == ne - 1;
    { uint8_t raiz = 1; for (int i = 0; i < ne; i++) { for (int j = 0; j < ne; j++) { gen[j] = gmul(gen[j], raiz); if (j + 1 < ne) gen[j] ^= gen[j + 1]; } raiz = gmul(raiz, 2); } }
    for (int b = 0, k = 0; b < nb; b++) {
        int l = lc + (b >= cortos);
        for (int i = 0; i < ne; i++) res[i] = 0;
        for (int i = 0; i < l; i++) {
            uint8_t f = (uint8_t)(cod[k + i] ^ res[0]);
            for (int j = 0; j + 1 < ne; j++) res[j] = res[j + 1];
            res[ne - 1] = 0; for (int j = 0; j < ne; j++) res[j] ^= gmul(gen[j], f);
            sal[i < lc ? i * nb + b : lc * nb + b - cortos] = cod[k + i];
        }
        for (int i = 0; i < ne; i++) sal[cap + i * nb + b] = res[i];
        k += l;
    }
    /* los dibujos fijos */
    for (int y = 0; y < lado; y++) for (int x = 0; x < lado; x++) m[y][x] = 0;
    for (int i = 0; i < lado; i++) { pon(6, i, i % 2 == 0); pon(i, 6, i % 2 == 0); }
    busca(3, 3); busca(lado - 4, 3); busca(3, lado - 4);
    if (ver >= 2) {
        int a = ver / 7 + 2, paso = (ver * 8 + a * 3 + 5) / (a * 4 - 4) * 2;
#define CENTRO(i) ((i) == 0 ? 6 : lado - 7 - (a - 1 - (i)) * paso)
        for (int i = 0; i < a; i++) for (int j = 0; j < a; j++) {
            if ((i == 0 && j == 0) || (i == 0 && j == a - 1) || (i == a - 1 && j == 0)) continue;
            for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) pon(CENTRO(i) + dx, CENTRO(j) + dy, dx == 2 || dx == -2 || dy == 2 || dy == -2 || (!dx && !dy));
        }
#undef CENTRO
    }
    formato(0);
    if (ver >= 7) {
        uint32_t r = (uint32_t)ver; for (int i = 0; i < 12; i++) r = (r << 1) ^ ((r >> 11) * 0x1F25);
        uint32_t b = (uint32_t)ver << 12 | r;
        for (int i = 0; i < 18; i++) { int x = lado - 11 + i % 3, y = i / 3, v = (int)((b >> i) & 1); pon(x, y, v); pon(y, x, v); }
    }
    /* los datos, en zigzag desde abajo a la derecha */
    uint32_t i = 0, nbits = (uint32_t)tot * 8u;
    for (int dcha = lado - 1; dcha >= 1; dcha -= 2) {
        if (dcha == 6) dcha = 5;
        for (int v = 0; v < lado; v++) for (int j = 0; j < 2; j++) {
            int x = dcha - j, sube = ((dcha + 1) & 2) == 0, y = sube ? lado - 1 - v : v;
            if (!(m[y][x] & 2) && i < nbits) { m[y][x] = (sal[i >> 3] >> (7 - (i & 7))) & 1; i++; }
        }
    }
    int mejor = 0; uint32_t menos = ~0u;
    for (int k = 0; k < 8; k++) { formato(k); mascara(k); uint32_t c = castigo(); if (c < menos) { menos = c; mejor = k; } mascara(k); }
    formato(mejor); mascara(mejor);
    return lado;
}
int qr_modulo(int x, int y) { return x >= 0 && y >= 0 && x < lado && y < lado && (m[y][x] & 1); }
