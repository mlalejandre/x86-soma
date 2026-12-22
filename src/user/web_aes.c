/* SOMA_1002_CIFRADO: AES-128-GCM con las instrucciones del procesador (AES-NI y PCLMULQDQ), para el proceso del navegador (ring 3).
 * El de src/core/tlscrypto.c es por software: unos 20 MB/s. Da lo mismo octeto a octeto (tests/test_gcm_hw_1002.c) y no depende de tablas,
 * asi que tampoco deja rastro de la clave en la cache. Se compila aparte, sin -mgeneral-regs-only; el nucleo no lo lleva. */
#include <stdint.h>
#include <stddef.h>
#if defined(__x86_64__)
#include <emmintrin.h>
#include <tmmintrin.h>
#include <smmintrin.h>
#include <wmmintrin.h>
extern int (*tls_gcm_hw)(int abre, const uint8_t key[16], const uint8_t iv[12], const uint8_t *aad, size_t alen, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[16]);
#define HW __attribute__((target("aes,pclmul,sse4.1,ssse3,sse2")))

HW static inline __m128i paso(__m128i k, __m128i g) { g = _mm_shuffle_epi32(g, 0xff); k = _mm_xor_si128(k, _mm_slli_si128(k, 4)); k = _mm_xor_si128(k, _mm_slli_si128(k, 4)); k = _mm_xor_si128(k, _mm_slli_si128(k, 4)); return _mm_xor_si128(k, g); }
HW static void claves(__m128i k[11], const uint8_t key[16])
{
    k[0] = _mm_loadu_si128((const __m128i *)key);
#define P(i, r) k[i] = paso(k[i - 1], _mm_aeskeygenassist_si128(k[i - 1], r))
    P(1, 0x01); P(2, 0x02); P(3, 0x04); P(4, 0x08); P(5, 0x10); P(6, 0x20); P(7, 0x40); P(8, 0x80); P(9, 0x1b); P(10, 0x36);
#undef P
}
HW static inline __m128i cifra(const __m128i k[11], __m128i b) { b = _mm_xor_si128(b, k[0]); for (int i = 1; i < 10; i++) b = _mm_aesenc_si128(b, k[i]); return _mm_aesenclast_si128(b, k[10]); }
HW static inline __m128i vuelta(__m128i x) { return _mm_shuffle_epi8(x, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)); }
/* el producto sin reducir, en tres trozos que se pueden ir sumando */
struct prod { __m128i lo, hi, me; };
HW static inline void suma(struct prod *p, __m128i a, __m128i b)
{
    p->lo = _mm_xor_si128(p->lo, _mm_clmulepi64_si128(a, b, 0x00)); p->hi = _mm_xor_si128(p->hi, _mm_clmulepi64_si128(a, b, 0x11));
    p->me = _mm_xor_si128(p->me, _mm_xor_si128(_mm_clmulepi64_si128(a, b, 0x10), _mm_clmulepi64_si128(a, b, 0x01)));
}
HW static inline __m128i reduce(const struct prod *p)                    /* modulo x^128 + x^7 + x^2 + x + 1, con los bits al reves (Intel 323640) */
{
    __m128i t3 = _mm_xor_si128(p->lo, _mm_slli_si128(p->me, 8)), t6 = _mm_xor_si128(p->hi, _mm_srli_si128(p->me, 8)), t7, t8, t9, t2, t4, t5;
    t7 = _mm_srli_epi32(t3, 31); t8 = _mm_srli_epi32(t6, 31); t3 = _mm_slli_epi32(t3, 1); t6 = _mm_slli_epi32(t6, 1);
    t9 = _mm_srli_si128(t7, 12); t8 = _mm_slli_si128(t8, 4); t7 = _mm_slli_si128(t7, 4); t3 = _mm_or_si128(t3, t7); t6 = _mm_or_si128(t6, _mm_or_si128(t8, t9));
    t7 = _mm_xor_si128(_mm_slli_epi32(t3, 31), _mm_xor_si128(_mm_slli_epi32(t3, 30), _mm_slli_epi32(t3, 25))); t8 = _mm_srli_si128(t7, 4); t3 = _mm_xor_si128(t3, _mm_slli_si128(t7, 12));
    t2 = _mm_srli_epi32(t3, 1); t4 = _mm_srli_epi32(t3, 2); t5 = _mm_srli_epi32(t3, 7);
    t2 = _mm_xor_si128(_mm_xor_si128(t2, t4), _mm_xor_si128(t5, t8)); return _mm_xor_si128(t6, _mm_xor_si128(t3, t2));
}
HW static inline __m128i por(__m128i a, __m128i b) { struct prod p = { _mm_setzero_si128(), _mm_setzero_si128(), _mm_setzero_si128() }; suma(&p, a, b); return reduce(&p); }
HW static __m128i huella(__m128i y, const __m128i h[4], const uint8_t *p, size_t n)       /* h: H, H^2, H^3, H^4 */
{
    for (; n >= 64; n -= 64, p += 64) {
        struct prod q = { _mm_setzero_si128(), _mm_setzero_si128(), _mm_setzero_si128() };
        suma(&q, _mm_xor_si128(y, vuelta(_mm_loadu_si128((const __m128i *)p))), h[3]);
        for (int i = 1; i < 4; i++) suma(&q, vuelta(_mm_loadu_si128((const __m128i *)(p + 16 * i))), h[3 - i]);
        y = reduce(&q);
    }
    for (; n; ) {
        uint8_t b[16] = { 0 }; size_t k = n < 16 ? n : 16; for (size_t i = 0; i < k; i++) b[i] = p[i];
        y = por(_mm_xor_si128(y, vuelta(_mm_loadu_si128((const __m128i *)b))), h[0]); p += k; n -= k;
    }
    return y;
}
HW static void contador(const __m128i k[11], const uint8_t iv[12], const uint8_t *in, size_t n, uint8_t *out)
{
    uint8_t j[16] = { 0 }; for (int i = 0; i < 12; i++) j[i] = iv[i];
    __m128i base = _mm_loadu_si128((const __m128i *)j); uint32_t c = 2;
#define CB(i) _mm_insert_epi32(base, (int)__builtin_bswap32(c + (uint32_t)(i)), 3)
    for (; n >= 128; n -= 128, in += 128, out += 128, c += 8) {
        __m128i b[8]; for (int i = 0; i < 8; i++) b[i] = _mm_xor_si128(CB(i), k[0]);
        for (int r = 1; r < 10; r++) for (int i = 0; i < 8; i++) b[i] = _mm_aesenc_si128(b[i], k[r]);
        for (int i = 0; i < 8; i++) _mm_storeu_si128((__m128i *)(out + 16 * i), _mm_xor_si128(_mm_aesenclast_si128(b[i], k[10]), _mm_loadu_si128((const __m128i *)(in + 16 * i))));
    }
    for (; n; c++) {
        uint8_t s[16]; size_t m = n < 16 ? n : 16; _mm_storeu_si128((__m128i *)s, cifra(k, CB(0)));
        for (size_t i = 0; i < m; i++) out[i] = in[i] ^ s[i];
        in += m; out += m; n -= m;
    }
#undef CB
}
/* como gcm128_seal y gcm128_open: al abrir, la huella se comprueba antes de escribir nada (0 = bien, -1 = no es suyo) */
HW __attribute__((force_align_arg_pointer)) static int gcm_hw(int abre, const uint8_t key[16], const uint8_t iv[12], const uint8_t *aad, size_t alen, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[16])
{
    __m128i k[11], h[4]; claves(k, key); h[0] = vuelta(cifra(k, _mm_setzero_si128())); for (int i = 1; i < 4; i++) h[i] = por(h[i - 1], h[0]);
    if (!abre) contador(k, iv, in, n, out);
    __m128i y = huella(huella(_mm_setzero_si128(), h, aad, alen), h, abre ? in : out, n);
    y = por(_mm_xor_si128(y, _mm_set_epi64x((long long)((uint64_t)alen * 8), (long long)((uint64_t)n * 8))), h[0]);
    uint8_t j[16] = { 0 }, t[16]; for (int i = 0; i < 12; i++) j[i] = iv[i];
    j[15] = 1; _mm_storeu_si128((__m128i *)t, _mm_xor_si128(vuelta(y), cifra(k, _mm_loadu_si128((const __m128i *)j))));
    if (!abre) { for (int i = 0; i < 16; i++) tag[i] = t[i]; return 0; }
    uint8_t d = 0; for (int i = 0; i < 16; i++) d |= (uint8_t)(t[i] ^ tag[i]);
    if (d) return -1;
    contador(k, iv, in, n, out); return 0;
}
int web_aes_pon(void)                                                    /* 1 = el procesador lo tiene y queda puesto */
{
    uint32_t a = 1, b, c = 0, d; __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if (!(c >> 25 & 1) || !(c >> 1 & 1) || !(c >> 19 & 1) || !(c >> 9 & 1)) return 0;         /* AES, PCLMULQDQ, SSE4.1, SSSE3 */
    tls_gcm_hw = gcm_hw; return 1;
}
#else
int web_aes_pon(void) { return 0; }
#endif
