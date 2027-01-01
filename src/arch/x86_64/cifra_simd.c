/* SOMA_1639_CIFRADO_AGIL: ChaCha20 (la VPN WireGuard) de 4 en 4 bloques con SSE2 o de 8 en 8 con AVX2. Cada registro lleva la misma palabra de todos los bloques. Se
 * compila como fb_simd.c y con la misma regla: en el nucleo, solo desde un hilo que no es de un proceso (wgcrypto.c pregunta a chacha_puede). Al acabar deja los registros
 * a cero: llevaban la clave. */
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>
#include "../../core/wgcrypto.h"

#define CUARTO(a, b, c, d) do { a = ADD(a, b); d = R16(XOR(d, a)); c = ADD(c, d); b = ROT(XOR(b, c), 12); a = ADD(a, b); d = R8(XOR(d, a)); c = ADD(c, d); b = ROT(XOR(b, c), 7); } while (0)
#define RONDAS(x) for (int i_ = 0; i_ < 10; i_++) { \
    CUARTO(x[0], x[4], x[8], x[12]); CUARTO(x[1], x[5], x[9], x[13]); CUARTO(x[2], x[6], x[10], x[14]); CUARTO(x[3], x[7], x[11], x[15]); \
    CUARTO(x[0], x[5], x[10], x[15]); CUARTO(x[1], x[6], x[11], x[12]); CUARTO(x[2], x[7], x[8], x[13]); CUARTO(x[3], x[4], x[9], x[14]); }

#define ADD _mm_add_epi32
#define XOR _mm_xor_si128
#define ROT(v, n) _mm_or_si128(_mm_slli_epi32(v, n), _mm_srli_epi32(v, 32 - (n)))
#define R16(v) ROT(v, 16)
#define R8(v) ROT(v, 8)
static size_t chacha_sse2(const uint32_t s[16], const uint8_t *in, uint8_t *out, size_t n)
{
    size_t hechos = 0;
    for (; n - hechos >= 4; hechos += 4, in += 256, out += 256) {
        __m128i x[16], o[16]; for (int i = 0; i < 16; i++) o[i] = _mm_set1_epi32((int)s[i]);
        o[12] = ADD(_mm_set1_epi32((int)(s[12] + (uint32_t)hechos)), _mm_set_epi32(3, 2, 1, 0)); for (int i = 0; i < 16; i++) x[i] = o[i];
        RONDAS(x)
        for (int i = 0; i < 16; i += 4) {                            /* de una palabra de cada bloque a cuatro palabras de un bloque */
            __m128i a = ADD(x[i], o[i]), b = ADD(x[i + 1], o[i + 1]), c = ADD(x[i + 2], o[i + 2]), d = ADD(x[i + 3], o[i + 3]);
            __m128i ab = _mm_unpacklo_epi32(a, b), AB = _mm_unpackhi_epi32(a, b), cd = _mm_unpacklo_epi32(c, d), CD = _mm_unpackhi_epi32(c, d);
            __m128i q[4] = { _mm_unpacklo_epi64(ab, cd), _mm_unpackhi_epi64(ab, cd), _mm_unpacklo_epi64(AB, CD), _mm_unpackhi_epi64(AB, CD) };
            for (int b4 = 0; b4 < 4; b4++) _mm_storeu_si128((__m128i *)(void *)(out + 64 * b4 + 4 * i), XOR(q[b4], _mm_loadu_si128((const __m128i *)(const void *)(in + 64 * b4 + 4 * i))));
        }
        volatile __m128i *v = (volatile __m128i *)x; for (int i = 0; i < 16; i++) v[i] = _mm_setzero_si128();
        v = (volatile __m128i *)o; for (int i = 0; i < 16; i++) v[i] = _mm_setzero_si128();
    }
    __asm__ volatile ("pxor %%xmm0,%%xmm0\n pxor %%xmm1,%%xmm1\n pxor %%xmm2,%%xmm2\n pxor %%xmm3,%%xmm3\n pxor %%xmm4,%%xmm4\n pxor %%xmm5,%%xmm5\n pxor %%xmm6,%%xmm6\n pxor %%xmm7,%%xmm7\n"
                      "pxor %%xmm8,%%xmm8\n pxor %%xmm9,%%xmm9\n pxor %%xmm10,%%xmm10\n pxor %%xmm11,%%xmm11\n pxor %%xmm12,%%xmm12\n pxor %%xmm13,%%xmm13\n pxor %%xmm14,%%xmm14\n pxor %%xmm15,%%xmm15"
                      : : : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15");
    return hechos;
}
#undef ADD
#undef XOR
#undef ROT
#undef R16
#undef R8

#define ADD _mm256_add_epi32
#define XOR _mm256_xor_si256
#define ROT(v, n) _mm256_or_si256(_mm256_slli_epi32(v, n), _mm256_srli_epi32(v, 32 - (n)))
#define R16(v) _mm256_shuffle_epi8(v, r16)
#define R8(v) _mm256_shuffle_epi8(v, r8)
__attribute__((target("avx2"))) static size_t chacha_avx2(const uint32_t s[16], const uint8_t *in, uint8_t *out, size_t n)
{
    const __m256i r16 = _mm256_broadcastsi128_si256(_mm_set_epi8(13, 12, 15, 14, 9, 8, 11, 10, 5, 4, 7, 6, 1, 0, 3, 2)), r8 = _mm256_broadcastsi128_si256(_mm_set_epi8(14, 13, 12, 15, 10, 9, 8, 11, 6, 5, 4, 7, 2, 1, 0, 3));
    size_t hechos = 0;
    for (; n - hechos >= 8; hechos += 8, in += 512, out += 512) {
        __m256i x[16], o[16]; for (int i = 0; i < 16; i++) o[i] = _mm256_set1_epi32((int)s[i]);
        o[12] = ADD(_mm256_set1_epi32((int)(s[12] + (uint32_t)hechos)), _mm256_set_epi32(7, 6, 5, 4, 3, 2, 1, 0)); for (int i = 0; i < 16; i++) x[i] = o[i];
        RONDAS(x)
        __m256i q[4][4];
        for (int i = 0; i < 4; i++) {
            __m256i a = ADD(x[4 * i], o[4 * i]), b = ADD(x[4 * i + 1], o[4 * i + 1]), c = ADD(x[4 * i + 2], o[4 * i + 2]), d = ADD(x[4 * i + 3], o[4 * i + 3]);
            __m256i ab = _mm256_unpacklo_epi32(a, b), AB = _mm256_unpackhi_epi32(a, b), cd = _mm256_unpacklo_epi32(c, d), CD = _mm256_unpackhi_epi32(c, d);
            q[i][0] = _mm256_unpacklo_epi64(ab, cd); q[i][1] = _mm256_unpackhi_epi64(ab, cd); q[i][2] = _mm256_unpacklo_epi64(AB, CD); q[i][3] = _mm256_unpackhi_epi64(AB, CD);
        }
        for (int b = 0; b < 4; b++) for (int m = 0; m < 2; m++) {     /* la mitad baja de cada registro es de los bloques 0 a 3; la alta, de los 4 a 7 */
            const uint8_t *e = in + 64 * b; uint8_t *f = out + 64 * b; int k = 32 * m;
            __m256i lo = _mm256_permute2x128_si256(q[2 * m][b], q[2 * m + 1][b], 0x20), hi = _mm256_permute2x128_si256(q[2 * m][b], q[2 * m + 1][b], 0x31);
            __m256i el = _mm256_loadu_si256((const __m256i *)(const void *)(e + k)), eh = _mm256_loadu_si256((const __m256i *)(const void *)(e + 256 + k));
            _mm256_storeu_si256((__m256i *)(void *)(f + k), XOR(lo, el)); _mm256_storeu_si256((__m256i *)(void *)(f + 256 + k), XOR(hi, eh));
        }
        volatile __m256i *v = (volatile __m256i *)x; for (int i = 0; i < 16; i++) v[i] = _mm256_setzero_si256();
        v = (volatile __m256i *)o; for (int i = 0; i < 16; i++) v[i] = _mm256_setzero_si256();
        v = (volatile __m256i *)&q[0][0]; for (int i = 0; i < 16; i++) v[i] = _mm256_setzero_si256();
    }
    _mm256_zeroall();
    return hechos;
}
static size_t los_dos(const uint32_t s[16], const uint8_t *in, uint8_t *out, size_t n)
{
    size_t k = chacha_avx2(s, in, out, n); if (n - k < 4) return k;
    uint32_t t[16]; for (int i = 0; i < 16; i++) t[i] = s[i];
    t[12] += (uint32_t)k; k += chacha_sse2(t, in + 64 * k, out + 64 * k, n - k);
    volatile uint32_t *v = t; for (int i = 0; i < 16; i++) v[i] = 0;
    return k;
}
void chacha_simd_pon(int avx2, int (*puede)(void)) { chacha_puede = puede; chacha_bloques = avx2 ? los_dos : chacha_sse2; }
