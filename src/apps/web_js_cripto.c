/* SOMA_977_CRIPTO: las cuentas de crypto.subtle. Sin dependencias: SHA-1/256/384/512, HMAC, PBKDF2, AES (CBC, CTR, GCM, KW), curvas P-256, P-384 y
 * P-521 (ECDSA, ECDH), Ed25519, X25519 y RSA. El reparto de claves y formatos (JWK, spki, pkcs8) y los rellenos de RSA van en web_js_cripto.js.
 * Tablas y constantes generadas; contrastado con OpenSSL en tests/web/977_cripto.html. */
#include "web_js_i.h"
#if defined(WEB_HOST_TEST)
extern int getentropy(void *p, size_t n);                              /* pruebas del anfitrion */
static void azar(uint8_t *p, size_t n) { while (n) { size_t k = n > 256 ? 256 : n; if (getentropy(p, k)) return; p += k; n -= k; } }
#else
void rng_bytes(void *p, size_t n);                                     /* el navegador: sembrado por el nucleo en cada orden (websvc.c) */
static void azar(uint8_t *p, size_t n) { rng_bytes(p, n); }
#endif
typedef unsigned __int128 u128;
#define ARG(i) ((i) < argc ? args[i] : jundef())
/* ------------------------------------------------------------ resumenes */
static const uint64_t K5[80] = {
    0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,
    0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,
    0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,
    0x06ca6351e003826fULL,0x142929670a0e6e70ULL,0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,
    0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,
    0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,
    0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,0xca273eceea26619cULL,0xd186b8c721c0c207ULL,
    0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
    0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,
    0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL };
static const uint64_t H5[2][8] = { { 0xcbbb9d5dc1059ed8ULL,0x629a292a367cd507ULL,0x9159015a3070dd17ULL,0x152fecd8f70e5939ULL,0x67332667ffc00b31ULL,0x8eb44a8768581511ULL,
    0xdb0c2e0d64f98fa7ULL,0x47b5481dbefa4fa4ULL },
    { 0x6a09e667f3bcc908ULL,0xbb67ae8584caa73bULL,0x3c6ef372fe94f82bULL,0xa54ff53a5f1d36f1ULL,0x510e527fade682d1ULL,0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL,0x5be0cd19137e2179ULL } };
static const uint32_t H2[8] = { 0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,
    0x1f83d9abu,0x5be0cd19u };
struct hs { int alg; uint32_t n, bl, sal; uint64_t tot; uint64_t h[8]; uint8_t b[128]; };   /* alg: 0 SHA-1, 1 SHA-256, 2 SHA-384, 3 SHA-512 */
static inline uint32_t r32(uint32_t x, int n) { return x >> n | x << (32 - n); }
static inline uint64_t r64(uint64_t x, int n) { return x >> n | x << (64 - n); }
static inline uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static inline void pb32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static inline void pb64(uint8_t *p, uint64_t v) { pb32(p, (uint32_t)(v >> 32)); pb32(p + 4, (uint32_t)v); }
static void hs_ini(struct hs *s, int alg)
{
    memset(s, 0, sizeof *s); s->alg = alg; s->bl = alg >= 2 ? 128 : 64; s->sal = alg == 0 ? 20 : alg == 1 ? 32 : alg == 2 ? 48 : 64;
    if (alg == 0) { static const uint32_t I[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u }; for (int i = 0; i < 5; i++) s->h[i] = I[i]; }
    else for (int i = 0; i < 8; i++) s->h[i] = alg == 1 ? H2[i] : H5[alg - 2][i];
}
static void hs_blq(struct hs *s, const uint8_t *p)
{
    if (s->alg == 0) {
        uint32_t w[80], a = (uint32_t)s->h[0], b = (uint32_t)s->h[1], c = (uint32_t)s->h[2], d = (uint32_t)s->h[3], e = (uint32_t)s->h[4];
        for (int i = 0; i < 16; i++) w[i] = be32(p + 4 * i);
        for (int i = 16; i < 80; i++) w[i] = r32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 31);
        for (int i = 0; i < 80; i++) {
            uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5A827999u : i < 40 ? (b ^ c ^ d) + 0x6ED9EBA1u : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDCu : (b ^ c ^ d) + 0xCA62C1D6u;
            uint32_t t = r32(a, 27) + f + e + w[i]; e = d; d = c; c = r32(b, 2); b = a; a = t;
        }
        s->h[0] = (uint32_t)(s->h[0] + a); s->h[1] = (uint32_t)(s->h[1] + b); s->h[2] = (uint32_t)(s->h[2] + c); s->h[3] = (uint32_t)(s->h[3] + d); s->h[4] = (uint32_t)(s->h[4] + e);
    } else if (s->alg == 1) {
        uint32_t w[64], v[8]; for (int i = 0; i < 8; i++) v[i] = (uint32_t)s->h[i];
        for (int i = 0; i < 16; i++) w[i] = be32(p + 4 * i);
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (r32(w[i - 15], 7) ^ r32(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (r32(w[i - 2], 17) ^ r32(w[i - 2], 19) ^ (w[i - 2] >> 10));
        for (int i = 0; i < 64; i++) {
            uint32_t t1 = v[7] + (r32(v[4], 6) ^ r32(v[4], 11) ^ r32(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + (uint32_t)(K5[i] >> 32) + w[i];
            uint32_t t2 = (r32(v[0], 2) ^ r32(v[0], 13) ^ r32(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; i++) s->h[i] = (uint32_t)(s->h[i] + v[i]);
    } else {
        uint64_t w[80], v[8]; for (int i = 0; i < 8; i++) v[i] = s->h[i];
        for (int i = 0; i < 16; i++) w[i] = be64(p + 8 * i);
        for (int i = 16; i < 80; i++) w[i] = w[i - 16] + (r64(w[i - 15], 1) ^ r64(w[i - 15], 8) ^ (w[i - 15] >> 7)) + w[i - 7] + (r64(w[i - 2], 19) ^ r64(w[i - 2], 61) ^ (w[i - 2] >> 6));
        for (int i = 0; i < 80; i++) {
            uint64_t t1 = v[7] + (r64(v[4], 14) ^ r64(v[4], 18) ^ r64(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K5[i] + w[i];
            uint64_t t2 = (r64(v[0], 28) ^ r64(v[0], 34) ^ r64(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; i++) s->h[i] += v[i];
    }
}
static void hs_mete(struct hs *s, const uint8_t *p, size_t n)
{
    s->tot += n;
    while (n) {
        if (!s->n && n >= s->bl) { hs_blq(s, p); p += s->bl; n -= s->bl; continue; }
        uint32_t k = s->bl - s->n; if (k > n) k = (uint32_t)n;
        memcpy(s->b + s->n, p, k); s->n += k; p += k; n -= k; if (s->n == s->bl) { hs_blq(s, s->b); s->n = 0; }
    }
}
static void hs_fin(struct hs *s, uint8_t *o)
{
    uint64_t bits = s->tot * 8; uint32_t c = s->bl == 128 ? 112 : 56; s->b[s->n++] = 0x80;
    if (s->n > c) { memset(s->b + s->n, 0, s->bl - s->n); hs_blq(s, s->b); s->n = 0; }
    memset(s->b + s->n, 0, s->bl - s->n); pb64(s->b + s->bl - 8, bits); hs_blq(s, s->b);
    for (uint32_t i = 0; i < s->sal; i += s->alg < 2 ? 4 : 8) { if (s->alg < 2) pb32(o + i, (uint32_t)s->h[i / 4]); else pb64(o + i, s->h[i / 8]); }
}
struct hm { struct hs i, o; };
static void hm_ini(struct hm *m, int alg, const uint8_t *k, size_t n)
{
    uint8_t b[128]; memset(b, 0, sizeof b); hs_ini(&m->i, alg); hs_ini(&m->o, alg);
    if (n > m->i.bl) { struct hs t; hs_ini(&t, alg); hs_mete(&t, k, n); hs_fin(&t, b); } else if (n) memcpy(b, k, n);
    for (uint32_t q = 0; q < m->i.bl; q++) b[q] ^= 0x36;
    hs_mete(&m->i, b, m->i.bl); for (uint32_t q = 0; q < m->i.bl; q++) b[q] ^= 0x36 ^ 0x5c;
    hs_mete(&m->o, b, m->o.bl);
}
static void hm_fin(struct hm *m, uint8_t *o) { uint8_t t[64]; uint32_t l = m->i.sal; hs_fin(&m->i, t); hs_mete(&m->o, t, l); hs_fin(&m->o, o); }
static void pbkdf2(int alg, const uint8_t *pw, size_t pn, const uint8_t *sal, size_t sn, uint32_t it, uint8_t *o, size_t on)
{
    struct hm base; hm_ini(&base, alg, pw, pn); uint32_t l = base.i.sal;
    for (uint32_t blq = 1; on; blq++) {
        uint8_t u[64], t[64], c[4]; struct hm m = base; pb32(c, blq); hs_mete(&m.i, sal, sn); hs_mete(&m.i, c, 4); hm_fin(&m, u); memcpy(t, u, l);
        for (uint32_t i = 1; i < it; i++) { m = base; hs_mete(&m.i, u, l); hm_fin(&m, u); for (uint32_t q = 0; q < l; q++) t[q] ^= u[q]; if ((i & 1023) == 0) wu_tick(); }
        size_t k = on < l ? on : l; memcpy(o, t, k); o += k; on -= k;
    }
}
/* ------------------------------------------------------------ AES */
static const uint8_t SB[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,
    0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,
    0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,
    0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,
    0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,
    0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16 };
static uint8_t IS[256]; static uint32_t TE[256], TD[256]; static int s_tablas;
static inline uint8_t x2(uint8_t a) { return (uint8_t)(a << 1 ^ (a & 128 ? 0x1b : 0)); }
static void aes_tablas(void)
{
    if (s_tablas) return;
    for (int i = 0; i < 256; i++) IS[SB[i]] = (uint8_t)i;
    for (int i = 0; i < 256; i++) {
        uint8_t s = SB[i], a = x2(s); TE[i] = (uint32_t)a << 24 | (uint32_t)s << 16 | (uint32_t)s << 8 | (uint8_t)(a ^ s);
        uint8_t v = IS[i], v2 = x2(v), v4 = x2(v2), v8 = x2(v4); TD[i] = (uint32_t)(uint8_t)(v8 ^ v4 ^ v2) << 24 | (uint32_t)(uint8_t)(v8 ^ v) << 16 | (uint32_t)(uint8_t)(v8 ^ v4 ^ v) << 8 | (uint8_t)(v8 ^ v2 ^ v);
    }
    s_tablas = 1;
}
struct aes { int r; uint32_t e[60], d[60]; };
static uint32_t sbw(uint32_t w) { return (uint32_t)SB[w >> 24] << 24 | (uint32_t)SB[w >> 16 & 255] << 16 | (uint32_t)SB[w >> 8 & 255] << 8 | SB[w & 255]; }
static void aes_ini(struct aes *a, const uint8_t *k, int n)
{
    aes_tablas(); int nk = n / 4; a->r = nk + 6; uint8_t rc = 1; for (int i = 0; i < nk; i++) a->e[i] = be32(k + 4 * i);
    for (int i = nk; i < 4 * (a->r + 1); i++) { uint32_t t = a->e[i - 1]; if (i % nk == 0) { t = sbw(t << 8 | t >> 24) ^ (uint32_t)rc << 24; rc = x2(rc); } else if (nk > 6 && i % nk == 4) t = sbw(t); a->e[i] = a->e[i - nk] ^ t; }
    for (int i = 0; i <= a->r; i++) for (int j = 0; j < 4; j++) { uint32_t w = a->e[4 * (a->r - i) + j]; if (i && i < a->r) w = TD[SB[w >> 24]] ^ r32(TD[SB[w >> 16 & 255]], 8) ^ r32(TD[SB[w >> 8 & 255]], 16) ^ r32(TD[SB[w & 255]], 24); a->d[4 * i + j] = w; }
}
static void aes_blq(const struct aes *a, const uint8_t *in, uint8_t *out, int des)
{
    const uint32_t *k = des ? a->d : a->e, *T = des ? TD : TE; uint32_t s[4], t[4]; int x = des ? 3 : 1, y = des ? 1 : 3; const uint8_t *B = des ? IS : SB;
    for (int i = 0; i < 4; i++) s[i] = be32(in + 4 * i) ^ k[i];
    for (int r = 1; r < a->r; r++) { k += 4; for (int i = 0; i < 4; i++) t[i] = T[s[i] >> 24] ^ r32(T[s[(i + x) & 3] >> 16 & 255], 8) ^ r32(T[s[(i + 2) & 3] >> 8 & 255], 16) ^ r32(T[s[(i + y) & 3] & 255], 24) ^ k[i]; memcpy(s, t, 16); }
    k += 4; for (int i = 0; i < 4; i++) pb32(out + 4 * i, ((uint32_t)B[s[i] >> 24] << 24 | (uint32_t)B[s[(i + x) & 3] >> 16 & 255] << 16 | (uint32_t)B[s[(i + 2) & 3] >> 8 & 255] << 8 | B[s[(i + y) & 3] & 255]) ^ k[i]);
}
/* contador: los ultimos `bits` bits del bloque suben */
static void aes_ctr(const struct aes *a, uint8_t c[16], int bits, const uint8_t *in, uint8_t *o, size_t n)
{
    uint8_t k[16];
    for (size_t i = 0; i < n; i += 16) {
        aes_blq(a, c, k, 0); size_t m = n - i < 16 ? n - i : 16; for (size_t q = 0; q < m; q++) o[i + q] = in[i + q] ^ k[q];
        int b = bits; for (int q = 15; q >= 0 && b > 0; q--, b -= 8) { uint8_t ms = b >= 8 ? 255 : (uint8_t)((1 << b) - 1), v = (uint8_t)(c[q] + 1); c[q] = (uint8_t)((c[q] & ~ms) | (v & ms)); if (v & ms) break; }
        if ((i & 0xFFFF0) == 0) wu_tick();
    }
}
struct gh { uint64_t h[16], l[16], y0, y1; };                            /* GHASH, de 4 en 4 bits */
static void gh_ini(struct gh *g, const uint8_t *h)
{
    uint64_t vh = be64(h), vl = be64(h + 8); g->h[8] = vh; g->l[8] = vl; g->h[0] = g->l[0] = 0; g->y0 = g->y1 = 0;
    for (int i = 4; i > 0; i >>= 1) { uint64_t t = (vl & 1) * 0xe100000000000000ULL; vl = vh << 63 | vl >> 1; vh = vh >> 1 ^ t; g->h[i] = vh; g->l[i] = vl; }
    for (int i = 2; i <= 8; i *= 2) for (int j = 1; j < i; j++) { g->h[i + j] = g->h[i] ^ g->h[j]; g->l[i + j] = g->l[i] ^ g->l[j]; }
}
static void gh_mul(struct gh *g)
{
    static const uint64_t R[16] = { 0, 0x1c20, 0x3840, 0x2460, 0x7080, 0x6ca0, 0x48c0, 0x54e0, 0xe100, 0xfd20, 0xd940, 0xc560, 0x9180, 0x8da0, 0xa9c0, 0xb5e0 };
    uint8_t x[16]; pb64(x, g->y0); pb64(x + 8, g->y1); uint64_t zh = g->h[x[15] & 15], zl = g->l[x[15] & 15];
    for (int i = 15; i >= 0; i--) for (int k = i == 15; k < 2; k++) { int v = k ? x[i] >> 4 : x[i] & 15; uint32_t r = (uint32_t)(zl & 15); zl = zh << 60 | zl >> 4; zh = zh >> 4 ^ R[r] << 48; zh ^= g->h[v]; zl ^= g->l[v]; }
    g->y0 = zh; g->y1 = zl;
}
static void gh_mete(struct gh *g, const uint8_t *p, size_t n) { while (n) { uint8_t b[16]; size_t m = n < 16 ? n : 16; memset(b, 0, 16); memcpy(b, p, m); g->y0 ^= be64(b); g->y1 ^= be64(b + 8); gh_mul(g); p += m; n -= m; } }
static void gcm(const struct aes *a, const uint8_t *iv, size_t ivn, const uint8_t *aad, size_t an, const uint8_t *in, uint8_t *o, size_t n, int des, uint8_t tag[16])
{
    uint8_t h[16], j[16], c[16], e[16]; memset(h, 0, 16); aes_blq(a, h, h, 0); struct gh g; gh_ini(&g, h);
    if (ivn == 12) { memcpy(j, iv, 12); pb32(j + 12, 1); } else { gh_mete(&g, iv, ivn); g.y1 ^= (uint64_t)ivn * 8; gh_mul(&g); pb64(j, g.y0); pb64(j + 8, g.y1); g.y0 = g.y1 = 0; }
    gh_mete(&g, aad, an); memcpy(c, j, 16); pb32(c + 12, be32(c + 12) + 1);
    if (des) gh_mete(&g, in, n);
    aes_ctr(a, c, 32, in, o, n);
    if (!des) gh_mete(&g, o, n);
    g.y0 ^= (uint64_t)an * 8; g.y1 ^= (uint64_t)n * 8; gh_mul(&g); aes_blq(a, j, e, 0); pb64(tag, g.y0); pb64(tag + 8, g.y1); for (int i = 0; i < 16; i++) tag[i] ^= e[i];
}
/* ------------------------------------------------------------ numeros grandes (de 64 en 64 bits, el pequeno primero) */
#define BN 66
typedef uint64_t bn[BN];
static void bn_de(uint64_t *r, int k, const uint8_t *p, size_t n) { memset(r, 0, (size_t)k * 8); for (size_t i = 0; i < n && i / 8 < (size_t)k; i++) r[i / 8] |= (uint64_t)p[n - 1 - i] << (8 * (i % 8)); }
static void bn_a(const uint64_t *a, int k, uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) p[n - 1 - i] = i / 8 < (size_t)k ? (uint8_t)(a[i / 8] >> (8 * (i % 8))) : 0; }
static int bn_cmp(const uint64_t *a, const uint64_t *b, int k) { while (k-- > 0) if (a[k] != b[k]) return a[k] < b[k] ? -1 : 1; return 0; }
static int bn_cero(const uint64_t *a, int k) { while (k-- > 0) if (a[k]) return 0; return 1; }
static uint64_t bn_sum(uint64_t *r, const uint64_t *a, const uint64_t *b, int k) { u128 c = 0; for (int i = 0; i < k; i++) { c += (u128)a[i] + b[i]; r[i] = (uint64_t)c; c >>= 64; } return (uint64_t)c; }
static uint64_t bn_res(uint64_t *r, const uint64_t *a, const uint64_t *b, int k) { uint64_t p = 0; for (int i = 0; i < k; i++) { u128 d = (u128)a[i] - b[i] - p; r[i] = (uint64_t)d; p = (uint64_t)(d >> 64) & 1; } return p; }
static int bn_bits(const uint64_t *a, int k) { while (k > 0 && !a[k - 1]) k--; if (!k) return 0; return k * 64 - __builtin_clzll(a[k - 1]); }
/* aritmetica modulo m, impar, a la Montgomery */
struct md { int k; uint64_t n0; bn m, r2, u; };                         /* u: 1 en esta forma */
static void md_sum(const struct md *M, uint64_t *r, const uint64_t *a, const uint64_t *b) { bn t; uint64_t c = bn_sum(r, a, b, M->k), p = bn_res(t, r, M->m, M->k); if (c || !p) memcpy(r, t, (size_t)M->k * 8); }
static void md_res(const struct md *M, uint64_t *r, const uint64_t *a, const uint64_t *b) { bn t; if (bn_res(r, a, b, M->k)) { bn_sum(t, r, M->m, M->k); memcpy(r, t, (size_t)M->k * 8); } }
static void md_mul(const struct md *M, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
    int k = M->k; uint64_t t[BN + 2]; memset(t, 0, (size_t)(k + 2) * 8);
    for (int i = 0; i < k; i++) {
        uint64_t c = 0; for (int j = 0; j < k; j++) { u128 v = (u128)a[j] * b[i] + t[j] + c; t[j] = (uint64_t)v; c = (uint64_t)(v >> 64); }
        u128 v = (u128)t[k] + c; t[k] = (uint64_t)v; t[k + 1] = (uint64_t)(v >> 64);
        uint64_t q = t[0] * M->n0; v = (u128)q * M->m[0] + t[0]; c = (uint64_t)(v >> 64);
        for (int j = 1; j < k; j++) { v = (u128)q * M->m[j] + t[j] + c; t[j - 1] = (uint64_t)v; c = (uint64_t)(v >> 64); }
        v = (u128)t[k] + c; t[k - 1] = (uint64_t)v; t[k] = t[k + 1] + (uint64_t)(v >> 64);
    }
    bn s; uint64_t p = bn_res(s, t, M->m, k); memcpy(r, t[k] || !p ? s : t, (size_t)k * 8);
}
static void md_ini(struct md *M, const uint64_t *m, int k)
{
    M->k = k; memcpy(M->m, m, (size_t)k * 8); uint64_t x = 1; for (int i = 0; i < 6; i++) x *= 2 - m[0] * x;
    M->n0 = 0 - x; bn a; memset(a, 0, sizeof a); a[0] = 1;                /* 2^(128k) mod m, doblando */
    int b = bn_bits(m, k) - 1; memset(a, 0, sizeof a); a[b / 64] = 1ULL << (b % 64); if (b == 0) a[0] = 0;
    for (int i = b; i < 128 * k; i++) { md_sum(M, a, a, a); if (i == 64 * k - 1) memcpy(M->u, a, (size_t)k * 8); }
    if (b >= 64 * k) memcpy(M->u, a, (size_t)k * 8);
    memcpy(M->r2, a, (size_t)k * 8);
}
static void md_en(const struct md *M, uint64_t *r, const uint64_t *a) { md_mul(M, r, a, M->r2); }
static void md_fuera(const struct md *M, uint64_t *r, const uint64_t *a) { bn u; memset(u, 0, (size_t)M->k * 8); u[0] = 1; md_mul(M, r, a, u); }
static void md_pot(const struct md *M, uint64_t *r, const uint64_t *a, const uint64_t *e, int ek)   /* a y r, en la forma de Montgomery */
{
    uint64_t T[16][BN]; memcpy(T[0], M->u, (size_t)M->k * 8); memcpy(T[1], a, (size_t)M->k * 8); for (int i = 2; i < 16; i++) md_mul(M, T[i], T[i - 1], a);
    bn x; memcpy(x, M->u, (size_t)M->k * 8); int b = bn_bits(e, ek); b = (b + 3) / 4;
    for (int i = b - 1; i >= 0; i--) { if (i != b - 1) for (int q = 0; q < 4; q++) md_mul(M, x, x, x); int v = (int)(e[i / 16] >> (4 * (i % 16)) & 15); if (v) md_mul(M, x, x, T[v]); if ((i & 63) == 0) wu_tick(); }
    memcpy(r, x, (size_t)M->k * 8);
}
static void md_inv(const struct md *M, uint64_t *r, const uint64_t *a) { bn e, d; memset(d, 0, sizeof d); d[0] = 2; bn_res(e, M->m, d, M->k); md_pot(M, r, a, e, M->k); }   /* m primo */
static void bn_mod(uint64_t *r, const uint64_t *a, int ak, const uint64_t *m, int k)   /* despacio: solo al crear claves */
{
    bn t; memset(t, 0, sizeof t); for (int i = ak * 64 - 1; i >= 0; i--) { uint64_t c = t[k - 1] >> 63; for (int q = k - 1; q > 0; q--) t[q] = t[q] << 1 | t[q - 1] >> 63; t[0] = t[0] << 1 | (a[i / 64] >> (i % 64) & 1); bn s; uint64_t p = bn_res(s, t, m, k); if (c || !p) memcpy(t, s, (size_t)k * 8); }
    memcpy(r, t, (size_t)k * 8);
}
/* ------------------------------------------------------------ curvas P-256, P-384 y P-521 (y^2 = x^3 - 3x + b) */
struct curva { int k, by; uint64_t p[9], b[9], gx[9], gy[9], n[9]; };
static const struct curva CV[3] = {
    { 4, 32, { 0xffffffffffffffffULL, 0x00000000ffffffffULL, 0x0000000000000000ULL, 0xffffffff00000001ULL },
      { 0x3bce3c3e27d2604bULL, 0x651d06b0cc53b0f6ULL, 0xb3ebbd55769886bcULL, 0x5ac635d8aa3a93e7ULL },
      { 0xf4a13945d898c296ULL, 0x77037d812deb33a0ULL, 0xf8bce6e563a440f2ULL, 0x6b17d1f2e12c4247ULL },
      { 0xcbb6406837bf51f5ULL, 0x2bce33576b315eceULL, 0x8ee7eb4a7c0f9e16ULL, 0x4fe342e2fe1a7f9bULL },
      { 0xf3b9cac2fc632551ULL, 0xbce6faada7179e84ULL, 0xffffffffffffffffULL, 0xffffffff00000000ULL } },
    { 6, 48, { 0x00000000ffffffffULL, 0xffffffff00000000ULL, 0xfffffffffffffffeULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL },
      { 0x2a85c8edd3ec2aefULL, 0xc656398d8a2ed19dULL, 0x0314088f5013875aULL, 0x181d9c6efe814112ULL, 0x988e056be3f82d19ULL, 0xb3312fa7e23ee7e4ULL },
      { 0x3a545e3872760ab7ULL, 0x5502f25dbf55296cULL, 0x59f741e082542a38ULL, 0x6e1d3b628ba79b98ULL, 0x8eb1c71ef320ad74ULL, 0xaa87ca22be8b0537ULL },
      { 0x7a431d7c90ea0e5fULL, 0x0a60b1ce1d7e819dULL, 0xe9da3113b5f0b8c0ULL, 0xf8f41dbd289a147cULL, 0x5d9e98bf9292dc29ULL, 0x3617de4a96262c6fULL },
      { 0xecec196accc52973ULL, 0x581a0db248b0a77aULL, 0xc7634d81f4372ddfULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL } },
    { 9, 66, { 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0x00000000000001ffULL },
      { 0xef451fd46b503f00ULL, 0x3573df883d2c34f1ULL, 0x1652c0bd3bb1bf07ULL, 0x56193951ec7e937bULL, 0xb8b489918ef109e1ULL, 0xa2da725b99b315f3ULL, 0x929a21a0b68540eeULL, 0x953eb9618e1c9a1fULL, 0x0000000000000051ULL },
      { 0xf97e7e31c2e5bd66ULL, 0x3348b3c1856a429bULL, 0xfe1dc127a2ffa8deULL, 0xa14b5e77efe75928ULL, 0xf828af606b4d3dbaULL, 0x9c648139053fb521ULL, 0x9e3ecb662395b442ULL, 0x858e06b70404e9cdULL, 0x00000000000000c6ULL },
      { 0x88be94769fd16650ULL, 0x353c7086a272c240ULL, 0xc550b9013fad0761ULL, 0x97ee72995ef42640ULL, 0x17afbd17273e662cULL, 0x98f54449579b4468ULL, 0x5c8a5fb42c7d1bd9ULL, 0x39296a789a3bc004ULL, 0x0000000000000118ULL },
      { 0xbb6fb71e91386409ULL, 0x3bb5c9b8899c47aeULL, 0x7fcc0148f709a5d0ULL, 0x51868783bf2f966bULL, 0xfffffffffffffffaULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0x00000000000001ffULL } },
};
struct ec { const struct curva *c; struct md p, n; bn b; };
struct pt { uint64_t x[9], y[9], z[9]; };                               /* jacobianas; z = 0: el infinito */
static struct ec *ec_de(int c)
{
    static struct ec *E[3]; if (c < 0 || c > 2) return 0;
    if (!E[c]) { struct ec *e = (struct ec *)kmalloc(sizeof *e); if (!e) return 0; e->c = &CV[c]; md_ini(&e->p, CV[c].p, CV[c].k); md_ini(&e->n, CV[c].n, CV[c].k); bn t; memset(t, 0, sizeof t); memcpy(t, CV[c].b, (size_t)CV[c].k * 8); md_en(&e->p, e->b, t); E[c] = e; }
    return E[c];
}
static void pt_dob(const struct ec *E, struct pt *r, const struct pt *a)
{
    const struct md *M = &E->p; bn d, g, b, al, t, u; if (bn_cero(a->z, M->k)) { *r = *a; return; }
    md_mul(M, d, a->z, a->z); md_mul(M, g, a->y, a->y); md_mul(M, b, a->x, g); md_res(M, t, a->x, d); md_sum(M, u, a->x, d); md_mul(M, al, t, u); md_sum(M, t, al, al); md_sum(M, al, al, t);
    struct pt o; md_mul(M, t, al, al); md_sum(M, b, b, b); md_sum(M, b, b, b); md_sum(M, u, b, b); md_res(M, o.x, t, u);
    md_sum(M, t, a->y, a->z); md_mul(M, t, t, t); md_res(M, t, t, g); md_res(M, o.z, t, d);
    md_res(M, t, b, o.x); md_mul(M, t, al, t); md_mul(M, g, g, g); md_sum(M, g, g, g); md_sum(M, g, g, g); md_sum(M, g, g, g); md_res(M, o.y, t, g); *r = o;
}
static void pt_sum(const struct ec *E, struct pt *r, const struct pt *a, const struct pt *b)
{
    const struct md *M = &E->p; int k = M->k; if (bn_cero(a->z, k)) { *r = *b; return; }
    if (bn_cero(b->z, k)) { *r = *a; return; }
    bn z1, z2, u1, u2, s1, s2, h, i, j, q, v, t; md_mul(M, z1, a->z, a->z); md_mul(M, z2, b->z, b->z); md_mul(M, u1, a->x, z2); md_mul(M, u2, b->x, z1);
    md_mul(M, t, b->z, z2); md_mul(M, s1, a->y, t); md_mul(M, t, a->z, z1); md_mul(M, s2, b->y, t); md_res(M, h, u2, u1); md_res(M, q, s2, s1);
    if (bn_cero(h, k)) { if (bn_cero(q, k)) { pt_dob(E, r, a); return; } memset(r, 0, sizeof *r); return; }
    struct pt o; md_mul(M, i, h, h); md_mul(M, j, h, i); md_mul(M, v, u1, i); md_mul(M, t, q, q); md_res(M, t, t, j); md_res(M, t, t, v); md_res(M, o.x, t, v);
    md_res(M, t, v, o.x); md_mul(M, t, q, t); md_mul(M, u2, s1, j); md_res(M, o.y, t, u2); md_mul(M, t, a->z, b->z); md_mul(M, o.z, t, h); *r = o;
}
static void pt_mul(const struct ec *E, struct pt *r, const uint64_t *e, const struct pt *a)
{
    struct pt T[16], o; memset(&T[0], 0, sizeof T[0]); T[1] = *a; for (int i = 2; i < 16; i++) pt_sum(E, &T[i], &T[i - 1], a);
    memset(&o, 0, sizeof o); for (int i = E->c->k * 16 - 1; i >= 0; i--) { for (int q = 0; q < 4; q++) pt_dob(E, &o, &o); int v = (int)(e[i / 16] >> (4 * (i % 16)) & 15); if (v) pt_sum(E, &o, &o, &T[v]); if ((i & 15) == 0) wu_tick(); }
    *r = o;
}
static int pt_afin(const struct ec *E, const struct pt *a, uint64_t *x, uint64_t *y)
{
    const struct md *M = &E->p; bn i, t, u; if (bn_cero(a->z, M->k)) return 0;
    md_inv(M, i, a->z); md_mul(M, t, i, i); md_mul(M, u, a->x, t); md_fuera(M, x, u); if (y) { md_mul(M, t, t, i); md_mul(M, u, a->y, t); md_fuera(M, y, u); } return 1;
}
static void pt_g(const struct ec *E, struct pt *g) { bn t; memset(g, 0, sizeof *g); memset(t, 0, sizeof t); memcpy(t, E->c->gx, (size_t)E->p.k * 8); md_en(&E->p, g->x, t); memcpy(t, E->c->gy, (size_t)E->p.k * 8); md_en(&E->p, g->y, t); memcpy(g->z, E->p.u, (size_t)E->p.k * 8); }
static int pt_lee(const struct ec *E, struct pt *o, const uint8_t *xy)   /* 0 si no esta en la curva */
{
    const struct md *M = &E->p; bn x, y, l, r, t; int b = E->c->by; bn_de(x, M->k, xy, (size_t)b); bn_de(y, M->k, xy + b, (size_t)b); if (bn_cmp(x, M->m, M->k) >= 0 || bn_cmp(y, M->m, M->k) >= 0) return 0;
    memset(o, 0, sizeof *o); md_en(M, o->x, x); md_en(M, o->y, y); memcpy(o->z, M->u, (size_t)M->k * 8);
    md_mul(M, l, o->y, o->y); md_mul(M, r, o->x, o->x); md_mul(M, r, r, o->x); md_sum(M, t, o->x, o->x); md_sum(M, t, t, o->x); md_res(M, r, r, t); md_sum(M, r, r, E->b); return bn_cmp(l, r, M->k) == 0;
}
static int esc_vale(const struct ec *E, const uint64_t *d) { return !bn_cero(d, E->n.k) && bn_cmp(d, E->n.m, E->n.k) < 0; }
static void esc_azar(const struct ec *E, uint64_t *d) { uint8_t t[66]; int b = E->c->by; do { azar(t, (size_t)b); if (b == 66) t[0] &= 1; bn_de(d, E->n.k, t, (size_t)b); } while (!esc_vale(E, d)); }
static int ec_pub(int c, const uint8_t *d, uint8_t *xy) { struct ec *E = ec_de(c); bn e, x, y; struct pt g; bn_de(e, E->n.k, d, (size_t)E->c->by); if (!esc_vale(E, e)) return 0; pt_g(E, &g); pt_mul(E, &g, e, &g); if (!pt_afin(E, &g, x, y)) return 0; bn_a(x, E->p.k, xy, (size_t)E->c->by); bn_a(y, E->p.k, xy + E->c->by, (size_t)E->c->by); return 1; }
static int ec_dh(int c, const uint8_t *d, const uint8_t *xy, uint8_t *o) { struct ec *E = ec_de(c); bn e, x; struct pt g; bn_de(e, E->n.k, d, (size_t)E->c->by); if (!esc_vale(E, e) || !pt_lee(E, &g, xy)) return 0; pt_mul(E, &g, e, &g); if (!pt_afin(E, &g, x, 0)) return 0; bn_a(x, E->p.k, o, (size_t)E->c->by); return 1; }
static void ec_z(const struct ec *E, uint64_t *z, const uint8_t *h, size_t n)   /* el resumen, con los bits del orden */
{
    int b = bn_bits(E->n.m, E->n.k); if (n * 8 > (size_t)b) n = (size_t)(b + 7) / 8;
    bn_de(z, E->n.k, h, n); int s = (int)n * 8 - b; if (s > 0) for (int i = 0; i < E->n.k; i++) z[i] = z[i] >> s | (i + 1 < E->n.k ? z[i + 1] << (64 - s) : 0);
    bn t; if (!bn_res(t, z, E->n.m, E->n.k)) memcpy(z, t, (size_t)E->n.k * 8);
}
static int ec_firma(int c, const uint8_t *d, const uint8_t *h, size_t hn, uint8_t *o)
{
    struct ec *E = ec_de(c); const struct md *N = &E->n; bn e, z, k, r, s, t; bn_de(e, N->k, d, (size_t)E->c->by); if (!esc_vale(E, e)) return 0;
    ec_z(E, z, h, hn);
    for (;;) {
        struct pt g; esc_azar(E, k); pt_g(E, &g); pt_mul(E, &g, k, &g); if (!pt_afin(E, &g, r, 0)) continue;
        if (!bn_res(t, r, N->m, N->k)) memcpy(r, t, (size_t)N->k * 8);
        if (bn_cero(r, N->k)) continue;
        bn re, ee, ze, ke; md_en(N, re, r); md_en(N, ee, e); md_en(N, ze, z); md_en(N, ke, k); md_mul(N, t, re, ee); md_sum(N, t, t, ze); md_inv(N, ke, ke); md_mul(N, t, t, ke); md_fuera(N, s, t);
        if (!bn_cero(s, N->k)) break;
    }
    bn_a(r, N->k, o, (size_t)E->c->by); bn_a(s, N->k, o + E->c->by, (size_t)E->c->by); return 1;
}
static int ec_mira(int c, const uint8_t *xy, const uint8_t *h, size_t hn, const uint8_t *f)
{
    struct ec *E = ec_de(c); const struct md *N = &E->n; bn r, s, z, w, u1, u2, t; struct pt q, g; int b = E->c->by; bn_de(r, N->k, f, (size_t)b); bn_de(s, N->k, f + b, (size_t)b);
    if (!esc_vale(E, r) || !esc_vale(E, s) || !pt_lee(E, &q, xy)) return 0;
    ec_z(E, z, h, hn); md_en(N, w, s); md_inv(N, w, w); md_en(N, t, z); md_mul(N, t, t, w); md_fuera(N, u1, t); md_en(N, t, r); md_mul(N, t, t, w); md_fuera(N, u2, t);
    pt_g(E, &g); pt_mul(E, &g, u1, &g); pt_mul(E, &q, u2, &q); pt_sum(E, &g, &g, &q); if (!pt_afin(E, &g, t, 0)) return 0;
    bn v; if (!bn_res(v, t, N->m, N->k)) memcpy(t, v, (size_t)N->k * 8);
    return bn_cmp(t, r, N->k) == 0;
}
/* ------------------------------------------------------------ curva 25519 */
static const uint64_t P25[4] = { 0xffffffffffffffedULL, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 0x7fffffffffffffffULL }, L25[4] = { 0x5812631a5cf5d3edULL, 0x14def9dea2f79cd6ULL, 0x0000000000000000ULL, 0x1000000000000000ULL }, D25[4] = { 0x75eb4dca135978a3ULL, 0x00700a4d4141d8abULL, 0x8cc740797779e898ULL, 0x52036cee2b6ffe73ULL }, I25[4] = { 0xc4ee1b274a0ea0b0ULL, 0x2f431806ad2fe478ULL, 0x2b4d00993dfbd7a7ULL, 0x2b8324804fc1df0bULL },
    BX[4] = { 0xc9562d608f25d51aULL, 0x692cc7609525a7b2ULL, 0xc0a4e231fdd6dc5cULL, 0x216936d3cd6e53feULL }, BY[4] = { 0x6666666666666658ULL, 0x6666666666666666ULL, 0x6666666666666666ULL, 0x6666666666666666ULL };
static void rev(uint8_t *o, const uint8_t *p, int n) { for (int i = 0; i < n; i++) o[i] = p[n - 1 - i]; }
static void le_de(uint64_t *r, const uint8_t *p, int n) { memset(r, 0, 8 * (size_t)((n + 7) / 8)); for (int i = 0; i < n; i++) r[i / 8] |= (uint64_t)p[i] << (8 * (i % 8)); }
static const struct md *m25(int l) { static struct md *M[2]; if (!M[l]) { M[l] = (struct md *)kmalloc(sizeof(struct md)); if (M[l]) md_ini(M[l], l ? L25 : P25, 4); } return M[l]; }
static void x255(const uint8_t *k, const uint8_t *u, uint8_t *o)
{
    const struct md *M = m25(0); uint8_t e[32], uu[32]; memcpy(e, k, 32); memcpy(uu, u, 32); e[0] &= 248; e[31] = (uint8_t)((e[31] & 127) | 64); uu[31] &= 127;
    bn x1, x2v, z2, x3, z3, a, b, c, d, aa, bb, ee, t, a24; bn q; le_de(q, uu, 32); if (bn_cmp(q, P25, 4) >= 0) bn_res(q, q, P25, 4);
    md_en(M, x1, q); memcpy(x2v, M->u, 32); memset(z2, 0, 32); memcpy(x3, x1, 32); memcpy(z3, M->u, 32); memset(t, 0, 32); t[0] = 121665; md_en(M, a24, t); int sw = 0;
    for (int i = 254; i >= 0; i--) {
        int bt = e[i / 8] >> (i % 8) & 1; if (bt != sw) { memcpy(t, x2v, 32); memcpy(x2v, x3, 32); memcpy(x3, t, 32); memcpy(t, z2, 32); memcpy(z2, z3, 32); memcpy(z3, t, 32); } sw = bt;
        md_sum(M, a, x2v, z2); md_mul(M, aa, a, a); md_res(M, b, x2v, z2); md_mul(M, bb, b, b); md_res(M, ee, aa, bb); md_sum(M, c, x3, z3); md_res(M, d, x3, z3); md_mul(M, d, d, a); md_mul(M, c, c, b);
        md_sum(M, t, d, c); md_mul(M, x3, t, t); md_res(M, t, d, c); md_mul(M, t, t, t); md_mul(M, z3, t, x1); md_mul(M, x2v, aa, bb); md_mul(M, t, a24, ee); md_sum(M, t, t, aa); md_mul(M, z2, ee, t);
    }
    if (sw) { memcpy(x2v, x3, 32); memcpy(z2, z3, 32); }
    md_inv(M, z2, z2); md_mul(M, t, x2v, z2); md_fuera(M, q, t); uint8_t be[32]; bn_a(q, 4, be, 32); rev(o, be, 32);
}
struct ed { uint64_t x[4], y[4], z[4], t[4]; };
static void ed_sum(struct ed *r, const struct ed *p, const struct ed *q)
{
    const struct md *M = m25(0); bn a, b, c, d, e, f, g, h, t, u; bn k; memset(t, 0, 32); memcpy(t, D25, 32); md_en(M, k, t); md_sum(M, k, k, k);
    md_res(M, t, p->y, p->x); md_res(M, u, q->y, q->x); md_mul(M, a, t, u); md_sum(M, t, p->y, p->x); md_sum(M, u, q->y, q->x); md_mul(M, b, t, u); md_mul(M, c, p->t, q->t); md_mul(M, c, c, k); md_mul(M, d, p->z, q->z); md_sum(M, d, d, d);
    md_res(M, e, b, a); md_res(M, f, d, c); md_sum(M, g, d, c); md_sum(M, h, b, a); md_mul(M, r->x, e, f); md_mul(M, r->y, g, h); md_mul(M, r->t, e, h); md_mul(M, r->z, f, g);
}
static void ed_cero(struct ed *r) { memset(r, 0, sizeof *r); memcpy(r->y, m25(0)->u, 32); memcpy(r->z, m25(0)->u, 32); }
static void ed_mul(struct ed *r, const uint64_t *e, const struct ed *p) { struct ed o, q = *p; ed_cero(&o); for (int i = 255; i >= 0; i--) { ed_sum(&o, &o, &o); if (e[i / 64] >> (i % 64) & 1) ed_sum(&o, &o, &q); } *r = o; }
static void ed_base(struct ed *r) { const struct md *M = m25(0); bn t; memset(t, 0, 32); memcpy(t, BX, 32); md_en(M, r->x, t); memcpy(t, BY, 32); md_en(M, r->y, t); memcpy(r->z, M->u, 32); md_mul(M, r->t, r->x, r->y); }
static void ed_a(const struct ed *p, uint8_t *o) { const struct md *M = m25(0); bn i, x, y, t; md_inv(M, i, p->z); md_mul(M, t, p->x, i); md_fuera(M, x, t); md_mul(M, t, p->y, i); md_fuera(M, y, t); uint8_t b[32]; bn_a(y, 4, b, 32); rev(o, b, 32); o[31] |= (uint8_t)((x[0] & 1) << 7); }
static int ed_de(struct ed *r, const uint8_t *p)
{
    const struct md *M = m25(0); uint8_t b[32]; memcpy(b, p, 32); int s = b[31] >> 7; b[31] &= 127; bn y, u, v, x, t, d, e; le_de(y, b, 32); if (bn_cmp(y, P25, 4) >= 0) return 0;
    md_en(M, r->y, y); memcpy(r->z, M->u, 32); memset(t, 0, 32); memcpy(t, D25, 32); md_en(M, d, t); md_mul(M, t, r->y, r->y); md_res(M, u, t, M->u); md_mul(M, v, t, d); md_sum(M, v, v, M->u);
    md_inv(M, t, v); md_mul(M, u, u, t);                                 /* x^2 */
    memset(e, 0, 32); e[0] = 3; bn_sum(e, e, P25, 4); for (int i = 0; i < 4; i++) e[i] = e[i] >> 3 | (i < 3 ? e[i + 1] << 61 : 0);   /* (p + 3) / 8 */
    md_pot(M, x, u, e, 4); md_mul(M, t, x, x); if (bn_cmp(t, u, 4)) { memset(t, 0, 32); memcpy(t, I25, 32); md_en(M, t, t); md_mul(M, x, x, t); md_mul(M, t, x, x); if (bn_cmp(t, u, 4)) return 0; }
    md_fuera(M, t, x); if (bn_cero(t, 4) && s) return 0;
    if ((int)(t[0] & 1) != s) { memset(t, 0, 32); md_res(M, x, t, x); }
    memcpy(r->x, x, 32); md_mul(M, r->t, r->x, r->y); return 1;
}
static void ed_esc(uint64_t *r, const uint8_t *h) { bn t; le_de(t, h, 64); bn_mod(r, t, 8, L25, 4); }
static void ed_clave(const uint8_t *k, uint8_t h[64], uint64_t *a) { struct hs s; hs_ini(&s, 3); hs_mete(&s, k, 32); hs_fin(&s, h); h[0] &= 248; h[31] = (uint8_t)((h[31] & 63) | 64); le_de(a, h, 32); }
static void ed_pub(const uint8_t *k, uint8_t *o) { uint8_t h[64]; bn a; struct ed p; ed_clave(k, h, a); ed_base(&p); ed_mul(&p, a, &p); ed_a(&p, o); }
static void ed_firma(const uint8_t *k, const uint8_t *m, size_t n, uint8_t *o)
{
    const struct md *N = m25(1); uint8_t h[64], pub[32], q[64]; bn a, r, c, t, u; struct ed p; struct hs s; ed_clave(k, h, a); ed_pub(k, pub); hs_ini(&s, 3); hs_mete(&s, h + 32, 32); hs_mete(&s, m, n); hs_fin(&s, q); ed_esc(r, q);
    ed_base(&p); ed_mul(&p, r, &p); ed_a(&p, o); hs_ini(&s, 3); hs_mete(&s, o, 32); hs_mete(&s, pub, 32); hs_mete(&s, m, n); hs_fin(&s, q); ed_esc(c, q);
    bn am; bn_mod(am, a, 4, L25, 4); md_en(N, t, c); md_en(N, u, am); md_mul(N, t, t, u); md_en(N, u, r); md_sum(N, t, t, u); md_fuera(N, u, t); uint8_t b[32]; bn_a(u, 4, b, 32); rev(o + 32, b, 32);
}
static int ed_mira(const uint8_t *pub, const uint8_t *m, size_t n, const uint8_t *f)
{
    struct ed A, B, R; bn s, c, t; le_de(s, f + 32, 32); if (bn_cmp(s, L25, 4) >= 0 || !ed_de(&A, pub)) return 0;
    uint8_t q[64], o[32]; struct hs h; hs_ini(&h, 3); hs_mete(&h, f, 32); hs_mete(&h, pub, 32); hs_mete(&h, m, n); hs_fin(&h, q); ed_esc(c, q);
    memset(t, 0, 32); md_res(m25(0), A.x, t, A.x); memset(t, 0, 32); md_res(m25(0), A.t, t, A.t); ed_base(&B); ed_mul(&B, s, &B); ed_mul(&A, c, &A); ed_sum(&R, &B, &A); ed_a(&R, o); return !memcmp(o, f, 32);
}
/* ------------------------------------------------------------ RSA */
static int rsa_pot(const uint8_t *b, size_t bn_, const uint8_t *e, size_t en, const uint8_t *m, size_t mn, uint8_t *o)
{
    while (mn && !*m) { m++; mn--; } int k = (int)(mn + 7) / 8, ek = (int)(en + 7) / 8; if (!k || k > 64 || ek > 64 || !(m[mn - 1] & 1)) return 0;
    struct md *M = (struct md *)kmalloc(sizeof *M); if (!M) return 0; bn mm, x, ee; bn_de(mm, k, m, mn); bn_de(x, k, b, bn_); bn_de(ee, ek, e, en); int r = 0;
    if (bn_cmp(x, mm, k) < 0) { md_ini(M, mm, k); md_en(M, x, x); md_pot(M, x, x, ee, ek); md_fuera(M, x, x); bn_a(x, k, o, mn); r = 1; }
    kfree(M); return r;
}
static int primo(const uint64_t *n, int k)                               /* Miller y Rabin, 12 veces */
{
    static const uint16_t PQ[] = { 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131, 137, 139, 149, 151, 157, 163, 167, 173, 179, 181, 191, 193, 197, 199, 211, 223, 227, 229, 233, 239, 241, 251 };
    for (unsigned i = 0; i < sizeof PQ / sizeof *PQ; i++) { uint32_t r = 0; for (int q = k * 2 - 1; q >= 0; q--) r = (uint32_t)((((uint64_t)r << 32) | (uint32_t)(n[q / 2] >> (32 * (q & 1)))) % PQ[i]); if (!r) return 0; }
    struct md *M = (struct md *)kmalloc(sizeof *M); if (!M) return 0; md_ini(M, n, k); bn n1, d, u, mu; memset(u, 0, sizeof u); u[0] = 1; bn_res(n1, n, u, k); memcpy(d, n1, (size_t)k * 8); int s = 0;
    while (!(d[0] & 1)) { for (int i = 0; i < k; i++) d[i] = d[i] >> 1 | (i + 1 < k ? d[i + 1] << 63 : 0); s++; }
    bn cero; memset(cero, 0, sizeof cero); md_res(M, mu, cero, M->u); int ok = 1;
    for (int v = 0; v < 12 && ok; v++) {
        bn a, x; azar((uint8_t *)a, (size_t)k * 8); a[k - 1] >>= 2; md_en(M, a, a); if (bn_cero(a, k)) continue;
        md_pot(M, x, a, d, k); if (!bn_cmp(x, M->u, k) || !bn_cmp(x, mu, k)) continue;
        int bien = 0; for (int i = 1; i < s && !bien; i++) { md_mul(M, x, x, x); if (!bn_cmp(x, mu, k)) bien = 1; }
        ok = bien;
    }
    kfree(M); return ok;
}
static uint32_t bn_mod32(const uint64_t *a, int k, uint32_t m) { uint64_t r = 0; for (int q = k * 2 - 1; q >= 0; q--) r = ((r << 32) | (uint32_t)(a[q / 2] >> (32 * (q & 1)))) % m; return (uint32_t)r; }
static void primo_nuevo(uint64_t *p, int bits, uint32_t e)
{
    int k = (bits + 63) / 64; do { azar((uint8_t *)p, (size_t)k * 8); int s = k * 64 - bits; p[k - 1] = p[k - 1] << s >> s; p[k - 1] |= 3ULL << ((bits - 1) % 64 - 1); p[0] |= 1; wu_tick(); } while (bn_mod32(p, k, e) == 1 || !primo(p, k));
}
/* n, d, p, q, dp, dq, qi: seguidos, n y d de `by` bytes y los demas de la mitad */
static int rsa_nueva(int bits, uint32_t e, uint8_t *o)
{
    int k = bits / 64, h = k / 2, by = bits / 8; if (bits < 512 || bits > 4096 || bits % 128 || e < 3 || !(e & 1)) return 0;
    bn p, q, n, f, p1, q1, d, u, t; memset(u, 0, sizeof u); u[0] = 1;
    memset(p, 0, sizeof p); memset(q, 0, sizeof q); primo_nuevo(p, bits / 2, e); do primo_nuevo(q, bits / 2, e); while (!bn_cmp(p, q, h));
    if (bn_cmp(p, q, h) < 0) { memcpy(t, p, sizeof t); memcpy(p, q, sizeof t); memcpy(q, t, sizeof t); }
    bn_res(p1, p, u, h); bn_res(q1, q, u, h);
    memset(n, 0, sizeof n); memset(f, 0, sizeof f);
    for (int i = 0; i < h; i++) { uint64_t c = 0, g = 0; for (int j = 0; j < h; j++) { u128 v = (u128)p[i] * q[j] + n[i + j] + c; n[i + j] = (uint64_t)v; c = (uint64_t)(v >> 64); v = (u128)p1[i] * q1[j] + f[i + j] + g; f[i + j] = (uint64_t)v; g = (uint64_t)(v >> 64); } n[i + h] = c; f[i + h] = g; }
    uint32_t r = bn_mod32(f, k, e); int64_t a = r, b = e, x = 1, y = 0; while (b) { int64_t z = a / b, w = a - z * b; a = b; b = w; w = x - z * y; x = y; y = w; } if (a != 1) return 0;   /* d = (1 + f * (-1/f mod e)) / e */
    x %= (int64_t)e; if (x < 0) x += e; uint64_t m = (e - (uint64_t)x) % e; uint64_t c = 1; memset(d, 0, sizeof d); for (int i = 0; i < k; i++) { u128 v = (u128)f[i] * m + c; d[i] = (uint64_t)v; c = (uint64_t)(v >> 64); }
    uint64_t rr = c; for (int i = k * 2 - 1; i >= 0; i--) { uint64_t v = rr << 32 | (uint32_t)(d[i / 2] >> (32 * (i & 1))); uint64_t z = v / e; rr = v % e; d[i / 2] = (i & 1) ? (d[i / 2] & 0xFFFFFFFFu) | z << 32 : (d[i / 2] & 0xFFFFFFFF00000000ULL) | (uint32_t)z; }
    bn dp, dq, qi; bn_mod(dp, d, k, p1, h); bn_mod(dq, d, k, q1, h); struct md *M = (struct md *)kmalloc(sizeof *M); if (!M) return 0; md_ini(M, p, h); md_en(M, t, q); md_inv(M, t, t); md_fuera(M, qi, t); kfree(M);
    bn_a(n, k, o, (size_t)by); bn_a(d, k, o + by, (size_t)by); const uint64_t *R[5] = { p, q, dp, dq, qi }; for (int i = 0; i < 5; i++) bn_a(R[i], h, o + 2 * by + i * by / 2, (size_t)by / 2);
    return 1;
}
/* ------------------------------------------------------------ __cri(que, ...) */
static jv ent(struct jrt *rt, jv *args, int argc, int i, const uint8_t **p, uint32_t *n) { (void)rt; static const uint8_t z[1]; *p = z; *n = 0; if (i < argc) (void)js_bin_bytes(args[i], p, n); if (!*p) *p = z; return jundef(); }
static jv g_cri(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv; (void)magic; const uint8_t *a, *b, *c, *d; uint32_t an, bn_, cn, dn; int op = (int)f64_to_i64(js_tonum(rt, ARG(0))), x = (int)f64_to_i64(js_tonum(rt, ARG(1)));
    ent(rt, args, argc, 2, &a, &an); ent(rt, args, argc, 3, &b, &bn_); ent(rt, args, argc, 4, &c, &cn); ent(rt, args, argc, 5, &d, &dn); uint8_t o[3 * 1024]; uint32_t by = x >= 0 && x < 3 ? (uint32_t)CV[x].by : 0;
#define U8(p, n) jobjv(js_bin_u8_new(rt, (p), (n)))
    switch (op) {
    case 0: { struct hs s; if (x < 0 || x > 3) break; hs_ini(&s, x); for (uint32_t i = 0; i < an; i += 1u << 20) { hs_mete(&s, a + i, an - i < (1u << 20) ? an - i : 1u << 20); wu_tick(); } uint32_t l = s.sal; hs_fin(&s, o); return U8(o, l); }
    case 1: { struct hm m; if (x < 0 || x > 3) break; hm_ini(&m, x, a, an); uint32_t l = m.i.sal; hs_mete(&m.i, b, bn_); hm_fin(&m, o); return U8(o, l); }
    case 2: { uint32_t it = f64_to_u32(js_tonum(rt, ARG(4))), l = f64_to_u32(js_tonum(rt, ARG(5))); if (x < 0 || x > 3 || !it || l > 65536) break; jobj *r = js_bin_u8_new(rt, 0, l); const uint8_t *p; uint32_t n; js_bin_bytes(jobjv(r), &p, &n); pbkdf2(x, a, an, b, bn_, it, (uint8_t *)p, l); return jobjv(r); }
    case 3: {                                                            /* AES: x: 0 CBC cifra, 1 CBC descifra (sin relleno), 2 CTR (bits en ARG(6)), 3 GCM cifra (etiqueta al final), 4 GCM descifra, 5 envuelve, 6 desenvuelve; a clave, b iv, c datos, d aad */
        if (an != 16 && an != 24 && an != 32) break;
        struct aes A; aes_ini(&A, a, (int)an); int tl = (int)f64_to_i64(js_tonum(rt, ARG(6)));
        if (x == 4 && cn < (uint32_t)tl) return jnull();
        uint32_t n = x == 3 ? cn + (uint32_t)tl : x == 4 ? cn - (uint32_t)tl : x == 5 ? cn + 8 : x == 6 ? cn - 8 : cn; jobj *r = js_bin_u8_new(rt, 0, n); const uint8_t *q; uint32_t qn; js_bin_bytes(jobjv(r), &q, &qn); uint8_t *w = (uint8_t *)q;
        uint8_t v[16], t[16];
        if (x < 2) { if (bn_ != 16 || cn % 16) break; memcpy(v, b, 16); for (uint32_t i = 0; i < cn; i += 16) { if (!x) { for (int j = 0; j < 16; j++) v[j] ^= c[i + j]; aes_blq(&A, v, w + i, 0); memcpy(v, w + i, 16); } else { memcpy(t, c + i, 16); aes_blq(&A, c + i, w + i, 1); for (int j = 0; j < 16; j++) w[i + j] ^= v[j]; memcpy(v, t, 16); } if ((i & 0xFFFF0) == 0) wu_tick(); } return jobjv(r); }
        if (x == 2) { if (bn_ != 16) break; memcpy(v, b, 16); aes_ctr(&A, v, tl, c, w, cn); return jobjv(r); }
        if (x == 3) { gcm(&A, b, bn_, d, dn, c, w, cn, 0, t); memcpy(w + cn, t, (size_t)tl); return jobjv(r); }
        if (x == 4) { gcm(&A, b, bn_, d, dn, c, w, n, 1, t); uint8_t m = 0; for (int i = 0; i < tl; i++) m |= t[i] ^ c[n + (uint32_t)i]; if (m) { memset(w, 0, n); return jnull(); } return jobjv(r); }
        if (cn % 8 || cn < 16) break;
        uint32_t m = (x == 5 ? cn : cn - 8) / 8; memset(v, 0xA6, 8); if (x == 5) memmove(w + 8, c, cn); else { memcpy(v, c, 8); memcpy(w, c + 8, cn - 8); }
        if (x == 5) { for (uint32_t j = 0; j < 6; j++) for (uint32_t i = 1; i <= m; i++) { memcpy(v + 8, w + 8 * i, 8); aes_blq(&A, v, t, 0); memcpy(w + 8 * i, t + 8, 8); memcpy(v, t, 8); pb64(v, be64(v) ^ (m * j + i)); } memcpy(w, v, 8); return jobjv(r); }
        for (int j = 5; j >= 0; j--) for (uint32_t i = m; i >= 1; i--) { pb64(v, be64(v) ^ (m * (uint32_t)j + i)); memcpy(v + 8, w + 8 * (i - 1), 8); aes_blq(&A, v, t, 1); memcpy(v, t, 8); memcpy(w + 8 * (i - 1), t + 8, 8); }
        for (int i = 0; i < 8; i++) if (v[i] != 0xA6) return jnull();
        return jobjv(r); }
    case 4: { if (x < 0 || x > 65536) break; jobj *r = js_bin_u8_new(rt, 0, (uint32_t)x); const uint8_t *p; uint32_t n; js_bin_bytes(jobjv(r), &p, &n); if (n) azar((uint8_t *)p, n); return jobjv(r); }
    case 5: { if (!by) break; bn e; esc_azar(ec_de(x), e); bn_a(e, CV[x].k, o, by); return U8(o, by); }
    case 6: if (!by || an != by || !ec_pub(x, a, o)) return jnull(); return U8(o, 2 * by);
    case 7: if (!by || an != by || bn_ != 2 * by || !ec_dh(x, a, b, o)) return jnull(); return U8(o, by);
    case 8: if (!by || an != by || !ec_firma(x, a, b, bn_, o)) return jnull(); return U8(o, 2 * by);
    case 9: return jbool(by && an == 2 * by && cn == 2 * by && ec_mira(x, a, b, bn_, c));
    case 10: { struct pt p; return jbool(by && an == 2 * by && pt_lee(ec_de(x), &p, a)); }
    case 11: if (cn > 512 || an > 512 || bn_ > 512 || !rsa_pot(a, an, b, bn_, c, cn, o)) return jnull(); while (cn && !*c) { c++; cn--; } return U8(o, cn);
    case 12: { uint32_t e = f64_to_u32(js_tonum(rt, ARG(2))); if (!rsa_nueva(x, e, o)) return jnull(); return U8(o, (uint32_t)x / 8 * 9 / 2); }
    case 13: if (an != 32 || bn_ != 32) return jnull(); x255(a, b, o); return U8(o, 32);
    case 14: if (an != 32) return jnull(); ed_pub(a, o); return U8(o, 32);
    case 15: if (an != 32) return jnull(); ed_firma(a, b, bn_, o); return U8(o, 64);
    case 16: return jbool(an == 32 && cn == 64 && ed_mira(a, b, bn_, c));
    }
    js_throw_err(rt, E_TYPE, "datos no validos"); return jundef();
}
void js_cripto_init(struct jrt *rt) { js_def(rt, rt->global, js_intern_c(rt, "__cri"), jobjv(js_native(rt, "__cri", g_cri, 2, 0)), 0); }
