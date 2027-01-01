/* SOMA_371_VPN: ver wgcrypto.h */
#include "wgcrypto.h"

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void ple32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t rotl(uint32_t x, int n) { return x << n | x >> (32 - n); }
static uint32_t rotr(uint32_t x, int n) { return x >> n | x << (32 - n); }
static void cero(void *p, size_t n) { volatile uint8_t *q = (volatile uint8_t *)p; while (n--) *q++ = 0; }

/* ---------------------------------------------------------------- ChaCha20 */
#define QR(a, b, c, d) do { a += b; d ^= a; d = rotl(d, 16); c += d; b ^= c; b = rotl(b, 12); a += b; d ^= a; d = rotl(d, 8); c += d; b ^= c; b = rotl(b, 7); } while (0)
static void bloque(const uint8_t key[32], uint32_t ctr, const uint8_t nonce[12], uint8_t out[64])
{
    uint32_t s[16] = { 0x61707865, 0x3320646e, 0x79622d32, 0x6b206574 }, x[16];
    for (int i = 0; i < 8; i++) s[4 + i] = le32(key + 4 * i);
    s[12] = ctr; s[13] = le32(nonce); s[14] = le32(nonce + 4); s[15] = le32(nonce + 8);
    for (int i = 0; i < 16; i++) x[i] = s[i];
    for (int i = 0; i < 10; i++) {
        QR(x[0], x[4], x[8], x[12]); QR(x[1], x[5], x[9], x[13]); QR(x[2], x[6], x[10], x[14]); QR(x[3], x[7], x[11], x[15]);
        QR(x[0], x[5], x[10], x[15]); QR(x[1], x[6], x[11], x[12]); QR(x[2], x[7], x[8], x[13]); QR(x[3], x[4], x[9], x[14]);
    }
    for (int i = 0; i < 16; i++) ple32(out + 4 * i, x[i] + s[i]);
}
size_t (*chacha_bloques)(const uint32_t estado[16], const uint8_t *in, uint8_t *out, size_t n);
int (*chacha_puede)(void);
void chacha20_xor(const uint8_t key[32], uint32_t ctr, const uint8_t nonce[12], const uint8_t *in, uint8_t *out, size_t n)
{
    uint8_t ks[64];
    if (n >= 256 && chacha_bloques && (!chacha_puede || chacha_puede())) {                     /* SOMA_1639_CIFRADO_AGIL */
        uint32_t s[16] = { 0x61707865, 0x3320646e, 0x79622d32, 0x6b206574 };
        for (int i = 0; i < 8; i++) s[4 + i] = le32(key + 4 * i);
        s[12] = ctr; s[13] = le32(nonce); s[14] = le32(nonce + 4); s[15] = le32(nonce + 8);
        size_t k = chacha_bloques(s, in, out, n / 64); ctr += (uint32_t)k; in += 64 * k; out += 64 * k; n -= 64 * k; cero(s, sizeof s);
    }
    while (n) {
        bloque(key, ctr++, nonce, ks);
        size_t k = n < 64 ? n : 64;
        for (size_t i = 0; i < k; i++) out[i] = in[i] ^ ks[i];
        in += k; out += k; n -= k;
    }
    cero(ks, sizeof ks);
}

/* ---------------------------------------------------------------- Poly1305 (limbs de 26 bits, por bloques: sin copiar el paquete) */
struct poly { uint32_t r[5], s[4], h[5], pad[4]; };
static void poly_ini(struct poly *p, const uint8_t key[32])
{
    p->r[0] = le32(key) & 0x3ffffff; p->r[1] = (le32(key + 3) >> 2) & 0x3ffff03; p->r[2] = (le32(key + 6) >> 4) & 0x3ffc0ff;
    p->r[3] = (le32(key + 9) >> 6) & 0x3f03fff; p->r[4] = (le32(key + 12) >> 8) & 0x00fffff;
    for (int i = 0; i < 4; i++) { p->s[i] = p->r[i + 1] * 5; p->pad[i] = le32(key + 16 + 4 * i); }
    for (int i = 0; i < 5; i++) p->h[i] = 0;
}
static void poly_bloque(struct poly *p, const uint8_t b[16], uint32_t alto)
{
    const uint32_t M = 0x3ffffff;
    uint32_t r0 = p->r[0], r1 = p->r[1], r2 = p->r[2], r3 = p->r[3], r4 = p->r[4], s1 = p->s[0], s2 = p->s[1], s3 = p->s[2], s4 = p->s[3];
    uint32_t h0 = p->h[0] + (le32(b) & M), h1 = p->h[1] + ((le32(b + 3) >> 2) & M), h2 = p->h[2] + ((le32(b + 6) >> 4) & M), h3 = p->h[3] + ((le32(b + 9) >> 6) & M), h4 = p->h[4] + ((le32(b + 12) >> 8) | alto);
    uint64_t d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3 + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
    uint64_t d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4 + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
    uint64_t d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0 + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
    uint64_t d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1 + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
    uint64_t d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;
    uint32_t c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & M;
    d1 += c; c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & M;
    d2 += c; c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & M;
    d3 += c; c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & M;
    d4 += c; c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & M;
    h0 += c * 5; c = h0 >> 26; h0 &= M; h1 += c;
    p->h[0] = h0; p->h[1] = h1; p->h[2] = h2; p->h[3] = h3; p->h[4] = h4;
}
/* n bytes; el ultimo trozo: con relleno de ceros como bloque entero (AEAD) o con el 1 detras (Poly1305 suelto) */
static void poly_mas(struct poly *p, const uint8_t *m, size_t n, int relleno_aead)
{
    while (n >= 16) { poly_bloque(p, m, 1u << 24); m += 16; n -= 16; }
    if (n) {
        uint8_t b[16]; size_t i = 0;
        for (; i < n; i++) b[i] = m[i];
        if (relleno_aead) { for (; i < 16; i++) b[i] = 0; poly_bloque(p, b, 1u << 24); }
        else { b[i++] = 1; for (; i < 16; i++) b[i] = 0; poly_bloque(p, b, 0); }
    }
}
static void poly_fin(struct poly *p, uint8_t mac[16])
{
    const uint32_t M = 0x3ffffff;
    uint32_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], h3 = p->h[3], h4 = p->h[4];
    uint32_t c = h1 >> 26; h1 &= M; h2 += c; c = h2 >> 26; h2 &= M; h3 += c; c = h3 >> 26; h3 &= M; h4 += c; c = h4 >> 26; h4 &= M; h0 += c * 5; c = h0 >> 26; h0 &= M; h1 += c;
    uint32_t g0 = h0 + 5; c = g0 >> 26; g0 &= M;
    uint32_t g1 = h1 + c; c = g1 >> 26; g1 &= M;
    uint32_t g2 = h2 + c; c = g2 >> 26; g2 &= M;
    uint32_t g3 = h3 + c; c = g3 >> 26; g3 &= M;
    uint32_t g4 = h4 + c - (1u << 26);
    uint32_t mask = (g4 >> 31) - 1;                                   /* h >= p: se queda g */
    g0 &= mask; g1 &= mask; g2 &= mask; g3 &= mask; g4 &= mask; mask = ~mask;
    h0 = (h0 & mask) | g0; h1 = (h1 & mask) | g1; h2 = (h2 & mask) | g2; h3 = (h3 & mask) | g3; h4 = (h4 & mask) | g4;
    h0 = h0 | h1 << 26; h1 = h1 >> 6 | h2 << 20; h2 = h2 >> 12 | h3 << 14; h3 = h3 >> 18 | h4 << 8;
    uint64_t f = (uint64_t)h0 + p->pad[0]; h0 = (uint32_t)f;
    f = (uint64_t)h1 + p->pad[1] + (f >> 32); h1 = (uint32_t)f;
    f = (uint64_t)h2 + p->pad[2] + (f >> 32); h2 = (uint32_t)f;
    f = (uint64_t)h3 + p->pad[3] + (f >> 32); h3 = (uint32_t)f;
    ple32(mac, h0); ple32(mac + 4, h1); ple32(mac + 8, h2); ple32(mac + 12, h3);
    cero(p, sizeof *p);
}
void poly1305(uint8_t mac[16], const uint8_t *m, size_t n, const uint8_t key[32])
{
    struct poly p; poly_ini(&p, key); poly_mas(&p, m, n, 0); poly_fin(&p, mac);
}
static void aead_tag(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *ad, size_t adn, const uint8_t *ct, size_t n, uint8_t tag[16])
{
    uint8_t pk[64], l[16]; struct poly p;
    bloque(key, 0, nonce, pk);
    poly_ini(&p, pk);
    poly_mas(&p, ad, adn, 1); poly_mas(&p, ct, n, 1);
    ple32(l, (uint32_t)adn); ple32(l + 4, (uint32_t)((uint64_t)adn >> 32)); ple32(l + 8, (uint32_t)n); ple32(l + 12, (uint32_t)((uint64_t)n >> 32));
    poly_bloque(&p, l, 1u << 24);
    poly_fin(&p, tag);
    cero(pk, sizeof pk);
}
void aead_sella(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *ad, size_t adn, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[16])
{
    chacha20_xor(key, 1, nonce, in, out, n);
    aead_tag(key, nonce, ad, adn, out, n, tag);
}
int aead_abre(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *ad, size_t adn, const uint8_t *in, size_t n, const uint8_t tag[16], uint8_t *out)
{
    uint8_t t[16]; aead_tag(key, nonce, ad, adn, in, n, t);
    uint8_t d = 0; for (int i = 0; i < 16; i++) d |= (uint8_t)(t[i] ^ tag[i]);
    if (d) return -1;
    chacha20_xor(key, 1, nonce, in, out, n);
    return 0;
}

/* ---------------------------------------------------------------- BLAKE2s */
static const uint32_t IV[8] = { 0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19 };
static const uint8_t SIGMA[10][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }, { 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
    { 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 }, { 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
    { 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 }, { 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
    { 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 }, { 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
    { 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 }, { 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 } };
static void comprime(struct blake2s *s, int ultimo)
{
    uint32_t v[16], m[16];
    for (int i = 0; i < 16; i++) m[i] = le32(s->b + 4 * i);
    for (int i = 0; i < 8; i++) { v[i] = s->h[i]; v[i + 8] = IV[i]; }
    v[12] ^= s->t[0]; v[13] ^= s->t[1];
    if (ultimo) v[14] = ~v[14];
#define G(a, b, c, d, x, y) do { v[a] += v[b] + x; v[d] = rotr(v[d] ^ v[a], 16); v[c] += v[d]; v[b] = rotr(v[b] ^ v[c], 12); v[a] += v[b] + y; v[d] = rotr(v[d] ^ v[a], 8); v[c] += v[d]; v[b] = rotr(v[b] ^ v[c], 7); } while (0)
    for (int r = 0; r < 10; r++) {
        const uint8_t *z = SIGMA[r];
        G(0, 4, 8, 12, m[z[0]], m[z[1]]); G(1, 5, 9, 13, m[z[2]], m[z[3]]); G(2, 6, 10, 14, m[z[4]], m[z[5]]); G(3, 7, 11, 15, m[z[6]], m[z[7]]);
        G(0, 5, 10, 15, m[z[8]], m[z[9]]); G(1, 6, 11, 12, m[z[10]], m[z[11]]); G(2, 7, 8, 13, m[z[12]], m[z[13]]); G(3, 4, 9, 14, m[z[14]], m[z[15]]);
    }
#undef G
    for (int i = 0; i < 8; i++) s->h[i] ^= v[i] ^ v[i + 8];
}
void blake2s_ini(struct blake2s *s, uint32_t outlen, const uint8_t *key, uint32_t keylen)
{
    for (int i = 0; i < 8; i++) s->h[i] = IV[i];
    s->h[0] ^= 0x01010000u ^ (keylen << 8) ^ outlen;
    s->t[0] = s->t[1] = 0; s->c = 0; s->outlen = outlen;
    for (int i = 0; i < 64; i++) s->b[i] = 0;
    if (keylen) { blake2s_mas(s, key, keylen); s->c = 64; }
}
void blake2s_mas(struct blake2s *s, const void *d, size_t n)
{
    const uint8_t *p = (const uint8_t *)d;
    for (size_t i = 0; i < n; i++) {
        if (s->c == 64) { s->t[0] += 64; if (s->t[0] < 64) s->t[1]++; comprime(s, 0); s->c = 0; }
        s->b[s->c++] = p[i];
    }
}
void blake2s_fin(struct blake2s *s, uint8_t *out)
{
    s->t[0] += s->c; if (s->t[0] < s->c) s->t[1]++;
    while (s->c < 64) s->b[s->c++] = 0;
    comprime(s, 1);
    uint8_t h[32]; for (int i = 0; i < 8; i++) ple32(h + 4 * i, s->h[i]);
    for (uint32_t i = 0; i < s->outlen; i++) out[i] = h[i];
    cero(s, sizeof *s); cero(h, sizeof h);
}
void blake2s(uint8_t *out, uint32_t outlen, const uint8_t *key, uint32_t keylen, const void *in, size_t n)
{
    struct blake2s s; blake2s_ini(&s, outlen, key, keylen); blake2s_mas(&s, in, n); blake2s_fin(&s, out);
}
void hmac_blake2s(const uint8_t *key, size_t klen, const void *in, size_t n, uint8_t out[32])
{
    uint8_t k[64], t[32]; struct blake2s s;
    for (int i = 0; i < 64; i++) k[i] = 0;
    if (klen > 64) blake2s(k, 32, 0, 0, key, klen); else for (size_t i = 0; i < klen; i++) k[i] = key[i];
    for (int i = 0; i < 64; i++) k[i] ^= 0x36;
    blake2s_ini(&s, 32, 0, 0); blake2s_mas(&s, k, 64); blake2s_mas(&s, in, n); blake2s_fin(&s, t);
    for (int i = 0; i < 64; i++) k[i] ^= 0x36 ^ 0x5c;
    blake2s_ini(&s, 32, 0, 0); blake2s_mas(&s, k, 64); blake2s_mas(&s, t, 32); blake2s_fin(&s, out);
    cero(k, sizeof k); cero(t, sizeof t);
}
void wg_kdf(const uint8_t ck[32], const uint8_t *in, size_t n, uint8_t *t1, uint8_t *t2, uint8_t *t3)
{
    uint8_t t0[32], a[33], b[32];
    hmac_blake2s(ck, 32, in, n, t0);
    a[0] = 1; hmac_blake2s(t0, 32, a, 1, b);
    if (t1) for (int i = 0; i < 32; i++) t1[i] = b[i];
    if (t2 || t3) { for (int i = 0; i < 32; i++) a[i] = b[i]; a[32] = 2; hmac_blake2s(t0, 32, a, 33, b); if (t2) for (int i = 0; i < 32; i++) t2[i] = b[i]; }
    if (t3) { for (int i = 0; i < 32; i++) a[i] = b[i]; a[32] = 3; hmac_blake2s(t0, 32, a, 33, b); for (int i = 0; i < 32; i++) t3[i] = b[i]; }
    cero(t0, 32); cero(a, 33); cero(b, 32);
}
