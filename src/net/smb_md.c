/* SOMA_613_SMB: MD4, MD5 y HMAC-MD5 (ver smb_md.h) */
#include "smb_md.h"

static uint32_t rol(uint32_t x, int s) { return x << s | x >> (32 - s); }
static uint32_t le(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void pon(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void md4_bloque(uint32_t h[4], const uint8_t *b)
{
    uint32_t X[16], a = h[0], B = h[1], c = h[2], d = h[3];
    for (int i = 0; i < 16; i++) X[i] = le(b + 4 * i);
#define F(x, y, z) (((x) & (y)) | (~(x) & (z)))
#define G(x, y, z) (((x) & (y)) | ((x) & (z)) | ((y) & (z)))
#define H(x, y, z) ((x) ^ (y) ^ (z))
    static const int s1[4] = { 3, 7, 11, 19 }, s2[4] = { 3, 5, 9, 13 }, s3[4] = { 3, 9, 11, 15 };
    for (int i = 0; i < 16; i++) { uint32_t t = rol(a + F(B, c, d) + X[i], s1[i & 3]); a = d; d = c; c = B; B = t; }
    static const int o2[16] = { 0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15 };
    for (int i = 0; i < 16; i++) { uint32_t t = rol(a + G(B, c, d) + X[o2[i]] + 0x5A827999u, s2[i & 3]); a = d; d = c; c = B; B = t; }
    static const int o3[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
    for (int i = 0; i < 16; i++) { uint32_t t = rol(a + H(B, c, d) + X[o3[i]] + 0x6ED9EBA1u, s3[i & 3]); a = d; d = c; c = B; B = t; }
#undef F
#undef G
#undef H
    h[0] += a; h[1] += B; h[2] += c; h[3] += d;
}
static const uint32_t K5[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
    0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
    0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
    0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
static const int S5[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                            4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
static void md5_bloque(uint32_t h[4], const uint8_t *b)
{
    uint32_t M[16], a = h[0], B = h[1], c = h[2], d = h[3];
    for (int i = 0; i < 16; i++) M[i] = le(b + 4 * i);
    for (int i = 0; i < 64; i++) {
        uint32_t f; int g;
        if (i < 16) { f = (B & c) | (~B & d); g = i; }
        else if (i < 32) { f = (d & B) | (~d & c); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = B ^ c ^ d; g = (3 * i + 5) & 15; }
        else { f = c ^ (B | ~d); g = (7 * i) & 15; }
        uint32_t t = d; d = c; c = B; B = B + rol(a + f + K5[i] + M[g], S5[i]); a = t;
    }
    h[0] += a; h[1] += B; h[2] += c; h[3] += d;
}
static void resumen(void (*blq)(uint32_t *, const uint8_t *), const void *m, size_t n, uint8_t out[16])
{
    uint32_t h[4] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u };
    const uint8_t *p = (const uint8_t *)m; size_t r = n;
    while (r >= 64) { blq(h, p); p += 64; r -= 64; }
    uint8_t b[128] = { 0 }; size_t k = 0;
    for (; k < r; k++) b[k] = p[k];
    b[k] = 0x80;
    size_t tot = r < 56 ? 64 : 128;
    uint64_t bits = (uint64_t)n * 8u;
    for (int i = 0; i < 8; i++) b[tot - 8 + i] = (uint8_t)(bits >> (8 * i));
    blq(h, b); if (tot == 128) blq(h, b + 64);
    for (int i = 0; i < 4; i++) pon(out + 4 * i, h[i]);
}
void md4(const void *m, size_t n, uint8_t out[16]) { resumen(md4_bloque, m, n, out); }
void md5(const void *m, size_t n, uint8_t out[16]) { resumen(md5_bloque, m, n, out); }
void hmac_md5(const uint8_t *k, size_t kn, const void *m, size_t n, uint8_t out[16])
{
    uint8_t key[64] = { 0 }, ip[64], op[64], t[16];
    if (kn > 64) { md5(k, kn, key); kn = 16; } else for (size_t i = 0; i < kn; i++) key[i] = k[i];
    for (int i = 0; i < 64; i++) { ip[i] = key[i] ^ 0x36; op[i] = key[i] ^ 0x5c; }
    /* md5(ip || m): sin reservar memoria, a bloques */
    uint32_t h[4] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u };
    md5_bloque(h, ip);
    const uint8_t *p = (const uint8_t *)m; size_t r = n;
    while (r >= 64) { md5_bloque(h, p); p += 64; r -= 64; }
    uint8_t b[128] = { 0 }; size_t q = 0;
    for (; q < r; q++) b[q] = p[q];
    b[q] = 0x80;
    size_t tot = r < 56 ? 64 : 128; uint64_t bits = (uint64_t)(n + 64) * 8u;
    for (int i = 0; i < 8; i++) b[tot - 8 + i] = (uint8_t)(bits >> (8 * i));
    md5_bloque(h, b); if (tot == 128) md5_bloque(h, b + 64);
    for (int i = 0; i < 4; i++) pon(t + 4 * i, h[i]);
    uint8_t o[80]; for (int i = 0; i < 64; i++) o[i] = op[i];
    for (int i = 0; i < 16; i++) o[64 + i] = t[i];
    md5(o, 80, out);
}
