/* SOMA_625_AAC: codificador AAC-LC en enteros (ver aac_enc.h) */
#include "aac_enc.h"
#include "aac_tab.h"
#include "aac_num.h"

/* bandas de factores de escala, ventana larga, 44,1 y 48 kHz (tabla 4.129 de ISO/IEC 14496-3) */
static const uint16_t SWB[50] = { 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 48, 56, 64, 72, 80, 88, 96, 108, 120, 132, 144, 160, 176,
    196, 216, 240, 264, 292, 320, 352, 384, 416, 448, 480, 512, 544, 576, 608, 640, 672, 704, 736, 768, 800, 832, 864, 896, 928, 1024 };
#define NSWB 49
#define ESCALA 20        /* el espectro propio es 2^5 veces el del estandar: 2^(20/4) en pasos de factor de escala */
static const uint32_t POT4[4] = { 16384, 19484, 23170, 27554 };          /* 2^(i/4) en Q14 */

/* ---- escritor de bits */
struct bw { uint8_t *p; uint32_t max, n; int mal; };
static void bput(struct bw *b, uint32_t v, uint32_t nb)
{
    if (!b) return;
    while (nb) {
        uint32_t byte = b->n >> 3, libre = 8u - (b->n & 7u), k = nb < libre ? nb : libre;
        if (byte >= b->max) { b->mal = 1; return; }
        if ((b->n & 7u) == 0) b->p[byte] = 0;
        uint32_t trozo = (v >> (nb - k)) & ((1u << k) - 1u);
        b->p[byte] |= (uint8_t)(trozo << (libre - k));
        b->n += k; nb -= k;
    }
}

/* ---- MDCT de 2048 -> 1024 por una FFT compleja de 512 puntos */
static void fft512(int64_t *re, int64_t *im)
{
    for (uint32_t i = 1, j = 0; i < 512; i++) {               /* inversion de bits */
        uint32_t bit = 256; while (j & bit) { j ^= bit; bit >>= 1; } j |= bit;
        if (i < j) { int64_t t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (uint32_t len = 2; len <= 512; len <<= 1) {
        uint32_t h = len >> 1, paso = 512u / len;
        for (uint32_t i = 0; i < 512; i += len)
            for (uint32_t k = 0; k < h; k++) {
                int64_t c = aac_fft_c[k * paso], s = aac_fft_s[k * paso];
                int64_t br = re[i + k + h], bi = im[i + k + h];
                int64_t tr = (br * c + bi * s) >> 30, ti = (bi * c - br * s) >> 30;     /* por exp(-i...) */
                re[i + k + h] = re[i + k] - tr; im[i + k + h] = im[i + k] - ti;
                re[i + k] += tr; im[i + k] += ti;
            }
    }
}
static void mdct(struct aac_enc *e, const int32_t *prev, const int16_t *cur, uint32_t paso, int64_t *X)
{
    int32_t *x = e->t.x, *v = e->t.v; int64_t *re = e->t.re, *im = e->t.im;
    for (uint32_t n = 0; n < 1024; n++) x[n] = (int32_t)(((int64_t)prev[n] * aac_ventana[n]) >> 9);
    for (uint32_t n = 0; n < 1024; n++) x[1024 + n] = (int32_t)(((int64_t)cur[(uint64_t)n * paso] * aac_ventana[1023 - n]) >> 9);
    for (uint32_t i = 0; i < 512; i++) { v[i] = -x[1024 + 511 - i] - x[1536 + i]; v[512 + i] = x[i] - x[1023 - i]; }
    for (uint32_t n = 0; n < 512; n++) {
        int64_t a = v[2 * n], b = v[1023 - 2 * n], c = aac_pre_c[n], s = aac_pre_s[n];
        re[n] = (a * c + b * s) >> 30; im[n] = (b * c - a * s) >> 30;
    }
    fft512(re, im);
    for (uint32_t k = 0; k < 512; k++) {
        int64_t c = aac_pos_c[k], s = aac_pos_s[k];
        int64_t yr = (re[k] * c + im[k] * s) >> 30, yi = (im[k] * c - re[k] * s) >> 30;
        X[2 * k] = yr; X[1023 - 2 * k] = -yi;
    }
}

/* ---- cuantizacion */
static int lg4(uint64_t x)                                    /* floor(4*log2(x)), x >= 1 */
{
    if (!x) return -1000;
    int n = 63 - __builtin_clzll(x);
    uint32_t m = n >= 4 ? (uint32_t)(x >> (n - 4)) & 15u : (uint32_t)(x << (4 - n)) & 15u;
    return 4 * n + (m >= 3) + (m >= 7) + (m >= 11);
}
static int16_t cuant1(int64_t X, int sf)
{
    uint64_t a = (uint64_t)(X < 0 ? -X : X);
    if (!a) return 0;
    int e = 100 - sf - ESCALA;
    int ent = e >= 0 ? e / 4 : -((-e + 3) / 4);               /* floor(e/4) */
    uint64_t A = a * POT4[e - ent * 4];
    int sh = ent - 6;
    if (sh >= 0) { if (sh >= 62 || (A >> (62 - sh))) A = ~0ull >> 1; else A <<= sh; }
    else A = -sh >= 64 ? 0 : A >> -sh;
    if (A < aac_umbral[1]) return 0;
    uint32_t lo = 1, hi = 8191;                               /* el mayor j con umbral[j] <= A */
    if (A >= aac_umbral[8191]) lo = 8191;
    else while (hi - lo > 1) { uint32_t mi = (lo + hi) >> 1; if (aac_umbral[mi] <= A) lo = mi; else hi = mi; }
    return (int16_t)(X < 0 ? -(int32_t)lo : (int32_t)lo);
}

/* ---- bits de una banda con un libro */
static uint32_t esc_bits(uint32_t a) { if (a < 16) return 0; uint32_t n = 31u - (uint32_t)__builtin_clz(a); return (n - 4) + 1 + n; }
static uint32_t bits_libro(const int16_t *q, uint32_t n, uint32_t cb)
{
    const uint8_t *L = aac_hl[cb]; uint32_t b = 0;
    if (cb <= 4) for (uint32_t i = 0; i < n; i += 4) {
        int w = q[i], x = q[i + 1], y = q[i + 2], z = q[i + 3];
        if (cb <= 2) b += L[27 * (w + 1) + 9 * (x + 1) + 3 * (y + 1) + (z + 1)];
        else { b += L[27 * (w < 0 ? -w : w) + 9 * (x < 0 ? -x : x) + 3 * (y < 0 ? -y : y) + (z < 0 ? -z : z)]; b += (w != 0) + (x != 0) + (y != 0) + (z != 0); }
    } else for (uint32_t i = 0; i < n; i += 2) {
        int y = q[i], z = q[i + 1];
        if (cb <= 6) b += L[9 * (y + 4) + (z + 4)];
        else {
            uint32_t ay = (uint32_t)(y < 0 ? -y : y), az = (uint32_t)(z < 0 ? -z : z), md = cb <= 8 ? 8 : cb <= 10 ? 13 : 17;
            if (cb == 11) { b += esc_bits(ay) + esc_bits(az); if (ay > 16) ay = 16; if (az > 16) az = 16; }
            b += L[md * ay + az] + (y != 0) + (z != 0);
        }
    }
    return b;
}
static void escribe_libro(struct bw *w, const int16_t *q, uint32_t n, uint32_t cb)
{
    const uint8_t *L = aac_hl[cb]; const uint16_t *C = aac_hc[cb];
    if (cb <= 4) for (uint32_t i = 0; i < n; i += 4) {
        int v[4] = { q[i], q[i + 1], q[i + 2], q[i + 3] };
        if (cb <= 2) { uint32_t k = 27 * (v[0] + 1) + 9 * (v[1] + 1) + 3 * (v[2] + 1) + (v[3] + 1); bput(w, C[k], L[k]); }
        else {
            uint32_t a[4]; for (int j = 0; j < 4; j++) a[j] = (uint32_t)(v[j] < 0 ? -v[j] : v[j]);
            uint32_t k = 27 * a[0] + 9 * a[1] + 3 * a[2] + a[3]; bput(w, C[k], L[k]);
            for (int j = 0; j < 4; j++) if (v[j]) bput(w, v[j] < 0, 1);
        }
    } else for (uint32_t i = 0; i < n; i += 2) {
        int y = q[i], z = q[i + 1];
        if (cb <= 6) { uint32_t k = 9 * (y + 4) + (z + 4); bput(w, C[k], L[k]); continue; }
        uint32_t ay = (uint32_t)(y < 0 ? -y : y), az = (uint32_t)(z < 0 ? -z : z), md = cb <= 8 ? 8 : cb <= 10 ? 13 : 17;
        uint32_t cy = cb == 11 && ay > 16 ? 16 : ay, cz = cb == 11 && az > 16 ? 16 : az;
        uint32_t k = md * cy + cz; bput(w, C[k], L[k]);
        if (y) bput(w, y < 0, 1);
        if (z) bput(w, z < 0, 1);
        if (cb == 11) for (int j = 0; j < 2; j++) {
            uint32_t a = j ? az : ay; if (a < 16) continue;
            uint32_t nb = 31u - (uint32_t)__builtin_clz(a);
            for (uint32_t t = 4; t < nb; t++) bput(w, 1, 1);
            bput(w, 0, 1); bput(w, a - (1u << nb), nb);
        }
    }
}
static uint32_t mejor_libro(const int16_t *q, uint32_t n, uint32_t *bits)
{
    uint32_t m = 0; for (uint32_t i = 0; i < n; i++) { uint32_t a = (uint32_t)(q[i] < 0 ? -q[i] : q[i]); if (a > m) m = a; }
    if (!m) { *bits = 0; return 0; }
    uint32_t c0, c1;
    if (m <= 1) { c0 = 1; c1 = 2; } else if (m <= 2) { c0 = 3; c1 = 4; } else if (m <= 4) { c0 = 5; c1 = 6; }
    else if (m <= 7) { c0 = 7; c1 = 8; } else if (m <= 12) { c0 = 9; c1 = 10; } else { c0 = c1 = 11; }
    uint32_t best = 11, bb = bits_libro(q, n, 11);
    for (uint32_t cb = c0; cb <= c1; cb++) { uint32_t b = bits_libro(q, n, cb); if (b < bb) { bb = b; best = cb; } }
    if (c0 > 1 && c0 < 11) for (uint32_t cb = c1 + 1; cb < 11; cb++) { uint32_t b = bits_libro(q, n, cb); if (b < bb) { bb = b; best = cb; } }
    *bits = bb; return best;
}

/* ---- un canal: cuantiza con el desplazamiento G y cuenta (o escribe) */
static uint32_t canal(struct aac_enc *e, uint32_t c, int G, struct bw *w, uint32_t *gg_out)
{
    int64_t *X = e->X[c]; int16_t *q = e->q[c]; uint8_t *sf = e->sf[c], *cb = e->cb[c];
    uint32_t ms = e->max_sfb;
    uint64_t *P = e->t.P, pmax = 0;
    for (uint32_t b = 0; b < ms; b++) {
        uint64_t s = 0; uint32_t n = SWB[b + 1] - SWB[b];
        for (uint32_t i = SWB[b]; i < SWB[b + 1]; i++) { int64_t t = X[i] >> 8; s += (uint64_t)(t * t); }
        P[b] = s / n; if (P[b] > pmax) pmax = P[b];
    }
    uint64_t suelo = pmax >> 13;                              /* -40 dB respecto a la banda mas fuerte */
    int ssf[NSWB];
    for (uint32_t b = 0; b < ms; b++) {
        uint64_t p = P[b] > suelo ? P[b] : suelo;
        int s = G + lg4(p ? p : 1) / 2;
        ssf[b] = s < 0 ? 0 : s > 255 ? 255 : s;
    }
    /* cuantizar; luego ajustar los saltos de mas de 60 entre bandas no nulas y volver a cuantizar las tocadas */
    uint8_t nz[NSWB];
    for (uint32_t b = 0; b < ms; b++) {
        nz[b] = 0;
        for (uint32_t i = SWB[b]; i < SWB[b + 1]; i++) { q[i] = cuant1(X[i], ssf[b]); if (q[i]) nz[b] = 1; }
    }
    for (int vuelta = 0; vuelta < 4; vuelta++) {
        int ult = -1, toca = 0;
        for (uint32_t b = 0; b < ms; b++) {
            if (!nz[b]) continue;
            if (ult >= 0) {
                int s = ssf[b];
                if (s > ult + 60) s = ult + 60;
                if (s < ult - 60) s = ult - 60;
                if (s != ssf[b]) {
                    ssf[b] = s; toca = 1; nz[b] = 0;
                    for (uint32_t i = SWB[b]; i < SWB[b + 1]; i++) { q[i] = cuant1(X[i], s); if (q[i]) nz[b] = 1; }
                    if (!nz[b]) continue;
                }
            }
            ult = ssf[b];
        }
        if (!toca) break;
    }
    /* libros y bits */
    uint32_t bits = 8 + 11 + 3, gg = 0; int hay = 0, last = 0;
    for (uint32_t b = 0; b < ms; b++) {
        uint32_t bb; cb[b] = (uint8_t)mejor_libro(q + SWB[b], SWB[b + 1] - SWB[b], &bb);
        sf[b] = (uint8_t)ssf[b];
        bits += bb;
        if (cb[b]) { if (!hay) { hay = 1; gg = sf[b]; last = sf[b]; } bits += aac_hlsf[sf[b] - last + 60]; last = sf[b]; }
    }
    /* secciones: bandas seguidas con el mismo libro */
    uint32_t ultb = ms;                                       /* max_sfb real: hasta la ultima banda no nula */
    while (ultb && !cb[ultb - 1]) ultb--;
    for (uint32_t b = 0; b < ultb;) { uint32_t j = b; while (j < ultb && cb[j] == cb[b]) j++; bits += 4 + 5 * (1 + (j - b) / 31); b = j; }
    if (gg_out) *gg_out = gg;
    if (w) {
        bput(w, gg, 8);                                       /* global_gain */
        bput(w, 0, 1); bput(w, 0, 2); bput(w, 0, 1);          /* ics_info: reservado, ONLY_LONG, ventana seno */
        bput(w, ultb, 6); bput(w, 0, 1);                      /* max_sfb, sin prediccion */
        for (uint32_t b = 0; b < ultb;) {
            uint32_t j = b; while (j < ultb && cb[j] == cb[b]) j++;
            bput(w, cb[b], 4); uint32_t len = j - b;
            while (len >= 31) { bput(w, 31, 5); len -= 31; }
            bput(w, len, 5);
            b = j;
        }
        last = (int)gg;
        for (uint32_t b = 0; b < ultb; b++) if (cb[b]) { uint32_t k = (uint32_t)(sf[b] - last + 60); bput(w, aac_hcsf[k], aac_hlsf[k]); last = sf[b]; }
        bput(w, 0, 1); bput(w, 0, 1); bput(w, 0, 1);          /* sin pulse, tns ni gain control */
        for (uint32_t b = 0; b < ultb; b++) if (cb[b]) escribe_libro(w, q + SWB[b], SWB[b + 1] - SWB[b], cb[b]);
    }
    return bits;
}

int aac_enc_abre(struct aac_enc *e, uint32_t rate, uint32_t ch, uint32_t kbps)
{
    if ((rate != 48000 && rate != 44100) || ch < 1 || ch > 2 || kbps < 32 || kbps > 320) return -1;
    uint8_t *p = (uint8_t *)e; for (uint32_t i = 0; i < sizeof *e; i++) p[i] = 0;
    e->rate = rate; e->ch = ch; e->kbps = kbps;
    uint32_t pc = kbps / ch;
    e->ancho_hz = pc >= 96 ? 18000 : pc >= 64 ? 16000 : pc >= 48 ? 14000 : 11000;
    uint32_t ms = 0; while (ms < NSWB && (uint64_t)SWB[ms] * rate / 2048u < e->ancho_hz) ms++;
    e->max_sfb = ms;
    e->reserva_max = (int32_t)(6144u * ch) - (int32_t)(kbps * 1000u * 1024u / rate);
    if (e->reserva_max < 0) e->reserva_max = 0;
    return 0;
}
uint32_t aac_enc_asc(const struct aac_enc *e, uint8_t asc[2])
{
    uint32_t fi = e->rate == 48000 ? 3 : 4;
    asc[0] = (uint8_t)((2u << 3) | (fi >> 1)); asc[1] = (uint8_t)(((fi & 1u) << 7) | (e->ch << 3));
    return 2;
}
uint32_t aac_enc_trama(struct aac_enc *e, const int16_t *pcm, uint8_t *out, uint32_t max)
{
    for (uint32_t c = 0; c < e->ch; c++) {
        mdct(e, e->prev[c], pcm + c, e->ch, e->X[c]);
        for (uint32_t n = 0; n < AAC_TRAMA; n++) e->prev[c][n] = pcm[(uint64_t)n * e->ch + c];
        for (uint32_t k = (uint32_t)SWB[e->max_sfb]; k < AAC_TRAMA; k++) e->X[c][k] = 0;     /* ancho de banda */
    }
    int32_t media = (int32_t)((uint64_t)e->kbps * 1000u * 1024u / e->rate);
    int32_t pres = media + e->reserva / 3;
    uint32_t cab = (e->ch == 2 ? 3 + 4 + 1 : 3 + 4) + 3 + 7;
    if ((uint32_t)pres > AAC_MAX_BYTES * 8u * e->ch / 2u) pres = (int32_t)(AAC_MAX_BYTES * 8u * e->ch / 2u);
    /* el menor G cuyo total cabe en el presupuesto (los bits bajan al subir G) */
    int lo = -60, hi = 255;
    while (hi - lo > 1) {
        int mi = (lo + hi) / 2; uint32_t t = cab;
        for (uint32_t c = 0; c < e->ch; c++) t += canal(e, c, mi, 0, 0);
        if ((int32_t)t <= pres) hi = mi; else lo = mi;
    }
    struct bw w = { out, max, 0, 0 };
    if (e->ch == 2) { bput(&w, 1, 3); bput(&w, 0, 4); bput(&w, 0, 1); }   /* CPE, etiqueta 0, sin ventana comun */
    else { bput(&w, 0, 3); bput(&w, 0, 4); }                              /* SCE */
    for (uint32_t c = 0; c < e->ch; c++) canal(e, c, hi, &w, 0);
    bput(&w, 7, 3);                                                       /* END */
    while (w.n & 7u) bput(&w, 0, 1);
    if (w.mal) return 0;
    e->reserva += media - (int32_t)w.n;
    if (e->reserva > e->reserva_max) e->reserva = e->reserva_max;
    if (e->reserva < 0) e->reserva = 0;
    e->tramas++;
    return w.n >> 3;
}
